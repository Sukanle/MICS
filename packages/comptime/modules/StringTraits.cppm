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

export module skl.mics.comptime:traits.string;

import std.compat;

export namespace skl::mics::ct {

template<std::uint8_t N>
struct template_string {
    static_assert(N <= 32, "variable name exceeds 32 characters");

    consteval template_string(const char (&str)[N]) { std::copy(str, str + N, _data); }

    [[nodiscard]] consteval const char *data() const noexcept { return _data; }
    [[nodiscard]] consteval std::uint8_t size() const noexcept { return N - 1; }

    char _data[N];
};

template<template_string Name>
consteval const char *NameAccessor() {
    return Name.data();
}

}   // namespace skl::mics::ct
