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

#ifndef SKL_MICS_MACROS_H_
#define SKL_MICS_MACROS_H_

// The registration macros operate on the MICS modules. Import the umbrella
// module before including this header:
//
//   import skl.mics;
//   #include <SKL/MICS/MICS.h>
//
// Imports inside a textually included header are not visible to mcpp's
// dependency scanner, so this header deliberately carries no import
// declarations of its own.

// No standard headers here: this file is textually included after the MICS
// module imports, and mixing `import std;` with C/C++ headers redefines the
// same declarations. Use only module names and compiler builtins below.

// C++23 template-string helpers used by the registration macros. The mcpp
// branch always has a working non-type template parameter for string
// literals, so these are unconditional.
#ifndef SKL_MAKE_TEMPLATE_STRING
#  define SKL_MAKE_TEMPLATE_STRING(str) , str
#endif
#ifndef SKL_NORMAL_TEMPLATE_STRING
#  define SKL_NORMAL_TEMPLATE_STRING(name) skl::mics::ct::template_string name
#endif
#ifndef SKL_DEFAULT_TEMPLATE_STRING
#  define SKL_DEFAULT_TEMPLATE_STRING(name, str) \
      skl::mics::ct::template_string name = skl::mics::ct::template_string { str }
#endif

// type_hash() has a user-provided identity for class, union and enum types.
// The module cannot export its own helper macro, so the macro layer carries
// the same specialization here.
#ifndef STATIC_TYPE_TAG
#  define STATIC_TYPE_TAG(T, tag)                                                            \
      template<>                                                                             \
      struct skl::mics::utils::type_tag<T> {                                                 \
          static constexpr bool defined = true;                                              \
          static constexpr skl::mics::utils::hash64_t value = skl::mics::utils::cstr64(tag); \
      }
#endif

namespace SRefl = skl::mics::ct;      // NOLINT
namespace DRefl = skl::mics::rt;      // NOLINT
namespace URefl = skl::mics::utils;   // NOLINT

