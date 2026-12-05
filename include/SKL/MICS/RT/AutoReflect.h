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

#include <tuple>
#include <type_traits>
#include <utility>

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

// Returns INVALID_TYPE_ID for types that are not tagged and for types that the
// MICS type hash cannot represent (function, member-pointer and array types).
template<typename T>
constexpr skl::mics::rt::TypeId safe_type_id() noexcept {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (std::is_void_v<U> || std::is_arithmetic_v<U>) {
        return skl::mics::rt::type_id_of<U>();
    } else if constexpr (std::is_enum_v<U> || std::is_class_v<U> || std::is_union_v<U>) {
        if constexpr (skl::mics::util::type_tag<U>::defined) {
            return skl::mics::rt::type_id_of<U>();
        } else {
            return skl::mics::rt::INVALID_TYPE_ID;
        }
    } else if constexpr (std::is_pointer_v<U>) {
        using Pointee = std::remove_pointer_t<U>;
        if constexpr (std::is_function_v<Pointee>) {
            return skl::mics::rt::INVALID_TYPE_ID;
        } else if constexpr (std::is_enum_v<Pointee> || std::is_class_v<Pointee> || std::is_union_v<Pointee>) {
            if constexpr (skl::mics::util::type_tag<Pointee>::defined) {
                return skl::mics::rt::type_id_of<U>();
            } else {
                return skl::mics::rt::INVALID_TYPE_ID;
            }
        } else {
            return skl::mics::rt::type_id_of<U>();
        }
    } else {
        return skl::mics::rt::INVALID_TYPE_ID;
    }
}

template<typename Tuple, std::size_t... I>
constexpr void fill_param_types(skl::mics::rt::ParamInfo *infos, std::index_sequence<I...>) {
    ((infos[I].type_id = safe_type_id<std::tuple_element_t<I, Tuple>>()), ...);
}

template<std::meta::info Method, std::size_t N>
constexpr void fill_param_names(skl::mics::rt::ParamInfo *infos) {
    static constexpr auto params = std::define_static_array(std::meta::parameters_of(Method));
    std::size_t i = 0;
    template for (constexpr auto p : params) {
        if (i < N) {
            infos[i].name = std::meta::has_identifier(p)
                              ? std::define_static_string(std::meta::identifier_of(p))
                              : nullptr;
            ++i;
        }
    }
}

template<auto MemberPtr, typename Tuple>
struct method_param_table {
    static constexpr std::size_t size = std::tuple_size_v<Tuple>;
    static inline skl::mics::rt::ParamInfo values[size == 0 ? 1 : size]{};
};

template<typename A>
A unpack_arg(void *p) {
    using U = std::remove_reference_t<A>;
    if constexpr (std::is_rvalue_reference_v<A>) {
        return std::move(*static_cast<U *>(p));
    } else {
        return *static_cast<U *>(p);
    }
}

template<typename A, typename T>
decltype(auto) forward_arg(T &&value) {
    if constexpr (std::is_rvalue_reference_v<A>) {
        return std::move(value);
    } else {
        return static_cast<T &&>(value);
    }
}

template<typename R, auto MemberPtr, uint8_t Qual, typename C, typename... A, std::size_t... I>
R call_member(void *obj, std::tuple<A...> &tuple, std::index_sequence<I...>) {
    if constexpr ((Qual & fn_qualify::SREFL_VOLATILE) != 0 && (Qual & fn_qualify::SREFL_RVALUE) != 0) {
        return (std::move(*static_cast<volatile C *>(obj)).*MemberPtr)(forward_arg<A>(std::get<I>(tuple))...);
    } else if constexpr ((Qual & fn_qualify::SREFL_VOLATILE) != 0) {
        return (static_cast<volatile C *>(obj)->*MemberPtr)(forward_arg<A>(std::get<I>(tuple))...);
    } else if constexpr ((Qual & fn_qualify::SREFL_RVALUE) != 0) {
        return (std::move(*static_cast<C *>(obj)).*MemberPtr)(forward_arg<A>(std::get<I>(tuple))...);
    } else {
        return (static_cast<C *>(obj)->*MemberPtr)(forward_arg<A>(std::get<I>(tuple))...);
    }
}

