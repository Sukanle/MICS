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
#ifndef SKL_MICS_UTILS_VECTOR_H
#define SKL_MICS_UTILS_VECTOR_H

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include <new>
#include <type_traits>
#include <utility>

#ifdef __cpp_exceptions
#  include <stdexcept>
#endif

#include "SKL/MICS/Util/Allocator.h"

namespace skl::mics::util {

template<typename T, typename... Args>
T *construct_at(T *p, Args &&...args) noexcept(std::is_nothrow_constructible_v<T, Args...>) {
    ::new (static_cast<void *>(p)) T(std::forward<Args>(args)...);
    return std::launder(p);
}

template<class _Tp>
void destroy_at(_Tp *p) noexcept {
    p->~_Tp();
}

template<class _It>
class reverse_iterator {
public:
    using iterator_type = _It;
    using value_type = typename std::remove_reference_t<decltype(*std::declval<_It>())>;
    using difference_type = ptrdiff_t;
    using pointer = _It;
    using reference = decltype(*std::declval<_It>());

    constexpr reverse_iterator() noexcept
        : _M_current() {}
    explicit constexpr reverse_iterator(_It current) noexcept
        : _M_current(current) {}

    constexpr _It base() const noexcept { return _M_current; }
    constexpr reference operator*() const noexcept { return *(_M_current - 1); }
    constexpr pointer operator->() const noexcept { return _M_current - 1; }
    constexpr reverse_iterator &operator++() noexcept {
        --_M_current;
        return *this;
    }
    constexpr reverse_iterator operator++(int) noexcept {
        reverse_iterator __tmp = *this;
        --_M_current;
        return __tmp;
    }
    constexpr reverse_iterator &operator--() noexcept {
        ++_M_current;
        return *this;
    }
    constexpr reverse_iterator operator--(int) noexcept {
        reverse_iterator __tmp = *this;
        ++_M_current;
        return __tmp;
    }
    constexpr reverse_iterator operator+(difference_type __n) const noexcept {
        return reverse_iterator(_M_current - __n);
    }
    constexpr reverse_iterator operator-(difference_type __n) const noexcept {
        return reverse_iterator(_M_current + __n);
    }
    constexpr difference_type operator-(const reverse_iterator &__that) const noexcept {
        return __that._M_current - _M_current;
    }
    constexpr bool operator==(const reverse_iterator &__that) const noexcept { return _M_current == __that._M_current; }
    constexpr bool operator!=(const reverse_iterator &__that) const noexcept { return _M_current != __that._M_current; }
    constexpr bool operator<(const reverse_iterator &__that) const noexcept { return _M_current > __that._M_current; }
    constexpr bool operator>(const reverse_iterator &__that) const noexcept { return _M_current < __that._M_current; }
    constexpr bool operator<=(const reverse_iterator &__that) const noexcept { return _M_current >= __that._M_current; }
    constexpr bool operator>=(const reverse_iterator &__that) const noexcept { return _M_current <= __that._M_current; }

private:
    _It _M_current;
};

template<class _Tp>
struct vector_builder;

struct vector_empty_t {
    explicit vector_empty_t() = default;
};
inline constexpr vector_empty_t vector_empty{};

template<class _Tp>
struct vector {
public:
    using value_type = _Tp;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using pointer = _Tp *;
    using const_pointer = const _Tp *;
    using reference = _Tp &;
    using const_reference = const _Tp &;
    using iterator = const _Tp *;
    using const_iterator = const _Tp *;
    using reverse_iterator = skl::mics::util::reverse_iterator<const _Tp *>;
    using const_reverse_iterator = skl::mics::util::reverse_iterator<const _Tp *>;
    using allocator_type = alloc_policy;

    vector() = delete;

    vector(const vector &) = delete;
    vector &operator=(const vector &) = delete;

    vector(vector &&__that) noexcept {
        _M_data = __that._M_data;
        _M_size = __that._M_size;
        _M_cap = __that._M_cap;
        _M_policy = __that._M_policy;
        __that._M_data = nullptr;
        __that._M_size = 0;
        __that._M_cap = 0;
        __that._M_policy = &default_alloc_policy();
    }

