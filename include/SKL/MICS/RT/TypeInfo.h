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
#ifndef SKL_MICS_RT_TYPE_INFO_H
#define SKL_MICS_RT_TYPE_INFO_H

#include <stdint.h>

#include <type_traits>

#include "SKL/MICS/Util/Span.h"         // IWYU pragma: keep
#include "SKL/MICS/Util/StringView.h"   // IWYU pragma: keep

#include "SKL/MICS/RT/Config.h"      // IWYU pragma: keep
#include "SKL/MICS/RT/FnInfo.h"      // IWYU pragma: keep
#include "SKL/MICS/RT/EnumInfo.h"    // IWYU pragma: keep
#include "SKL/MICS/RT/FieldInfo.h"   // IWYU pragma: keep

namespace skl::mics::rt {

struct BaseInfo {
    TypeId type_id{};
    const char *name = nullptr;
    int32_t offset = 0;
    uint32_t size = 0;
    uint32_t alignment = 0;
};

// A borrowed, read-only descriptor. The tables it points at are owned by the
// producer (a static registration block, TypeStorage, an arena, or any
// contiguous container adapted with util::as_span). TypeInfo itself owns
// nothing, is trivially copyable, and can be built in a constant expression.
struct TypeInfo {
    const char *name = nullptr;
    TypeId type_id = INVALID_TYPE_ID;
    Kind kind = Kind::Struct;
    size_t size = 0;
    skl::mics::util::span<const BaseInfo> bases{};
    skl::mics::util::span<const FieldAccessor> fields{};
    skl::mics::util::span<const FnInfo> methods{};
    const EnumInfo *enum_info = nullptr;

    constexpr TypeInfo() noexcept = default;

    constexpr TypeInfo(const char *type_name, TypeId id, Kind type_kind, size_t type_size,
        skl::mics::util::span<const BaseInfo> base_table, skl::mics::util::span<const FieldAccessor> field_table,
        skl::mics::util::span<const FnInfo> method_table, const EnumInfo *enum_pointer = nullptr) noexcept
        : name(type_name)
        , type_id(id)
        , kind(type_kind)
        , size(type_size)
        , bases(base_table)
        , fields(field_table)
        , methods(method_table)
        , enum_info(enum_pointer) {}

    const FieldAccessor *find_field(const char *field_name) const noexcept {
        if (!field_name) return nullptr;
        for (const auto &f : fields) {
            if (f.info.name && skl::mics::util::string_view(f.info.name) == field_name) return &f;
        }
        return nullptr;
    }

    const FnInfo *find_method(const char *method_name) const noexcept {
        if (!method_name) return nullptr;
        for (const auto &m : methods) {
            if (m.name && skl::mics::util::string_view(m.name) == method_name) return &m;
        }
        return nullptr;
    }

    bool has_base(TypeId base_id) const noexcept {
        for (const auto &b : bases) {
            if (b.type_id == base_id) return true;
        }
        return false;
    }
};

static_assert(std::is_trivially_copyable<TypeInfo>::value, "TypeInfo must stay a plain borrowed descriptor");

}   // namespace skl::mics::rt
#endif