template<typename R, auto FnPtr, typename... A, std::size_t... I>
R call_static(std::tuple<A...> &tuple, std::index_sequence<I...>) {
    if constexpr (std::is_void_v<R>) {
        FnPtr(forward_arg<A>(std::get<I>(tuple))...);
    } else {
        return FnPtr(forward_arg<A>(std::get<I>(tuple))...);
    }
}

template<auto MemberPtr, typename R, typename C, typename... A>
void invoke_method_impl(void *obj, void **args, void *result, std::tuple<A...> *) {
    using pointer_t = std::remove_cv_t<decltype(MemberPtr)>;
    constexpr uint8_t qual = fn_traits<pointer_t, C>::modifie;

    auto invoke = [&]<std::size_t... I>(std::index_sequence<I...>) -> R {
        auto tuple = std::tuple<A...>{unpack_arg<A>(args[I])...};
        if constexpr (std::is_member_function_pointer_v<pointer_t>) {
            return call_member<R, MemberPtr, qual, C>(obj, tuple, std::index_sequence<I...>{});
        } else {
            return call_static<R, MemberPtr>(tuple, std::index_sequence<I...>{});
        }
    };

    if constexpr (std::is_void_v<R>) {
        invoke(std::index_sequence_for<A...>{});
    } else {
        decltype(auto) value = invoke(std::index_sequence_for<A...>{});
        if (result) {
            if constexpr (std::is_reference_v<R>) {
                using U = std::remove_reference_t<R>;
                if constexpr (!std::is_array_v<U>) *static_cast<U *>(result) = value;
            } else if constexpr (std::is_move_assignable_v<R> || std::is_copy_assignable_v<R>) {
                *static_cast<R *>(result) = std::forward<decltype(value)>(value);
            } else {
                (void)value;
            }
        }
    }
}

template<auto MemberPtr>
void invoke_reflected_method(void *obj, void **args, void *result) {
    using pointer_t = std::remove_cv_t<decltype(MemberPtr)>;
    using traits = fn_type<pointer_t, void>;
    using args_t = typename traits::args_t;
    invoke_method_impl<MemberPtr, typename traits::ret_t, typename traits::class_t>(
        obj, args, result, static_cast<args_t *>(nullptr));
}

