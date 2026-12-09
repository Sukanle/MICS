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

module;

export module skl.mics.runtime:info.enumerate;

import std.compat;
import skl.mics.utils;
import :config;

export namespace skl::mics::rt {

struct EnumEntry {
    int64_t value = 0;
    skl::mics::utils::string_view name{};
};

// Borrowed view of an enum value table. The backing array must outlive the
// EnumInfo and every TypeInfo that points at it.
struct EnumInfo {
    const char *name = nullptr;
    TypeId type_id = INVALID_TYPE_ID;
    TypeId underlying_type_id = INVALID_TYPE_ID;
    skl::mics::utils::span<const EnumEntry> entries{};
    bool is_scoped = false;

    constexpr EnumInfo() noexcept = default;

    constexpr EnumInfo(const char *enum_name, TypeId id, TypeId underlying_id,
        skl::mics::utils::span<const EnumEntry> entry_table, bool scoped = false) noexcept
        : name(enum_name)
        , type_id(id)
        , underlying_type_id(underlying_id)
        , entries(entry_table)
        , is_scoped(scoped) {}

    const char *find_name(int64_t value) const noexcept {
        for (const auto &entry : entries) {
            if (entry.value == value) return entry.name.data();
        }
        return nullptr;
    }

    bool find_value(const char *name_value, int64_t &out) const noexcept {
        if (!name_value) return false;
        for (const auto &entry : entries) {
            if (entry.name == name_value) {
                out = entry.value;
                return true;
            }
        }
        return false;
    }
};

static_assert(std::is_trivially_copyable<EnumInfo>::value, "EnumInfo must stay a plain borrowed descriptor");

}   // namespace skl::mics::rt
