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
#include "SKL/HLMD/HLMD.h"   // IWYU pragma: keep

export module skl.mics.comptime:traits.function;

import std.compat;
import skl.mics.utils;
export import :traits.string;
import :config;

export namespace skl::mics::ct {

// A type that fn_type and fn_traits can decompose: a function type, a function
// pointer, or a member function pointer.  The cv/ref/noexcept matrix below is
// still spelled out with specializations, but an unsupported T now fails this
// constraint with a readable message instead of an incomplete-type error.
template<typename T>
concept function_type = std::is_function_v<T>
                     || (std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>>)
                     || std::is_member_function_pointer_v<T>;

// ---------------------------------------------------------------------------
// Function type decomposition
// ---------------------------------------------------------------------------
// fn_type is intentionally independent of cv/ref/noexcept.  The qualifier
// matrix lives in fn_traits; fn_type only answers "what are the return type,
// class type, argument types, and is this a C-style variadic function?".
template<typename T, typename Class = void>
struct fn_type {
    static_assert(
        function_type<T>, "fn_type<T, Class>: T must be a function type, function pointer, or member function pointer");
};

// Non-variadic free functions.
template<typename Ret, typename... Args, typename Class>
struct fn_type<Ret(Args...), Class> {
    using ret_t = Ret;
    using class_t = Class;
    using args_t = std::tuple<Args...>;
    static constexpr bool is_variadic = false;
};
template<typename Ret, typename... Args, typename Class>
struct fn_type<Ret (*)(Args...), Class> : fn_type<Ret(Args...), Class> {};
template<typename Ret, typename... Args, typename Class>
struct fn_type<Ret(Args...) noexcept, Class> : fn_type<Ret(Args...), Class> {};
template<typename Ret, typename... Args, typename Class>
struct fn_type<Ret (*)(Args...) noexcept, Class> : fn_type<Ret(Args...), Class> {};

// C-style variadic free functions: Ret(Args..., ...) and Ret(...).
template<typename Ret, typename... Args, typename Class>
struct fn_type<Ret(Args..., ...), Class> {
    using ret_t = Ret;
    using class_t = Class;
    using args_t = std::tuple<Args...>;
    static constexpr bool is_variadic = true;
};
template<typename Ret, typename... Args, typename Class>
struct fn_type<Ret (*)(Args..., ...), Class> : fn_type<Ret(Args..., ...), Class> {};
template<typename Ret, typename... Args, typename Class>
struct fn_type<Ret(Args..., ...) noexcept, Class> : fn_type<Ret(Args..., ...), Class> {};
template<typename Ret, typename... Args, typename Class>
struct fn_type<Ret (*)(Args..., ...) noexcept, Class> : fn_type<Ret(Args..., ...), Class> {};

// Member function types.  Generate the full 24-combination cv/ref/noexcept
// matrix for both fixed-arity and C-style variadic member functions so direct
// fn_type<T, Class> users get the same coverage as fn_traits.
#define DEF_MEM_FN_TYPE(modifier)                            \
    template<typename Ret, typename Class, typename... Args> \
    struct fn_type<Ret (Class::*)(Args...) modifier> {       \
        using ret_t = Ret;                                   \
        using class_t = Class;                               \
        using args_t = std::tuple<Args...>;                  \
        static constexpr bool is_variadic = false;           \
    };

#define DEF_MEM_VAR_FN_TYPE(modifier)                        \
    template<typename Ret, typename Class, typename... Args> \
    struct fn_type<Ret (Class::*)(Args..., ...) modifier> {  \
        using ret_t = Ret;                                   \
        using class_t = Class;                               \
        using args_t = std::tuple<Args...>;                  \
        static constexpr bool is_variadic = true;            \
    };

#define DEF_MEM_FN_TYPES(modifier) DEF_MEM_FN_TYPE(modifier) DEF_MEM_VAR_FN_TYPE(modifier)

DEF_MEM_FN_TYPES()
DEF_MEM_FN_TYPES(const)
DEF_MEM_FN_TYPES(volatile)
DEF_MEM_FN_TYPES(const volatile)
DEF_MEM_FN_TYPES(&)
DEF_MEM_FN_TYPES(const &)
DEF_MEM_FN_TYPES(volatile &)
DEF_MEM_FN_TYPES(const volatile &)
DEF_MEM_FN_TYPES(&&)
DEF_MEM_FN_TYPES(const &&)
DEF_MEM_FN_TYPES(volatile &&)
DEF_MEM_FN_TYPES(const volatile &&)
DEF_MEM_FN_TYPES(noexcept)
DEF_MEM_FN_TYPES(const noexcept)
DEF_MEM_FN_TYPES(volatile noexcept)
DEF_MEM_FN_TYPES(const volatile noexcept)
DEF_MEM_FN_TYPES(& noexcept)
DEF_MEM_FN_TYPES(const & noexcept)
DEF_MEM_FN_TYPES(volatile & noexcept)
DEF_MEM_FN_TYPES(const volatile & noexcept)
DEF_MEM_FN_TYPES(&& noexcept)
DEF_MEM_FN_TYPES(const && noexcept)
DEF_MEM_FN_TYPES(volatile && noexcept)
DEF_MEM_FN_TYPES(const volatile && noexcept)

#undef DEF_MEM_FN_TYPES
#undef DEF_MEM_FN_TYPE
#undef DEF_MEM_VAR_FN_TYPE

#define SREFL_FNT_HELP(fn, ...)                                                                      \
    HLMD__VA_OPT__((decltype(HLMD_GET_OTHER_ARGS(__VA_ARGS__) HLMD_GET_FIRST_ARGS(__VA_ARGS__)::fn), \
                       HLMD_GET_FIRST_ARGS(__VA_ARGS__)),                                            \
        (decltype(fn)), HLMD_GET_FIRST_ARGS(__VA_ARGS__))

// Normalize a function pointer to its function type.  This is used by the
// free-function registration macro so that `void(*)(int)` and `void(int)` are
// treated as the same function type.
template<typename T>
struct normalize_fn {
    using type = T;
};
template<typename Ret, typename... Args>
struct normalize_fn<Ret (*)(Args...)> {
    using type = Ret(Args...);
};
template<typename Ret, typename... Args>
struct normalize_fn<Ret (*)(Args...) noexcept> {
    using type = Ret(Args...) noexcept;
};
template<typename Ret, typename... Args>
struct normalize_fn<Ret (*)(Args..., ...)> {
    using type = Ret(Args..., ...);
};
template<typename Ret, typename... Args>
struct normalize_fn<Ret (*)(Args..., ...) noexcept> {
    using type = Ret(Args..., ...) noexcept;
};
template<typename T>
using normalize_fn_t = typename normalize_fn<T>::type;

// Class type of a member function pointer, or void for a free function.
template<typename T>
using fn_class_t = typename fn_type<normalize_fn_t<T>, void>::class_t;

// A class hash is only available when the class was registered with
// STATIC_TYPE_TAG.  Do not force every reflected class to register just to use
// a member function trait; an unregistered class contributes 0, and the caller
// can still use the qualifier-only identity.
template<typename T>
constexpr skl::mics::utils::hash64_t stable_type_hash_or_zero() noexcept {
    if constexpr (skl::mics::utils::type_tag<T>::defined) {
        return skl::mics::utils::type_hash_v<T>;
    } else {
        return 0;
    }
}

template<skl::mics::utils::hash64_t Sig, uint8_t Mod, typename Class, bool IsMember>
constexpr skl::mics::utils::hash64_t make_qualified_hash() noexcept {
    skl::mics::utils::hash64_t h = skl::mics::utils::mix(Sig, static_cast<skl::mics::utils::hash64_t>(Mod) + 0x100ULL);
    if constexpr (IsMember) {
        h = skl::mics::utils::mix(h, stable_type_hash_or_zero<Class>());
    }
    return h;
}

template<typename T, typename Class = void, skl::mics::ct::template_string Name = "">
struct __base_fn_traits {
    static_assert(function_type<T>, "__base_fn_traits<T, Class, Name>: unsupported function type");
};

// ---------------------------------------------------------------------------
// Non-member function bases
// ---------------------------------------------------------------------------
template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>
struct __base_fn_traits<Ret(Args...), Class, Name> : fn_type<Ret(Args...), Class> {
    static constexpr auto name = Name;
    static constexpr bool is_member = false;
    static constexpr bool is_static = true;   // free or static entity, not a non-static member
    static constexpr bool is_variadic = false;
    static constexpr template_depth params_count = sizeof...(Args);
    static constexpr skl::mics::utils::hash64_t hash =
        skl::mics::utils::compute_fn_hash<skl::mics::utils::type_hash_v<Ret>, skl::mics::utils::type_hash_v<Args>...>();
};
template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>
struct __base_fn_traits<Ret (*)(Args...), Class, Name> : __base_fn_traits<Ret(Args...), Class, Name> {};
template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>
struct __base_fn_traits<Ret(Args...) noexcept, Class, Name> : __base_fn_traits<Ret(Args...), Class, Name> {};
template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>
struct __base_fn_traits<Ret (*)(Args...) noexcept, Class, Name> : __base_fn_traits<Ret(Args...), Class, Name> {};

template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>
struct __base_fn_traits<Ret(Args..., ...), Class, Name> : fn_type<Ret(Args..., ...), Class> {
    static constexpr auto name = Name;
    static constexpr bool is_member = false;
    static constexpr bool is_static = true;
    static constexpr bool is_variadic = true;
    static constexpr template_depth params_count = sizeof...(Args);
    static constexpr skl::mics::utils::hash64_t signature =
        skl::mics::utils::compute_fn_hash<skl::mics::utils::type_hash_v<Ret>, skl::mics::utils::type_hash_v<Args>...>();
    static constexpr skl::mics::utils::hash64_t hash =
        skl::mics::utils::mix(signature, skl::mics::utils::cstr64("variadic"));
};
template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>
struct __base_fn_traits<Ret (*)(Args..., ...), Class, Name> : __base_fn_traits<Ret(Args..., ...), Class, Name> {};
template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>
struct __base_fn_traits<Ret(Args..., ...) noexcept, Class, Name> : __base_fn_traits<Ret(Args..., ...), Class, Name> {};
template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>
struct __base_fn_traits<Ret (*)(Args..., ...) noexcept, Class, Name>
    : __base_fn_traits<Ret(Args..., ...), Class, Name> {};

// ---------------------------------------------------------------------------
// Member function bases
// ---------------------------------------------------------------------------
template<skl::mics::ct::template_string Name, typename Ret, typename Class, typename... Args>
struct __base_fn_traits<Ret (Class::*)(Args...), Class, Name> : fn_type<Ret (Class::*)(Args...)> {
    static constexpr auto name = Name;
    static constexpr bool is_member = true;
    static constexpr bool is_static = false;
    static constexpr bool is_variadic = false;
    static constexpr template_depth params_count = sizeof...(Args);
    static constexpr skl::mics::utils::hash64_t hash =
        skl::mics::utils::compute_fn_hash<skl::mics::utils::type_hash_v<Ret>, skl::mics::utils::type_hash_v<Args>...>();
};
template<skl::mics::ct::template_string Name, typename Ret, typename Class, typename... Args>
struct __base_fn_traits<Ret (Class::*)(Args...) noexcept, Class, Name>
    : __base_fn_traits<Ret (Class::*)(Args...), Class, Name> {};

template<skl::mics::ct::template_string Name, typename Ret, typename Class, typename... Args>
struct __base_fn_traits<Ret (Class::*)(Args..., ...), Class, Name> : fn_type<Ret (Class::*)(Args..., ...)> {
    static constexpr auto name = Name;
    static constexpr bool is_member = true;
    static constexpr bool is_static = false;
    static constexpr bool is_variadic = true;
    static constexpr template_depth params_count = sizeof...(Args);
    static constexpr skl::mics::utils::hash64_t signature =
        skl::mics::utils::compute_fn_hash<skl::mics::utils::type_hash_v<Ret>, skl::mics::utils::type_hash_v<Args>...>();
    static constexpr skl::mics::utils::hash64_t hash =
        skl::mics::utils::mix(signature, skl::mics::utils::cstr64("variadic"));
};
template<skl::mics::ct::template_string Name, typename Ret, typename Class, typename... Args>
struct __base_fn_traits<Ret (Class::*)(Args..., ...) noexcept, Class, Name>
    : __base_fn_traits<Ret (Class::*)(Args..., ...), Class, Name> {};

template<typename T, typename Class = void, skl::mics::ct::template_string Name = "">
struct fn_traits {
    static_assert(function_type<T>, "fn_traits<T, Class, Name>: unsupported function type");
};

namespace fn_qualify {
inline constexpr uint8_t SREFL_NOTHING = 0x00;
inline constexpr uint8_t SREFL_NOEXCEPT = 0x01;
inline constexpr uint8_t SREFL_CONST = 0x02;
inline constexpr uint8_t SREFL_VOLATILE = 0x04;
inline constexpr uint8_t SREFL_CV = 0x06;
inline constexpr uint8_t SREFL_LVALUE = 0x08;
inline constexpr uint8_t SREFL_RVALUE = 0x10;
inline constexpr uint8_t SREFL_VARIADIC = 0x20;
}   // namespace fn_qualify

// NOLINTBEGIN
// Common fields for a fn_traits specialization.  `hash` stays the ABI-style
// signature hash (return + named parameter types); `qualified_hash` is the
// unique function-type identity including cv/ref/noexcept/variadic and, for
// member functions whose class is registered, the class hash.
#define SKL_FN_TRAITS_COMMON(Mod, IsVar)                                     \
    static constexpr uint8_t modifie = (Mod);                                \
    static constexpr bool is_variadic = (IsVar);                             \
    static constexpr skl::mics::utils::hash64_t signature_hash = base::hash; \
    static constexpr skl::mics::utils::hash64_t qualified_hash =             \
        make_qualified_hash<base::hash, (Mod), Class, base::is_member>()

#define DEF_NOMEM_FN_TRAITS(modifier, value)                                                                      \
    template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>                 \
    struct fn_traits<Ret(Args...) modifier, Class, Name> : __base_fn_traits<Ret(Args...) modifier, Class, Name> { \
        using base = __base_fn_traits<Ret(Args...) modifier, Class, Name>;                                        \
        using fn_ptr = Ret (*)(Args...) modifier;                                                                 \
        using fn_t = Ret(Args...) modifier;                                                                       \
        using type = fn_t;                                                                                        \
        SKL_FN_TRAITS_COMMON(value, false);                                                                       \
    };                                                                                                            \
    template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args>                 \
    struct fn_traits<Ret (*)(Args...) modifier, Class, Name> : fn_traits<Ret(Args...) modifier, Class, Name> {};

#define DEF_NOMEM_VAR_FN_TRAITS(modifier, value)                                                  \
    template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args> \
    struct fn_traits<Ret(Args..., ...) modifier, Class, Name>                                     \
        : __base_fn_traits<Ret(Args..., ...) modifier, Class, Name> {                             \
        using base = __base_fn_traits<Ret(Args..., ...) modifier, Class, Name>;                   \
        using fn_ptr = Ret (*)(Args..., ...) modifier;                                            \
        using fn_t = Ret(Args..., ...) modifier;                                                  \
        using type = fn_t;                                                                        \
        SKL_FN_TRAITS_COMMON((value) | fn_qualify::SREFL_VARIADIC, true);                         \
    };                                                                                            \
    template<skl::mics::ct::template_string Name, typename Class, typename Ret, typename... Args> \
    struct fn_traits<Ret (*)(Args..., ...) modifier, Class, Name>                                 \
        : fn_traits<Ret(Args..., ...) modifier, Class, Name> {};

#define DEF_MEM_FN_TRAITS(modifier, value)                                                        \
    template<skl::mics::ct::template_string Name, typename Ret, typename Class, typename... Args> \
    struct fn_traits<Ret (Class::*)(Args...) modifier, Class, Name>                               \
        : __base_fn_traits<Ret (Class::*)(Args...), Class, Name> {                                \
        using base = __base_fn_traits<Ret (Class::*)(Args...), Class, Name>;                      \
        using m_fn_ptr = Ret (Class::*)(Args...) modifier;                                        \
        using fn_t = m_fn_ptr;                                                                    \
        using type = fn_t;                                                                        \
        SKL_FN_TRAITS_COMMON(value, false);                                                       \
    };

#define DEF_MEM_VAR_FN_TRAITS(modifier, value)                                                    \
    template<skl::mics::ct::template_string Name, typename Ret, typename Class, typename... Args> \
    struct fn_traits<Ret (Class::*)(Args..., ...) modifier, Class, Name>                          \
        : __base_fn_traits<Ret (Class::*)(Args..., ...), Class, Name> {                           \
        using base = __base_fn_traits<Ret (Class::*)(Args..., ...), Class, Name>;                 \
        using m_fn_ptr = Ret (Class::*)(Args..., ...) modifier;                                   \
        using fn_t = m_fn_ptr;                                                                    \
        using type = fn_t;                                                                        \
        SKL_FN_TRAITS_COMMON((value) | fn_qualify::SREFL_VARIADIC, true);                         \
    };

DEF_NOMEM_FN_TRAITS(, 0x00)
DEF_NOMEM_FN_TRAITS(noexcept, 0x01)
DEF_NOMEM_VAR_FN_TRAITS(, 0x00)
DEF_NOMEM_VAR_FN_TRAITS(noexcept, 0x01)

#define DEF_ALL_MEM_FN_TRAITS(modifier, value) \
    DEF_MEM_FN_TRAITS(modifier, value)         \
    DEF_MEM_VAR_FN_TRAITS(modifier, value)

DEF_ALL_MEM_FN_TRAITS(, 0x00)
DEF_ALL_MEM_FN_TRAITS(const, 0x02)
DEF_ALL_MEM_FN_TRAITS(volatile, 0x04)
DEF_ALL_MEM_FN_TRAITS(const volatile, 0x06)
DEF_ALL_MEM_FN_TRAITS(&, 0x08)
DEF_ALL_MEM_FN_TRAITS(const &, 0x0A)
DEF_ALL_MEM_FN_TRAITS(volatile &, 0x0C)
DEF_ALL_MEM_FN_TRAITS(const volatile &, 0x0E)
DEF_ALL_MEM_FN_TRAITS(&&, 0x10)
DEF_ALL_MEM_FN_TRAITS(const &&, 0x12)
DEF_ALL_MEM_FN_TRAITS(volatile &&, 0x14)
DEF_ALL_MEM_FN_TRAITS(const volatile &&, 0x16)
DEF_ALL_MEM_FN_TRAITS(noexcept, 0x01)
DEF_ALL_MEM_FN_TRAITS(const noexcept, 0x03)
DEF_ALL_MEM_FN_TRAITS(volatile noexcept, 0x05)
DEF_ALL_MEM_FN_TRAITS(const volatile noexcept, 0x07)
DEF_ALL_MEM_FN_TRAITS(& noexcept, 0x09)
DEF_ALL_MEM_FN_TRAITS(const & noexcept, 0x0B)
DEF_ALL_MEM_FN_TRAITS(volatile & noexcept, 0x0D)
DEF_ALL_MEM_FN_TRAITS(const volatile & noexcept, 0x0F)
DEF_ALL_MEM_FN_TRAITS(&& noexcept, 0x11)
DEF_ALL_MEM_FN_TRAITS(const && noexcept, 0x13)
DEF_ALL_MEM_FN_TRAITS(volatile && noexcept, 0x15)
DEF_ALL_MEM_FN_TRAITS(const volatile && noexcept, 0x17)

#undef DEF_ALL_MEM_FN_TRAITS
#undef DEF_MEM_VAR_FN_TRAITS
#undef DEF_MEM_FN_TRAITS
#undef DEF_NOMEM_VAR_FN_TRAITS
#undef DEF_NOMEM_FN_TRAITS
#undef SKL_FN_TRAITS_COMMON
// NOLINTEND

}   // namespace skl::mics::ct