    vector &operator=(vector &&__that) noexcept {
        if (&__that == this) [[unlikely]]
            return *this;
        _M_destroy_and_release();
        _M_data = __that._M_data;
        _M_size = __that._M_size;
        _M_cap = __that._M_cap;
        _M_policy = __that._M_policy;
        __that._M_data = nullptr;
        __that._M_size = 0;
        __that._M_cap = 0;
        __that._M_policy = &default_alloc_policy();
        return *this;
    }

    explicit vector(vector_empty_t) noexcept
        : _M_data(nullptr)
        , _M_size(0)
        , _M_cap(0)
        , _M_policy(&default_alloc_policy()) {}

    ~vector() noexcept { _M_destroy_and_release(); }

    size_t size() const noexcept { return _M_size; }
    size_t capacity() const noexcept { return _M_cap; }
    bool empty() const noexcept { return _M_size == 0; }
    static constexpr size_t max_size() noexcept { return SIZE_MAX / sizeof(_Tp); }

    const alloc_policy &allocator() const noexcept { return *_M_policy; }

    const _Tp &operator[](size_t __i) const noexcept { return _M_data[__i]; }

    const _Tp &at(size_t __i) const
#ifndef __cpp_exceptions
        noexcept
#endif
    {
#ifdef __cpp_exceptions
        if (__i >= _M_size) [[unlikely]]
            throw std::out_of_range("vector::at");
#else
        if (__i >= _M_size) [[unlikely]] {
            assert(__i < _M_size);
            ::abort();
        }
#endif
        return _M_data[__i];
    }

    const _Tp &front() const noexcept {
        assert(_M_size != 0);
        return *_M_data;
    }
    const _Tp &back() const noexcept {
        assert(_M_size != 0);
        return _M_data[_M_size - 1];
    }

    const _Tp *data() const noexcept { return _M_data; }
    const _Tp *cdata() const noexcept { return _M_data; }

    const _Tp *begin() const noexcept { return _M_data; }
    const _Tp *end() const noexcept { return _M_data + _M_size; }
    const _Tp *cbegin() const noexcept { return _M_data; }
    const _Tp *cend() const noexcept { return _M_data + _M_size; }

    reverse_iterator rbegin() const noexcept { return reverse_iterator(_M_data + _M_size); }
    reverse_iterator rend() const noexcept { return reverse_iterator(_M_data); }
    reverse_iterator crbegin() const noexcept { return reverse_iterator(_M_data + _M_size); }
    reverse_iterator crend() const noexcept { return reverse_iterator(_M_data); }

    bool operator==(const vector &__that) const noexcept {
        if (_M_size != __that._M_size) return false;
        for (size_t __i = 0; __i != _M_size; __i++) {
            if (!(_M_data[__i] == __that._M_data[__i])) return false;
        }
        return true;
    }
    bool operator!=(const vector &__that) const noexcept { return !(*this == __that); }
    bool operator<(const vector &__that) const noexcept {
        const size_t __n = _M_size < __that._M_size ? _M_size : __that._M_size;
        for (size_t __i = 0; __i != __n; __i++) {
            if (_M_data[__i] < __that._M_data[__i]) return true;
            if (__that._M_data[__i] < _M_data[__i]) return false;
        }
        return _M_size < __that._M_size;
    }
    bool operator>(const vector &__that) const noexcept { return __that < *this; }
    bool operator<=(const vector &__that) const noexcept { return !(__that < *this); }
    bool operator>=(const vector &__that) const noexcept { return !(*this < __that); }

    struct Buffer {
        _Tp *data;
        size_t size;
        size_t capacity;
        const alloc_policy *policy;
    };

    Buffer release() noexcept {
        Buffer __buf{_M_data, _M_size, _M_cap, _M_policy};
        _M_data = nullptr;
        _M_size = 0;
        _M_cap = 0;
        _M_policy = &default_alloc_policy();
        return __buf;
    }

    void adopt(Buffer __buf) noexcept {
        _M_destroy_and_release();
        _M_data = __buf.data;
        _M_size = __buf.size;
        _M_cap = __buf.capacity < __buf.size ? __buf.size : __buf.capacity;
        _M_policy = __buf.policy ? __buf.policy : &default_alloc_policy();
    }

    void swap(vector &__that) noexcept {
        _Tp *__data = _M_data;
        _M_data = __that._M_data;
        __that._M_data = __data;

        const size_t __size = _M_size;
        _M_size = __that._M_size;
        __that._M_size = __size;

        const size_t __cap = _M_cap;
        _M_cap = __that._M_cap;
        __that._M_cap = __cap;

        const alloc_policy *__policy = _M_policy;
        _M_policy = __that._M_policy;
        __that._M_policy = __policy;
    }