#define SKL_RFS_MAKE_FIELD_TRAITS(type, VAR) SKL_RFS_MAKE_##type##_FIELD_TRAITS(VAR)
#define SKL_RFS_REGISTER_BEGIN(TYPE, ...)                             \
    template<>                                                        \
    struct SRefl::TypeInfo<TYPE> {                                    \
        using class_t = TYPE;                                         \
        static constexpr URefl::string_view _name = #TYPE " [class]"; \
        struct Registry {
#define SKL_RFS_PROPERTY(MEM, ...) \
    static constexpr auto _##MEM = \
        SRefl::field_traits<decltype(&class_t::MEM), class_t SKL_MAKE_TEMPLATE_STRING(#MEM)>{&class_t::MEM, #MEM};
#define SKL_RFS_REGISTER_END() \
    }                          \
    ;                          \
    }                          \
    ;

#define SKL_RFS_ENUM_BEGIN(TYPE)                                                                                 \
    template<>                                                                                                   \
    struct SRefl::TypeInfo<TYPE> : SRefl::enum_traits<TYPE> {                                                    \
        using traits = SRefl::enum_traits<TYPE>;                                                                 \
        using enum_t = traits::type;                                                                             \
        static constexpr URefl::string_view _name = traits::is_scoped ? #TYPE " [enum class]" : #TYPE " [enum]"; \
        static constexpr traits::Entry list[] = {

#define SKL_RFS_ENUM_VALUE(value, name) {value, name},
#define SKL_RFS_ENUM_END() \
    }                      \
    ;                      \
    }                      \
    ;
#define SKL_RFS_NOR_VAR(VAR) \
    SRefl::field_traits<decltype(VAR), void SKL_MAKE_TEMPLATE_STRING(#VAR)> { VAR, #VAR }
// FN_TYPE may be a function type, a function pointer, or a member function
// pointer. normalize_fn_t maps function pointers to function types and
// fn_class_t recovers the class for member pointers.
#define SKL_RFS_OVR_FN(FN, FN_TYPE)                                                                                 \
    SRefl::field_traits<SRefl::normalize_fn_t<FN_TYPE>, SRefl::fn_class_t<FN_TYPE> SKL_MAKE_TEMPLATE_STRING(#FN)> { \
        FN, #FN                                                                                                     \
    }
#define SKL_RFS_NOR_FN(FN) SKL_RFS_OVR_FN(FN, decltype(FN))

// Dynamic registration caps. The sequential registration macros are statement
// lists, so the final array size is not visible to the preprocessor. The macro
// path therefore uses per-registration static arrays (no heap, no static-init
// allocation) with explicit, overridable caps. Users that need exact-size
// constexpr tables can build them directly and adapt them with utils::as_span.
#ifndef SKL_MICS_RFD_MAX_FIELDS
#  define SKL_MICS_RFD_MAX_FIELDS 64
#endif
#ifndef SKL_MICS_RFD_MAX_METHODS
#  define SKL_MICS_RFD_MAX_METHODS 64
#endif
#ifndef SKL_MICS_RFD_MAX_ENUM_ENTRIES
#  define SKL_MICS_RFD_MAX_ENUM_ENTRIES 128
#endif

#define SKL_RFD_REGISTER_BEGIN(ClassName)                                           \
    static void _dyn_refl_register_##ClassName();                                   \
    namespace {                                                                     \
    struct _dyn_refl_init_##ClassName {                                             \
        _dyn_refl_init_##ClassName() noexcept { _dyn_refl_register_##ClassName(); } \
    } _dyn_refl_init_inst_##ClassName;                                              \
    }                                                                               \
    static void _dyn_refl_register_##ClassName() {                                  \
        static bool _dyn_refl_registered_##ClassName = false;                       \
        if (_dyn_refl_registered_##ClassName) return;                               \
        _dyn_refl_registered_##ClassName = true;                                    \
        using Class_t = ClassName;                                                  \
        constexpr const char *_dyn_refl_class_name = #ClassName;                    \
        static DRefl::FieldAccessor _dyn_refl_fields[SKL_MICS_RFD_MAX_FIELDS];      \
        static DRefl::FnInfo _dyn_refl_methods[SKL_MICS_RFD_MAX_METHODS];           \
        static DRefl::Registry::Entry _dyn_refl_entry{};                            \
        decltype(sizeof(0)) _dyn_refl_field_count = 0;                              \
        decltype(sizeof(0)) _dyn_refl_method_count = 0;

#define SKL_RFD_FIELD(member)                                                                                          \
    {                                                                                                                  \
        using _dyn_refl_cls_ = Class_t;                                                                                \
        constexpr auto _mp = &_dyn_refl_cls_::member;                                                                  \
        DRefl::FieldAccessor _acc;                                                                                     \
        _acc.info = DRefl::FieldInfo(#member, DRefl::type_id_of<_dyn_refl_cls_>(),                                     \
            static_cast<decltype(_acc.info.offset)>(__builtin_offsetof(Class_t, member)), DRefl::FieldKind::MemberVar, \
            DRefl::Visibility::Public);                                                                                \
        _acc.info.size = static_cast<decltype(_acc.info.size)>(sizeof(decltype(_dyn_refl_cls_::member)));              \
        _acc.info.alignment = static_cast<decltype(_acc.info.alignment)>(alignof(decltype(_dyn_refl_cls_::member)));   \
        _acc.info.bit_width = _acc.info.size * 8U;                                                                     \
        _acc.getter = DRefl::detail::make_field_getter<_mp>();                                                         \
        _acc.setter = DRefl::detail::make_field_setter<_mp>();                                                         \
        if (_dyn_refl_field_count < SKL_MICS_RFD_MAX_FIELDS) {                                                         \
            _dyn_refl_fields[_dyn_refl_field_count++] = _acc;                                                          \
        } else {                                                                                                       \
            __builtin_trap();                                                                                          \
        }                                                                                                              \
    }

#define SKL_RFD_REGISTER_END()                                                                                       \
    {                                                                                                                \
        _dyn_refl_entry.info =                                                                                       \
            DRefl::TypeInfo{_dyn_refl_class_name, DRefl::type_id_of<Class_t>(), DRefl::Kind::Class, sizeof(Class_t), \
                URefl::span<const DRefl::BaseInfo>{}, URefl::as_span(_dyn_refl_fields, _dyn_refl_field_count),       \
                URefl::as_span(_dyn_refl_methods, _dyn_refl_method_count), nullptr};                                 \
        DRefl::Registry::instance().register_entry(_dyn_refl_entry);                                                 \
    }                                                                                                                \
    }

#define SKL_RFD_ENUM_BEGIN(EnumName)                                                                                  \
    static void _dyn_refl_register_enum_##EnumName();                                                                 \
    namespace {                                                                                                       \
    struct _dyn_refl_init_enum_##EnumName {                                                                           \
        _dyn_refl_init_enum_##EnumName() noexcept { _dyn_refl_register_enum_##EnumName(); }                           \
    } _dyn_refl_init_enum_inst_##EnumName;                                                                            \
    }                                                                                                                 \
    static void _dyn_refl_register_enum_##EnumName() {                                                                \
        static bool _dyn_refl_enum_registered_##EnumName = false;                                                     \
        if (_dyn_refl_enum_registered_##EnumName) return;                                                             \
        _dyn_refl_enum_registered_##EnumName = true;                                                                  \
        using EnumName_t = EnumName;                                                                                  \
        constexpr const char *_dyn_refl_enum_name = #EnumName;                                                        \
        static DRefl::EnumEntry _dyn_refl_entries[SKL_MICS_RFD_MAX_ENUM_ENTRIES];                                     \
        decltype(sizeof(0)) _dyn_refl_entry_count = 0;                                                                \
        static DRefl::EnumInfo _dyn_refl_ei;                                                                          \
        static DRefl::Registry::Entry _dyn_refl_entry{};                                                              \
        _dyn_refl_ei.name = #EnumName;                                                                                \
        _dyn_refl_ei.type_id = DRefl::type_id_of<EnumName_t>();                                                       \
        _dyn_refl_ei.underlying_type_id = DRefl::type_id_of<typename SRefl::enum_traits<EnumName_t>::underlying_t>(); \
        _dyn_refl_ei.is_scoped = SRefl::enum_traits<EnumName_t>::is_scoped;

#define SKL_RFD_ENUM_VALUE(VAL, NAME)                                                                            \
    {                                                                                                            \
        if (_dyn_refl_entry_count < SKL_MICS_RFD_MAX_ENUM_ENTRIES) {                                             \
            _dyn_refl_entries[_dyn_refl_entry_count++] =                                                         \
                DRefl::EnumEntry{static_cast<decltype(DRefl::EnumEntry::value)>(VAL), URefl::string_view(NAME)}; \
        } else {                                                                                                 \
            __builtin_trap();                                                                                    \
        }                                                                                                        \
    }

#define SKL_RFD_ENUM_END()                                                                                       \
    {                                                                                                            \
        _dyn_refl_ei.entries = URefl::as_span(_dyn_refl_entries, _dyn_refl_entry_count);                         \
        _dyn_refl_entry.info = DRefl::TypeInfo{_dyn_refl_enum_name, _dyn_refl_ei.type_id, DRefl::Kind::Enum,     \
            sizeof(EnumName_t), URefl::span<const DRefl::BaseInfo>{}, URefl::span<const DRefl::FieldAccessor>{}, \
            URefl::span<const DRefl::FnInfo>{}, &_dyn_refl_ei};                                                  \
        DRefl::Registry::instance().register_entry(_dyn_refl_entry);                                             \
    }                                                                                                            \
    }

