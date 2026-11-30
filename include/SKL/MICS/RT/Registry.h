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
#ifndef SKL_MICS_RT_REGISTRY_H
#define SKL_MICS_RT_REGISTRY_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include <new>

#include "SKL/MICS/Util/Allocator.h"    // IWYU pragma: keep
#include "SKL/MICS/Util/StringView.h"   // IWYU pragma: keep
#include "SKL/MICS/RT/TypeInfo.h"       // IWYU pragma: keep

#ifndef SKL_MICS_RT_MAX_CALLBACKS
#  define SKL_MICS_RT_MAX_CALLBACKS 32
#endif

namespace skl::mics::rt {

class Registry;
using RegistrationCallback = void (*)(Registry &);

class Registry {
public:
    // Static registration embeds one of these in the registration block. The
    // registry links the node into an intrusive list, so registration itself
    // performs no allocation and the TypeInfo value has a stable address for
    // the lifetime of the image.
    struct Entry {
        TypeInfo info{};
        Entry *next = nullptr;
    };

    static Registry &instance() noexcept {
        static Registry reg;
        return reg;
    }

    Registry(const Registry &) = delete;
    Registry &operator=(const Registry &) = delete;

    ~Registry() noexcept { clear_dynamic(); }

    // Preferred path for SKL_RFD_*: caller owns a static Entry.
    void register_entry(Entry &entry) noexcept {
        if (entry.info.type_id == INVALID_TYPE_ID) return;
        if (find_by_id(entry.info.type_id)) return;
        entry.next = _static_head;
        _static_head = &entry;
    }

    // Runtime registration keeps TypeInfo by value. This path allocates one
    // intrusive node on demand; the static path above never allocates.
    void register_type(const TypeInfo &info) noexcept {
        if (info.type_id == INVALID_TYPE_ID) return;
        if (find_by_id(info.type_id)) return;
        const auto &policy = skl::mics::util::default_alloc_policy();
        void *memory = policy.allocate(sizeof(Entry), alignof(Entry), nullptr);
        if (!memory) return;
        Entry *entry = ::new (memory) Entry{};
        entry->info = info;
        entry->next = _dynamic_head;
        _dynamic_head = entry;
    }

    // Compatibility overload for existing registration sites.
    void register_type(const TypeInfo *info) noexcept {
        if (!info) return;
        register_type(*info);
    }

    void register_callback(RegistrationCallback cb) noexcept {
        if (!cb) return;
        if (_callback_count < SKL_MICS_RT_MAX_CALLBACKS) _callbacks[_callback_count++] = cb;
        cb(*this);
    }

    void invoke_callbacks() noexcept {
        for (size_t i = 0; i != _callback_count; ++i)
            _callbacks[i](*this);
    }

    const TypeInfo *find_by_id(TypeId id) const noexcept {
        for (const Entry *entry = _static_head; entry; entry = entry->next) {
            if (entry->info.type_id == id) return &entry->info;
        }
        for (const Entry *entry = _dynamic_head; entry; entry = entry->next) {
            if (entry->info.type_id == id) return &entry->info;
        }
        return nullptr;
    }

    const TypeInfo *find_by_name(const char *name) const noexcept {
        if (!name) return nullptr;
        for (const Entry *entry = _static_head; entry; entry = entry->next) {
            if (entry->info.name && skl::mics::util::string_view(entry->info.name) == name) return &entry->info;
        }
        for (const Entry *entry = _dynamic_head; entry; entry = entry->next) {
            if (entry->info.name && skl::mics::util::string_view(entry->info.name) == name) return &entry->info;
        }
        return nullptr;
    }

    size_t type_count() const noexcept {
        size_t count = 0;
        for (const Entry *entry = _static_head; entry; entry = entry->next)
            ++count;
        for (const Entry *entry = _dynamic_head; entry; entry = entry->next)
            ++count;
        return count;
    }

    const TypeInfo *type_at(size_t index) const noexcept {
        for (const Entry *entry = _static_head; entry; entry = entry->next) {
            if (index == 0) return &entry->info;
            --index;
        }
        for (const Entry *entry = _dynamic_head; entry; entry = entry->next) {
            if (index == 0) return &entry->info;
            --index;
        }
        return nullptr;
    }

    template<typename F>
    void for_each(F &&fn) const {
        for (const Entry *entry = _static_head; entry; entry = entry->next)
            fn(&entry->info);
        for (const Entry *entry = _dynamic_head; entry; entry = entry->next)
            fn(&entry->info);
    }

    // Unlink one type. Static entries stay alive (the caller owns the node);
    // dynamic entries are released. A plugin calls this before its image is
    // unloaded so later lookups cannot reach borrowed arrays.
    bool unregister(TypeId id) noexcept {
        Entry **link = &_static_head;
        while (*link) {
            if ((*link)->info.type_id == id) {
                *link = (*link)->next;
                return true;
            }
            link = &(*link)->next;
        }
        link = &_dynamic_head;
        while (*link) {
            if ((*link)->info.type_id == id) {
                Entry *entry = *link;
                *link = entry->next;
                skl::mics::util::default_alloc_policy().deallocate(entry, nullptr);
                return true;
            }
            link = &(*link)->next;
        }
        return false;
    }

    void clear() noexcept {
        _static_head = nullptr;
        clear_dynamic();
    }

private:
    Registry() = default;

    void clear_dynamic() noexcept {
        while (_dynamic_head) {
            Entry *next = _dynamic_head->next;
            skl::mics::util::default_alloc_policy().deallocate(_dynamic_head, nullptr);
            _dynamic_head = next;
        }
    }

    Entry *_static_head = nullptr;
    Entry *_dynamic_head = nullptr;
    RegistrationCallback _callbacks[SKL_MICS_RT_MAX_CALLBACKS]{};
    size_t _callback_count = 0;
};

}   // namespace skl::mics::rt
#endif