template<typename T>
inline void register_reflected_class(const char *name) noexcept {
    static constexpr auto ctx = std::meta::access_context::current();
    static constexpr auto members =
        std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx));

    static skl::mics::rt::FieldAccessor fields[members.size()];
    std::size_t field_count = 0;
    template for (constexpr auto m : members) {
        if constexpr (std::meta::has_identifier(m) && std::meta::is_public(m) && !std::meta::is_bit_field(m)) {
            constexpr auto member_ptr = &[:m:];
            skl::mics::rt::FieldAccessor accessor;
            accessor.info = skl::mics::rt::FieldInfo(
                std::define_static_string(std::meta::identifier_of(m)), skl::mics::rt::type_id_of<T>(),
                static_cast<uint32_t>(std::meta::offset_of(m).bytes), skl::mics::rt::FieldKind::MemberVar,
                reflected_visibility(m));
            accessor.info.size = static_cast<uint32_t>(std::meta::size_of(std::meta::type_of(m)));
            accessor.info.alignment = static_cast<uint32_t>(std::meta::alignment_of(std::meta::type_of(m)));
            accessor.info.bit_offset = static_cast<uint32_t>(std::meta::offset_of(m).bits);
            accessor.info.bit_width = static_cast<uint32_t>(std::meta::bit_size_of(m));
            accessor.info.is_bit_field = std::meta::is_bit_field(m);
            accessor.getter = skl::mics::rt::detail::make_field_getter<member_ptr>();
            accessor.setter = skl::mics::rt::detail::make_field_setter<member_ptr>();
            fields[field_count++] = accessor;
        }
    }

    static constexpr auto base_members = std::define_static_array(std::meta::bases_of(^^T, ctx));
    static skl::mics::rt::BaseInfo bases[base_members.size()];
    std::size_t base_count = 0;
    template for (constexpr auto b : base_members) {
        using base_t = typename[: std::meta::type_of(b) :];
        const char *base_name =
            std::meta::has_identifier(b)
                ? std::define_static_string(std::meta::identifier_of(b))
                : std::define_static_string(std::meta::display_string_of(std::meta::type_of(b)));
        bases[base_count++] = skl::mics::rt::BaseInfo{safe_type_id<base_t>(), base_name,
            static_cast<int32_t>(std::meta::offset_of(b).bytes), static_cast<uint32_t>(sizeof(base_t)),
            static_cast<uint32_t>(alignof(base_t))};
    }

    static constexpr auto all_members = std::define_static_array(std::meta::members_of(^^T, ctx));
    static skl::mics::rt::FnInfo methods[all_members.size()];
    std::size_t method_count = 0;
    template for (constexpr auto m : all_members) {
        if constexpr (std::meta::is_function(m) && !std::meta::is_special_member_function(m)
                      && !std::meta::is_function_template(m) && !std::meta::is_deleted(m)
                      && !std::meta::is_pure_virtual(m) && std::meta::has_identifier(m)
                      && std::meta::is_public(m)) {
            constexpr auto member_ptr = &[:m:];
            using pointer_t = std::remove_cv_t<decltype(member_ptr)>;
            using traits = fn_type<pointer_t, void>;
            if constexpr (!traits::is_variadic) {
                using args_t = typename traits::args_t;
                constexpr std::size_t param_count = std::tuple_size_v<args_t>;
                using params_t = method_param_table<member_ptr, args_t>;
                fill_param_types<args_t>(params_t::values, std::make_index_sequence<param_count>{});
                fill_param_names<m, param_count>(params_t::values);

                constexpr uint8_t qualifiers =
                    fn_traits<pointer_t, typename traits::class_t>::modifie;
                skl::mics::rt::FnInfo info;
                info.name = std::define_static_string(std::meta::identifier_of(m));
                info.return_type_id = safe_type_id<typename traits::ret_t>();
                info.params = skl::mics::util::as_span(params_t::values, param_count);
                info.invoker = &invoke_reflected_method<member_ptr>;
                info.visibility = reflected_visibility(m);
                info.is_const = (qualifiers & fn_qualify::SREFL_CONST) != 0;
                info.is_static = !std::is_member_function_pointer_v<pointer_t>;
                info.is_virtual = std::meta::is_virtual(m);
                info.is_noexcept = (qualifiers & fn_qualify::SREFL_NOEXCEPT) != 0;
                info.is_variadic = traits::is_variadic;
                info.qualifiers = qualifiers;
                info.qualified_hash = fn_traits<pointer_t, typename traits::class_t>::qualified_hash;
                methods[method_count++] = info;
            }
        }
    }

    static skl::mics::rt::Registry::Entry entry{};
    entry.info = skl::mics::rt::TypeInfo{name, skl::mics::rt::type_id_of<T>(), skl::mics::rt::Kind::Class,
        sizeof(T), skl::mics::util::as_span(bases, base_count),
        skl::mics::util::as_span(fields, field_count), skl::mics::util::as_span(methods, method_count), nullptr};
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

// Overload selection helpers.  find_method() in TypeInfo returns the first
// matching name; these helpers let callers disambiguate overloads by return
// type or by parameter count.
inline const skl::mics::rt::FnInfo *find_method_by_return_type(
    const skl::mics::rt::TypeInfo &type, const char *name, skl::mics::rt::TypeId return_id) noexcept {
    if (!name) return nullptr;
    for (const auto &method : type.methods) {
        if (method.name && skl::mics::util::string_view(method.name) == name
            && method.return_type_id == return_id) {
            return &method;
        }
    }
    return nullptr;
}

inline const skl::mics::rt::FnInfo *find_method_by_arity(
    const skl::mics::rt::TypeInfo &type, const char *name, std::size_t arity) noexcept {
    if (!name) return nullptr;
    for (const auto &method : type.methods) {
        if (method.name && skl::mics::util::string_view(method.name) == name && method.params.size() == arity) {
            return &method;
        }
    }
    return nullptr;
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
