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

export module skl.mics.comptime:config;

import std.compat;

export namespace skl::mics::ct {
#ifndef MAX_TEMPLATE_DEPTH
#  define MAX_TEMPLATE_DEPTH std::numeric_limits<template_depth>::max()
using template_depth = uint8_t;
#endif
#ifndef MAX_TEMPLATE_CONSTANTS
#  define MAX_TEMPLATE_CONSTANTS std::numeric_limits<template_constants>::max()
using template_constants = uint8_t;
#endif

// `__has_builtin` is a Clang/GCC preprocessor operator. Probe it through a macro
// so a compiler that does not provide it (notably MSVC, which warns C4067 when
// it meets `__has_builtin(...)`) never parses the operator: combining it with
// `&&` on a single `#if` line still emits that warning.
#if defined(__has_builtin)
#  define SKL_CT_HAS_VIRTUAL_BASE_OF __has_builtin(__builtin_is_virtual_base_of)
#else
#  define SKL_CT_HAS_VIRTUAL_BASE_OF 0
#endif

#if SKL_CT_HAS_VIRTUAL_BASE_OF

template<class Base, class Derived>
struct is_virtual_base_of : public std::bool_constant<__builtin_is_virtual_base_of(Base, Derived)> {};

#else
template<class T, class U>
constexpr bool __base_is_virtual_base_of(...) {
    return true;
}

// An unambiguous downcast selects the `int` overload.  With a virtual base the
// conversion is ambiguous, the requirement is not satisfied, and the ellipsis
// overload above reports `true`.
template<class T, class U>
    requires requires { (U *)(std::declval<T *>()); }
constexpr bool __base_is_virtual_base_of(int) {
    return false;
}
template<class T, class U>
struct is_virtual_base_of
    : public std::integral_constant<bool,
          std::is_base_of_v<T, U> && __base_is_virtual_base_of<T, U>(0) && !__base_is_virtual_base_of<U, T>(0)> {};
template<class Base, class Derived>
struct is_virtual_base_of<Base &, Derived> : public std::false_type {};
template<class Base, class Derived>
struct is_virtual_base_of<Base, Derived &> : public std::false_type {};
template<class Base, class Derived>
struct is_virtual_base_of<Base &, Derived &> : public std::false_type {};

#endif

#undef SKL_CT_HAS_VIRTUAL_BASE_OF
template<class Base, class Derived>
inline constexpr bool is_virtual_base_of_v = is_virtual_base_of<Base, Derived>::value;


template<typename... Args>
struct type_list {
    static constexpr template_depth count = sizeof...(Args);
};

using empty_list = type_list<>;

template<typename T>
struct is_type_list_of : std::false_type {};
template<typename... Args>
struct is_type_list_of<type_list<Args...>> : std::true_type {};
template<typename T>
inline constexpr bool is_type_list_of_v = is_type_list_of<T>::value;

}   // namespace skl::mics::ct