// Portable empty-argument dispatch. `SKL_RFS_CLASS(TYPE)` opens the
// registration and `SKL_RFS_CLASS()` closes it; the same pattern is used for
// enums and the dynamic macros. C++20 __VA_OPT__ is the standard form and
// avoids preprocessor-specific empty-argument behaviour on MSVC/Clang.
#define SKL_PP_CAT(a, b) SKL_PP_CAT_I(a, b)
#define SKL_PP_CAT_I(a, b) a##b
#define SKL_PP_HAS_ARGS(...) __VA_OPT__(1)

#define SKL_RFS_CLASS(...) SKL_PP_CAT(SKL_RFS_CLASS_, SKL_PP_HAS_ARGS(__VA_ARGS__))(__VA_ARGS__)
#define SKL_RFS_CLASS_1(...) SKL_RFS_REGISTER_BEGIN(__VA_ARGS__)
#define SKL_RFS_CLASS_(...) SKL_RFS_REGISTER_END()

#define SKL_RFS_ENUM(...) SKL_PP_CAT(SKL_RFS_ENUM_, SKL_PP_HAS_ARGS(__VA_ARGS__))(__VA_ARGS__)
#define SKL_RFS_ENUM_1(...) SKL_RFS_ENUM_BEGIN(__VA_ARGS__)
#define SKL_RFS_ENUM_(...) SKL_RFS_ENUM_END()

#define SKL_RFD_CLASS(...) SKL_PP_CAT(SKL_RFD_CLASS_, SKL_PP_HAS_ARGS(__VA_ARGS__))(__VA_ARGS__)
#define SKL_RFD_CLASS_1(...) SKL_RFD_REGISTER_BEGIN(__VA_ARGS__)
#define SKL_RFD_CLASS_(...) SKL_RFD_REGISTER_END()

