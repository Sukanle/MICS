/*
 * Copyright 2026 Sukanle(https://github.com/Sukanle)
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#ifndef SKL_MICS_RT_TYPE_STORAGE_H
#define SKL_MICS_RT_TYPE_STORAGE_H

#include <stddef.h>
#include <stdint.h>

#include <assert.h>
#include <new>
#include <type_traits>

#include "SKL/MICS/Util/Allocator.h"
#include "SKL/MICS/Util/Span.h"

#include "SKL/MICS/RT/TypeInfo.h"

namespace skl::mics::rt {

// Explicit owner for the arrays a TypeInfo points at.
//
// The rule is intentionally narrow: TypeInfo never owns storage, TypeStorage
// does. A registry entry may keep the borrowed descriptor, but the producer
// must keep the TypeStorage alive for as long as any query can reach it. In a
// plugin this means binding the TypeStorage to the module instance and
// unregistering before the module unloads.
class TypeStorage {
public:
    // The caller owns the bytes. `buffer` must be aligned for the most
    // demanding metadata type (alignof(std::max_align_t) is a safe choice).
    struct Arena {
        void *buffer = nullptr;
        size_t capacity = 0;
        size_t used = 0;

        constexpr Arena() noexcept = default;
        constexpr Arena(void *memory, size_t bytes) noexcept
            : buffer(memory)
            , capacity(bytes)
            , used(0) {}
    };

    explicit TypeStorage(const skl::mics::util::alloc_policy &policy = skl::mics::util::default_alloc_policy()) noexcept
        : _policy(policy)
        , _arena(nullptr)
        , _count(0)
        , _valid(true)
        , _frozen(false)
        , _view() {}

    TypeStorage(const TypeStorage &) = delete;
    TypeStorage &operator=(const TypeStorage &) = delete;

    TypeStorage(TypeStorage &&other) noexcept
        : _policy(other._policy)
        , _arena(other._arena)
        , _count(other._count)
        , _valid(other._valid)
        , _frozen(other._frozen)
        , _view(other._view) {
        for (size_t i = 0; i != _count; ++i)
            _blocks[i] = other._blocks[i];
        other._count = 0;
        other._arena = nullptr;
    }

    TypeStorage &operator=(TypeStorage &&other) noexcept {
        if (&other == this) return *this;
        reset();
        _policy = other._policy;
        _arena = other._arena;
        _count = other._count;
        _valid = other._valid;
        _frozen = other._frozen;
        _view = other._view;
        for (size_t i = 0; i != _count; ++i)
            _blocks[i] = other._blocks[i];
        other._count = 0;
        other._arena = nullptr;
        return *this;
    }

    ~TypeStorage() noexcept { reset(); }

    static TypeStorage from_policy(const skl::mics::util::alloc_policy &policy) noexcept { return TypeStorage(policy); }

    static TypeStorage from_arena(Arena &arena) noexcept {
        TypeStorage storage;
        storage._arena = &arena;
        return storage;
    }

    // Copy a contiguous range into storage owned by this object. Works with
    // std::vector, ETL/EASTL vectors, a C array or mics::util::vector through
    // util::as_span; MICS never mentions the source container type.
    template<class T>
    skl::mics::util::span<const T> own(skl::mics::util::span<const T> source) noexcept {
        static_assert(std::is_trivially_copyable<T>::value, "TypeStorage owns plain metadata descriptors only");
        if (source.size() == 0) return {};
        if (!_can_add()) return {};
        if (source.size() > SIZE_MAX / sizeof(T)) {
            _valid = false;
            return {};
        }

        void *memory = _allocate(source.size() * sizeof(T), alignof(T));
        if (!memory) {
            _valid = false;
            return {};
        }

        T *out = static_cast<T *>(memory);
        for (size_t i = 0; i != source.size(); ++i)
            ::new (static_cast<void *>(out + i)) T(source.data()[i]);

        _blocks[_count++] = Block{out, source.size(), _arena ? nullptr : _policy.deallocate, _policy.context};
        return {out, source.size()};
    }

    // Take ownership of an existing allocation. The policy must be the one that
    // produced the pointer; passing a different policy makes the later free UB.
    template<class T>
    skl::mics::util::span<const T> adopt(T *data, size_t count, const skl::mics::util::alloc_policy &policy) noexcept {
        static_assert(std::is_trivially_copyable<T>::value, "TypeStorage owns plain metadata descriptors only");
        if (!data || count == 0) return {};
        if (!_can_add()) return {};
        if (!policy.deallocate) {
            _valid = false;
            return {};
        }
        _blocks[_count++] = Block{data, count, policy.deallocate, policy.context};
        return {data, count};
    }

    // Freeze before publishing a view. Further own()/adopt() calls are rejected
    // in debug builds and become no-ops in release builds.
    void freeze() noexcept { _frozen = true; }

    bool frozen() const noexcept { return _frozen; }
    bool valid() const noexcept { return _valid; }

    // The returned descriptor borrows this storage. It is valid until reset(),
    // move assignment, destruction, or (for arena storage) the arena is reused.
    TypeInfo view() const noexcept { return _view; }
    TypeInfo &view() noexcept { return _view; }

    void reset() noexcept {
        for (size_t i = _count; i != 0; --i) {
            Block &block = _blocks[i - 1];
            if (block.deallocate) block.deallocate(block.data, block.context);
        }
        _count = 0;
        _valid = true;
        _frozen = false;
        _view = TypeInfo{};
        _arena = nullptr;
    }

private:
    static constexpr size_t MAX_BLOCKS = 8;

    struct Block {
        void *data;
        size_t count;
        skl::mics::util::deallocate_fn deallocate;
        void *context;
    };

    bool _can_add() noexcept {
        if (_frozen) {
            assert(!_frozen && "TypeStorage: cannot grow after freeze()");
            return false;
        }
        if (_count == MAX_BLOCKS) {
            _valid = false;
            return false;
        }
        return true;
    }

    void *_allocate(size_t size, size_t align) noexcept {
        if (size == 0) return nullptr;
        if (_arena) {
            const size_t mask = align - 1;
            if (_arena->used > SIZE_MAX - mask) return nullptr;
            const size_t offset = (_arena->used + mask) & ~mask;
            if (offset > _arena->capacity || size > _arena->capacity - offset) return nullptr;
            void *memory = static_cast<unsigned char *>(_arena->buffer) + offset;
            _arena->used = offset + size;
            return memory;
        }
        if (!_policy.allocate || !_policy.deallocate) return nullptr;
        return _policy.allocate(size, align, _policy.context);
    }

    skl::mics::util::alloc_policy _policy;
    Arena *_arena;
    Block _blocks[MAX_BLOCKS]{};
    size_t _count;
    bool _valid;
    bool _frozen;
    TypeInfo _view;
};

}   // namespace skl::mics::rt
#endif
