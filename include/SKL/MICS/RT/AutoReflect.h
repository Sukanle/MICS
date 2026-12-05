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
#ifndef SKL_MICS_RT_AUTO_REFLECT_H_
#define SKL_MICS_RT_AUTO_REFLECT_H_

#include <type_traits>

#include "SKL/MICS/CT/StdReflect.h"   // IWYU pragma: keep

#include "SKL/MICS/RT/EnumInfo.h"     // IWYU pragma: keep
#include "SKL/MICS/RT/FieldInfo.h"    // IWYU pragma: keep
#include "SKL/MICS/RT/Reflect.h"      // IWYU pragma: keep
#include "SKL/MICS/RT/Registry.h"     // IWYU pragma: keep
#include "SKL/MICS/RT/TypeInfo.h"     // IWYU pragma: keep
#include "SKL/MICS/Util/Span.h"       // IWYU pragma: keep

#if SKL_MICS_USE_STD_REFLECTION

namespace skl::mics::ct {

consteval skl::mics::rt::Visibility reflected_visibility(std::meta::info member) {
    if (std::meta::is_public(member)) return skl::mics::rt::Visibility::Public;
    if (std::meta::is_protected(member)) return skl::mics::rt::Visibility::Protected;
    return skl::mics::rt::Visibility::Private;
}

template<typename T>
inline void register_reflected_class(const char *name) noexcept {
    static constexpr auto ctx = std::meta::access_context::current();
    static constexpr auto members =
        std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx));

    static skl::mics::rt::FieldAccessor fields[members.size()];
    std::size_t count = 0;
    template for (constexpr auto m : members) {
        if constexpr (std::meta::has_identifier(m) && !std::meta::is_bit_field(m)) {
            constexpr auto member_ptr = &[:m:];
            skl::mics::rt::FieldAccessor accessor;
            accessor.info = skl::mics::rt::FieldInfo(
                std::define_static_string(std::meta::identifier_of(m)), skl::mics::rt::type_id_of<T>(),
                static_cast<uint32_t>(std::meta::offset_of(m).bytes), skl::mics::rt::FieldKind::MemberVar,
                reflected_visibility(m));
            accessor.getter = skl::mics::rt::detail::make_field_getter<member_ptr>();
            accessor.setter = skl::mics::rt::detail::make_field_setter<member_ptr>();
            fields[count++] = accessor;
        }
    }

    static skl::mics::rt::Registry::Entry entry{};
    entry.info = skl::mics::rt::TypeInfo{name, skl::mics::rt::type_id_of<T>(), skl::mics::rt::Kind::Class,
        sizeof(T), skl::mics::util::span<const skl::mics::rt::BaseInfo>{},
        skl::mics::util::as_span(fields, count), skl::mics::util::span<const skl::mics::rt::FnInfo>{}, nullptr};
    skl::mics::rt::Registry::instance().register_entry(entry);
}

template<typename E>
inline void register_reflected_enum(const char *name) noexcept {
    static constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^E));

    static skl::mics::rt::EnumEntry entries[enumerators.size()];
    std::size_t count = 0;
    template for (constexpr auto e : enumerators) {
        entries[count++] = skl::mics::rt::EnumEntry{
            static_cast<int64_t>(std::meta::extract<E>(e)),
            skl::mics::util::string_view(std::define_static_string(std::meta::identifier_of(e)))};
    }

    static skl::mics::rt::EnumInfo enum_info;
    enum_info.name = name;
    enum_info.type_id = skl::mics::rt::type_id_of<E>();
    enum_info.underlying_type_id = skl::mics::rt::type_id_of<std::underlying_type_t<E>>();
    enum_info.entries = skl::mics::util::as_span(entries, count);
    enum_info.is_scoped = !std::is_convertible_v<E, std::underlying_type_t<E>>;

    static skl::mics::rt::Registry::Entry entry{};
    entry.info = skl::mics::rt::TypeInfo{name, enum_info.type_id, skl::mics::rt::Kind::Enum, sizeof(E),
        skl::mics::util::span<const skl::mics::rt::BaseInfo>{},
        skl::mics::util::span<const skl::mics::rt::FieldAccessor>{},
        skl::mics::util::span<const skl::mics::rt::FnInfo>{}, &enum_info};
    skl::mics::rt::Registry::instance().register_entry(entry);
}

}   // namespace skl::mics::ct

// Automatic dynamic registration.  These macros are only defined when the
// C++26 backend is enabled; the macro backend keeps SKL_RFD_CLASS/SKL_RFD_ENUM.
#  define SKL_RFD_AUTO(ClassName)                                                             \
      static void _dyn_refl_auto_register_##ClassName();                                      \
      namespace {                                                                             \
      struct _dyn_refl_auto_init_##ClassName {                                                \
          _dyn_refl_auto_init_##ClassName() noexcept { _dyn_refl_auto_register_##ClassName(); } \
      } _dyn_refl_auto_init_inst_##ClassName;                                                 \
      }                                                                                       \
      static void _dyn_refl_auto_register_##ClassName() {                                     \
          static bool _dyn_refl_auto_registered_##ClassName = false;                          \
          if (_dyn_refl_auto_registered_##ClassName) return;                                  \
          _dyn_refl_auto_registered_##ClassName = true;                                       \
          ::skl::mics::ct::register_reflected_class<ClassName>(#ClassName);                   \
      }

#  define SKL_RFD_ENUM_AUTO(EnumName)                                                         \
      static void _dyn_refl_auto_register_enum_##EnumName();                                  \
      namespace {                                                                             \
      struct _dyn_refl_auto_init_enum_##EnumName {                                            \
          _dyn_refl_auto_init_enum_##EnumName() noexcept {                                    \
              _dyn_refl_auto_register_enum_##EnumName();                                      \
          }                                                                                   \
      } _dyn_refl_auto_init_enum_inst_##EnumName;                                             \
      }                                                                                       \
      static void _dyn_refl_auto_register_enum_##EnumName() {                                 \
          static bool _dyn_refl_auto_registered_enum_##EnumName = false;                      \
          if (_dyn_refl_auto_registered_enum_##EnumName) return;                              \
          _dyn_refl_auto_registered_enum_##EnumName = true;                                   \
          ::skl::mics::ct::register_reflected_enum<EnumName>(#EnumName);                      \
      }

#endif   // SKL_MICS_USE_STD_REFLECTION
#endif