    friend struct vector_builder<_Tp>;

private:
    _Tp *_M_data;
    size_t _M_size;
    size_t _M_cap;
    const alloc_policy *_M_policy;

    vector(_Tp *__data, size_t __size, size_t __cap, const alloc_policy *__policy) noexcept
        : _M_data(__data)
        , _M_size(__size)
        , _M_cap(__cap)
        , _M_policy(__policy) {}

    void _M_destroy_and_release() noexcept {
        if (_M_data) {
            for (size_t __i = 0; __i != _M_size; __i++)
                destroy_at(&_M_data[__i]);
        }
        if (_M_cap != 0 && _M_policy && _M_policy->deallocate) _M_policy->deallocate(_M_data, _M_policy->context);
        _M_data = nullptr;
        _M_size = 0;
        _M_cap = 0;
    }

    static _Tp *_M_allocate(size_t __n, const alloc_policy &__policy)
#ifndef __cpp_exceptions
        noexcept
#endif
    {
        if (__n == 0) return nullptr;
        if (__n > max_size() || !__policy.allocate) {
#ifdef __cpp_exceptions
            throw std::bad_alloc();
#else
            ::abort();
#endif
        }
        void *__p = __policy.allocate(__n * sizeof(_Tp), alignof(_Tp), __policy.context);
#ifdef __cpp_exceptions
        if (!__p) throw std::bad_alloc();
#else
        if (!__p) {
            assert(__p != nullptr);
            ::abort();
        }
#endif
        return static_cast<_Tp *>(__p);
    }
};

template<class _Tp>
struct vector_builder {
public:
    using value_type = _Tp;
    using size_type = size_t;

    vector_builder() noexcept
        : _M_data(nullptr)
        , _M_size(0)
        , _M_cap(0)
        , _M_policy(&default_alloc_policy()) {}

    explicit vector_builder(const alloc_policy &__policy) noexcept
        : _M_data(nullptr)
        , _M_size(0)
        , _M_cap(0)
        , _M_policy(&__policy) {}

    explicit vector_builder(const alloc_policy *__policy) noexcept
        : _M_data(nullptr)
        , _M_size(0)
        , _M_cap(0)
        , _M_policy(__policy ? __policy : &default_alloc_policy()) {}

    ~vector_builder() noexcept {
        if (_M_data) {
            for (size_t __i = 0; __i != _M_size; __i++)
                destroy_at(&_M_data[__i]);
        }
        if (_M_cap != 0 && _M_policy && _M_policy->deallocate) _M_policy->deallocate(_M_data, _M_policy->context);
    }

    vector_builder(const vector_builder &) = delete;
    vector_builder &operator=(const vector_builder &) = delete;

    vector_builder(vector_builder &&__that) noexcept {
        _M_data = __that._M_data;
        _M_size = __that._M_size;
        _M_cap = __that._M_cap;
        _M_policy = __that._M_policy;
        __that._M_data = nullptr;
        __that._M_size = 0;
        __that._M_cap = 0;
        __that._M_policy = &default_alloc_policy();
    }

    vector_builder &operator=(vector_builder &&__that) noexcept {
        if (&__that == this) [[unlikely]]
            return *this;
        _M_destroy_and_release();
        _M_data = __that._M_data;
        _M_size = __that._M_size;
        _M_cap = __that._M_cap;
        _M_policy = __that._M_policy;
        __that._M_data = nullptr;
        __that._M_size = 0;
        __that._M_cap = 0;
        __that._M_policy = &default_alloc_policy();
        return *this;
    }

    const alloc_policy &allocator() const noexcept { return *_M_policy; }

    static constexpr size_t max_size() noexcept { return vector<_Tp>::max_size(); }