#define SKL_RFD_ENUM(...) SKL_PP_CAT(SKL_RFD_ENUM_, SKL_PP_HAS_ARGS(__VA_ARGS__))(__VA_ARGS__)
#define SKL_RFD_ENUM_1(...) SKL_RFD_ENUM_BEGIN(__VA_ARGS__)
#define SKL_RFD_ENUM_(...) SKL_RFD_ENUM_END()

#define SKL_RFD_PROPERTY(member) SKL_RFD_FIELD(member)

#define SKL_RFD_METHOD(method)                                                    \
    {                                                                             \
        DRefl::FnInfo _fn;                                                        \
        _fn.name = #method;                                                       \
        _fn.is_static = false;                                                    \
        _fn.visibility = DRefl::Visibility::Public;                               \
        _fn.invoker = [](void * /*obj*/, void ** /*args*/, void * /*result*/) {}; \
        if (_dyn_refl_method_count < SKL_MICS_RFD_MAX_METHODS) {                  \
            _dyn_refl_methods[_dyn_refl_method_count++] = _fn;                    \
        } else {                                                                  \
            __builtin_trap();                                                     \
        }                                                                         \
    }

// =============================================================================
// Compact table registration macros
// =============================================================================
// A table is a homogeneous array of {name, member pointer}.  Fields of
// different types and methods of different signatures use separate tables.
#define SKL_RFS_TABLE_BEGIN(NAME) static constexpr auto NAME = ::skl::mics::utils::array {
#define SKL_RFS_TABLE_FIELD(TYPE, MEM) ::skl::mics::ct::table_field<TYPE, decltype(TYPE::MEM)>{#MEM, &TYPE::MEM},
#define SKL_RFS_TABLE_END() \
    }                       \
    ;

#define SKL_RFS_METHOD_TABLE_BEGIN(NAME) static constexpr auto NAME = ::skl::mics::utils::array {
#define SKL_RFS_METHOD(TYPE, MEM) ::skl::mics::ct::table_method<TYPE, decltype(&TYPE::MEM)>{#MEM, &TYPE::MEM},
#define SKL_RFS_METHOD_OVR(TYPE, MEM, PTR_TYPE) \
    ::skl::mics::ct::table_method<TYPE, PTR_TYPE>{#MEM, static_cast<PTR_TYPE>(&TYPE::MEM)},
#define SKL_RFS_METHOD_TABLE_END() \
    }                              \
    ;

#ifdef SKL_MICS_USE_STD_REFLECTION
// Automatic dynamic registration.  These macros are only defined when the
// C++26 backend is enabled; the macro backend keeps SKL_RFD_CLASS/SKL_RFD_ENUM.
#  define SKL_RFD_AUTO(ClassName)                                                               \
      static void _dyn_refl_auto_register_##ClassName();                                        \
      namespace {                                                                               \
      struct _dyn_refl_auto_init_##ClassName {                                                  \
          _dyn_refl_auto_init_##ClassName() noexcept { _dyn_refl_auto_register_##ClassName(); } \
      } _dyn_refl_auto_init_inst_##ClassName;                                                   \
      }                                                                                         \
      static void _dyn_refl_auto_register_##ClassName() {                                       \
          static bool _dyn_refl_auto_registered_##ClassName = false;                            \
          if (_dyn_refl_auto_registered_##ClassName) return;                                    \
          _dyn_refl_auto_registered_##ClassName = true;                                         \
          ::skl::mics::ct::register_reflected_class<ClassName>(#ClassName);                     \
      }

#  define SKL_RFD_ENUM_AUTO(EnumName)                                                                   \
      static void _dyn_refl_auto_register_enum_##EnumName();                                            \
      namespace {                                                                                       \
      struct _dyn_refl_auto_init_enum_##EnumName {                                                      \
          _dyn_refl_auto_init_enum_##EnumName() noexcept { _dyn_refl_auto_register_enum_##EnumName(); } \
      } _dyn_refl_auto_init_enum_inst_##EnumName;                                                       \
      }                                                                                                 \
      static void _dyn_refl_auto_register_enum_##EnumName() {                                           \
          static bool _dyn_refl_auto_registered_enum_##EnumName = false;                                \
          if (_dyn_refl_auto_registered_enum_##EnumName) return;                                        \
          _dyn_refl_auto_registered_enum_##EnumName = true;                                             \
          ::skl::mics::ct::register_reflected_enum<EnumName>(#EnumName);                                \
      }
#endif

#endif   // SKL_MICS_MACROS_H_
