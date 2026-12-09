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

export module skl.mics.comptime:fp.base;

import std.compat;
import :config;

export namespace skl::mics::ct::fp {
template<typename...>
inline constexpr bool dependent_false = false;

// Index into the pack directly. The primary keeps an undefined `type` but
// reports why the specialization was not selected.
template<typename T, template_constants N>
struct base_nth {
    static_assert(dependent_false<T>, "base_nth<T, N>: T must be a type_list with an in-range index");
};
template<typename... Ts, template_constants N>
    requires(N < sizeof...(Ts))
struct base_nth<type_list<Ts...>, N> {
    using type = std::tuple_element_t<N, std::tuple<Ts...>>;
};
template<typename T>
struct base_head;
template<typename T, typename... Remains>
struct base_head<type_list<T, Remains...>> {
    using type = T;
};
template<typename T>
struct base_other;
template<typename T, typename... Remains>
struct base_other<type_list<T, Remains...>> {
    using type = type_list<Remains...>;
};
template<typename TypeList>
struct base_tail {
    static_assert(TypeList::count > 0, "Error: type_list is empty");
    using type = typename base_nth<TypeList, TypeList::count - 1>::type;
};

template<typename, typename>
struct base_push_front;
template<typename... Args, typename T>
struct base_push_front<T, type_list<Args...>> {
    using type = type_list<T, Args...>;
    using push_t = T;
};

template<typename T, typename TypeList>
struct base_push_back;
template<typename T, typename... Args>
struct base_push_back<T, type_list<Args...>> {
    using type = type_list<Args..., T>;
    using push_t = T;
};

template<typename TypeList>
struct base_pop_front;
template<typename T, typename... Args>
struct base_pop_front<type_list<T, Args...>> {
    using type = type_list<Args...>;
    using pop_t = T;
};
template<>
struct base_pop_front<type_list<>> {
    using type = type_list<>;
};

template<typename TypeList>
struct base_pop_back;
template<typename T>
struct base_pop_back<type_list<T>> {
    using type = type_list<>;
    using pop_t = T;
};
template<typename T, typename U, typename... Args>
struct base_pop_back<type_list<T, U, Args...>> {
    using type = typename base_push_front<T, typename base_pop_back<type_list<U, Args...>>::type>::type;
    using pop_t = T;
};
template<>
struct base_pop_back<type_list<>> {
    using type = type_list<>;
};

template<typename... Lists>
struct base_concat;
template<>
struct base_concat<> {
    using type = type_list<>;
};
template<typename... Ts>
struct base_concat<type_list<Ts...>> {
    using type = type_list<Ts...>;
};
template<typename... Ts1, typename... Ts2, typename... Rest>
struct base_concat<type_list<Ts1...>, type_list<Ts2...>, Rest...> {
    using type = typename base_concat<type_list<Ts1..., Ts2...>, Rest...>::type;
};

template<typename>
struct base_size;
template<typename... Args>
struct base_size<type_list<Args...>> {
    static constexpr template_constants value = sizeof...(Args);
};
// Sum the predicate over the pack; unlike the old recursion, the caller no
// longer supplies a remaining-depth bound.
template<typename, template<typename> class>
struct base_count;
template<typename... Ts, template<typename> class F>
struct base_count<type_list<Ts...>, F> {
    static constexpr template_constants value =
        (static_cast<template_constants>(F<Ts>::value ? 1 : 0) + ... + template_constants{0});
};

template<typename, template<typename> class, typename>
struct base_map;
template<typename... Remains, template<typename> class F, typename T>
struct base_map<type_list<Remains...>, F, T> {
    using type = type_list<std::conditional_t<F<Remains>::value, T, Remains>...>;
};

template<typename, template<typename...> class, typename...>
struct base_filter;

// Keep matching elements as one-element type_lists and concatenate the result.
// Expanding over the pack handles the empty list and a predicate that rejects
// the first element without the old SFINAE-selected overload pair.
template<typename... Ts, template<typename...> class F>
struct base_filter<type_list<Ts...>, F> {
    using type = typename base_concat<std::conditional_t<F<Ts>::value, type_list<Ts>, type_list<>>...>::type;
};

template<typename... Ts, template<typename...> class F, typename AdditionalArg>
struct base_filter<type_list<Ts...>, F, AdditionalArg> {
    using type =
        typename base_concat<std::conditional_t<F<Ts, AdditionalArg>::value, type_list<Ts>, type_list<>>...>::type;
};

template<template<typename> class F, typename List>
struct base_transform;
template<template<typename> class F, typename... Ts>
struct base_transform<F, type_list<Ts...>> {
    using type = type_list<typename F<Ts>::type...>;
};

template<template<typename> class F, typename List>
struct base_flat_map;
template<template<typename> class F, typename... Ts>
struct base_flat_map<F, type_list<Ts...>> {
    using type = base_concat<typename F<Ts>::type...>;
};

template<typename List>
struct base_unique;
template<>
struct base_unique<type_list<>> {
    using type = type_list<>;
};
template<typename T, typename... Rest>
struct base_unique<type_list<T, Rest...>> {
private:
    using rest_unique = typename base_unique<type_list<Rest...>>::type;

public:
    // T is duplicated iff it appears in Rest; rest_unique only removes types,
    // so folding over Rest directly avoids a nested SFINAE helper.
    using type = std::conditional_t<(std::is_same_v<T, Rest> || ...), rest_unique,
        typename base_push_back<T, rest_unique>::type>;
};

// Scan the pack once instead of recursing through one type_list per element.
namespace detail {
template<typename Target, typename... Ts>
constexpr std::make_signed_t<template_constants> find_index(template_constants start) noexcept {
    constexpr std::array<bool, sizeof...(Ts)> matches{std::is_same_v<Ts, Target>...};
    for (template_constants i = 0; i < sizeof...(Ts); ++i) {
        if (matches[i]) return static_cast<std::make_signed_t<template_constants>>(start + i);
    }
    return static_cast<std::make_signed_t<template_constants>>(-1);
}
}   // namespace detail

template<typename List, typename Target, template_constants Index = 0>
struct base_find_index {
    static_assert(dependent_false<List>, "base_find_index<List, Target>: List must be a type_list");
};
template<typename... Ts, typename Target, template_constants Index>
struct base_find_index<type_list<Ts...>, Target, Index> {
    static constexpr std::make_signed_t<template_constants> value = detail::find_index<Target, Ts...>(Index);
    static_assert(value >= 0, "Error: Target type not found in type_list");
};

namespace detail {
template<typename Target>
struct remove_predicate {
    template<typename T>
    struct fn : std::bool_constant<!std::is_same_v<T, Target>> {};
};
}   // namespace detail

// Reuse the pack-expanding filter with a negated same-type predicate.
template<typename List, typename Target>
struct base_remove {
    using type = typename base_filter<List, detail::remove_predicate<Target>::template fn>::type;
};

template<typename List, typename Init, template<typename, typename> class Func>
struct base_fold {
    using type = Init;
};
template<typename Head, typename... Tail, typename Init, template<typename, typename> class Func>
struct base_fold<type_list<Head, Tail...>, Init, Func> {
    using current = typename Func<Init, Head>::type;
    using type = typename base_fold<type_list<Tail...>, current, Func>::type;
};
}   // namespace skl::mics::ct::fp