    bool reserve(size_t __n) noexcept {
        if (__n <= _M_cap) return true;
        if (__n > max_size()) return false;

        size_t __grown = _M_cap;
        if (__grown == 0) {
            __grown = 1;
        } else if (__grown <= max_size() / 2) {
            __grown *= 2;
        } else {
            __grown = max_size();
        }
        if (__n < __grown) __n = __grown;

        auto __old_data = _M_data;
        const size_t __old_size = _M_size;
        const size_t __old_cap = _M_cap;

        _Tp *__new_data = vector<_Tp>::_M_allocate(__n, *_M_policy);
        if (!__new_data) return false;

        for (size_t __i = 0; __i != __old_size; __i++)
            construct_at(&__new_data[__i], std::move_if_noexcept(__old_data[__i]));

        if (__old_data) {
            for (size_t __i = 0; __i != __old_size; __i++)
                destroy_at(&__old_data[__i]);
        }
        if (__old_cap != 0 && _M_policy->deallocate) _M_policy->deallocate(__old_data, _M_policy->context);

        _M_data = __new_data;
        _M_cap = __n;
        return true;
    }

    bool push_back(const _Tp &__val) noexcept {
        if (_M_size >= max_size()) return false;
        if (_M_size == _M_cap) [[unlikely]]
            if (!reserve(_M_size + 1)) return false;
        construct_at(&_M_data[_M_size], __val);
        _M_size = _M_size + 1;
        return true;
    }

    bool push_back(_Tp &&__val) noexcept {
        if (_M_size >= max_size()) return false;
        if (_M_size == _M_cap) [[unlikely]]
            if (!reserve(_M_size + 1)) return false;
        construct_at(&_M_data[_M_size], std::move(__val));
        _M_size = _M_size + 1;
        return true;
    }

    template<class... Args>
    _Tp &emplace_back(Args &&...__args)
#ifndef __cpp_exceptions
        noexcept
#endif
    {
        if (_M_size >= max_size()) {
#ifdef __cpp_exceptions
            throw std::bad_alloc();
#else
            ::abort();
#endif
        }
        if (_M_size == _M_cap) [[unlikely]]
#ifdef __cpp_exceptions
            if (!reserve(_M_size + 1)) throw std::bad_alloc();
#else
            if (!reserve(_M_size + 1)) {
                assert(_M_size < _M_cap);
                ::abort();
            }
#endif
        _Tp *__p = &_M_data[_M_size];
        construct_at(__p, std::forward<Args>(__args)...);
        _M_size = _M_size + 1;
        return *__p;
    }

    bool append(const _Tp *__data, size_t __count) noexcept {
        if (__count == 0) return true;
        if (__count > max_size() - _M_size) return false;
        if (!reserve(_M_size + __count)) return false;
        for (size_t __i = 0; __i != __count; __i++) {
            construct_at(&_M_data[_M_size + __i], __data[__i]);
        }
        _M_size += __count;
        return true;
    }

    void clear() noexcept {
        for (size_t __i = 0; __i != _M_size; __i++)
            destroy_at(&_M_data[__i]);
        _M_size = 0;
    }

    size_t size() const noexcept { return _M_size; }
    size_t capacity() const noexcept { return _M_cap; }
    bool empty() const noexcept { return _M_size == 0; }
    _Tp *data() noexcept { return _M_data; }
    const _Tp *data() const noexcept { return _M_data; }

    _Tp &operator[](size_t __i) noexcept { return _M_data[__i]; }
    const _Tp &operator[](size_t __i) const noexcept { return _M_data[__i]; }

    _Tp *begin() noexcept { return _M_data; }
    _Tp *end() noexcept { return _M_data + _M_size; }
    const _Tp *begin() const noexcept { return _M_data; }
    const _Tp *end() const noexcept { return _M_data + _M_size; }

    vector<_Tp> build() && noexcept {
        vector<_Tp> __result(_M_data, _M_size, _M_cap, _M_policy);
        _M_data = nullptr;
        _M_size = 0;
        _M_cap = 0;
        _M_policy = &default_alloc_policy();
        return __result;
    }

private:
    _Tp *_M_data;
    size_t _M_size;
    size_t _M_cap;
    const alloc_policy *_M_policy;

    void _M_destroy_and_release() noexcept {
        if (_M_data) {
            for (size_t __i = 0; __i != _M_size; __i++)
                destroy_at(&_M_data[__i]);
        }
        if (_M_cap != 0 && _M_policy && _M_policy->deallocate) _M_policy->deallocate(_M_data, _M_policy->context);
        _M_data = nullptr;
        _M_size = 0;
        _M_cap = 0;
    }
};

}   // namespace skl::mics::util
#endif
