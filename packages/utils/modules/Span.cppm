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

export module skl.mics.utils:span;

import std.compat;

export namespace skl::mics::utils {

// A deliberately C-ABI-shaped borrowed view: two words, no ownership and no
// mutation. The layout is what maps to an `abix_span`-style descriptor; methods
// only make it usable in range-for and existing MICS call sites.
template<class T>
struct span {
    constexpr span() noexcept
        : _data(nullptr)
        , _size(0) {}

    constexpr span(T *ptr, size_t count) noexcept
        : _data(ptr)
        , _size(count) {}

    template<size_t N>
    constexpr span(T (&array)[N]) noexcept
        : _data(array)
        , _size(N) {}

    constexpr T *data() const noexcept { return _data; }
    constexpr size_t size() const noexcept { return _size; }
    constexpr bool empty() const noexcept { return _size == 0; }
    constexpr T *begin() const noexcept { return _data; }
    constexpr T *end() const noexcept { return _data + _size; }
    constexpr T &operator[](size_t index) const noexcept { return _data[index]; }

    constexpr span first(size_t count) const noexcept { return span(_data, count < _size ? count : _size); }

private:
    T *_data;
    size_t _size;
};

// Adapt any contiguous range that exposes data()/size() at the call site.
// MICS never names or includes a container type here: std::vector, ETL, EASTL,
// a C array and mics::utils::vector all work through structure, not identity.
template<class R>
concept span_source = requires(R &range) {
    { *range.data() };
    { range.size() } -> std::convertible_to<size_t>;
};

template<span_source R>
constexpr auto as_span(R &range) noexcept
    -> span<const std::remove_const_t<std::remove_reference_t<decltype(*range.data())>>> {
    return {range.data(), static_cast<size_t>(range.size())};
}

template<span_source R>
constexpr auto as_span(const R &range) noexcept
    -> span<const std::remove_const_t<std::remove_reference_t<decltype(*range.data())>>> {
    return {range.data(), static_cast<size_t>(range.size())};
}

template<class T, size_t N>
constexpr span<const T> as_span(const T (&array)[N]) noexcept {
    return {array, N};
}

template<class T>
constexpr span<const T> as_span(const T *data, size_t count) noexcept {
    return {data, count};
}

template<class T>
constexpr span<const T> as_span(span<const T> view) noexcept {
    return view;
}

// A temporary range would make the returned span dangle before the caller can
// use it. This is a deliberate compile-time error, not a runtime convention.
template<class R>
    requires(!std::is_lvalue_reference_v<R>)
void as_span(R &&) = delete;

}   // namespace skl::mics::utils
