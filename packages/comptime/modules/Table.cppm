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

export module skl.mics.comptime:table;

import std.compat;
import skl.mics.utils;

export namespace skl::mics::ct {

// Compact, typed tables.  A table is a homogeneous array of
// {name, member pointer} or {name, function pointer} entries.  It does not
// materialize a distinct field_traits type or a named registry object per
// member, which makes bulk traversal much cheaper to compile than the named
// static-reflection API.
template<typename T, typename M>
struct table_field {
    const char *name;
    M T::*ptr;
};

template<typename T, typename Ptr>
struct table_method {
    const char *name;
    Ptr ptr;
};

template<typename T, typename M, std::size_t N, typename F>
constexpr void for_each_table_field(const skl::mics::utils::array<table_field<T, M>, N> &fields, F &&f) {
    for (const auto &field : fields)
        f(field);
}

template<typename T, typename Ptr, std::size_t N, typename F>
constexpr void for_each_table_method(const skl::mics::utils::array<table_method<T, Ptr>, N> &methods, F &&f) {
    for (const auto &method : methods)
        f(method);
}

}   // namespace skl::mics::ct
