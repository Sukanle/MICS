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
#ifndef SKL_MICS_CT_STD_REFLECT_H_
#define SKL_MICS_CT_STD_REFLECT_H_

#if !defined(SKL_MICS_USE_STD_REFLECTION)
#  define SKL_MICS_USE_STD_REFLECTION 0
#endif

#if SKL_MICS_USE_STD_REFLECTION

#  if !defined(__cpp_impl_reflection) || __cpp_impl_reflection < 202603L
#    error "SKL_MICS_USE_STD_REFLECTION requires C++26 reflection (GCC: -std=c++26 -freflection)"
#  endif
#  if !defined(__has_include) || !__has_include(<meta>)
#    error "SKL_MICS_USE_STD_REFLECTION requires <meta>"
#  endif

#  include <meta>

#  include <array>
#  include <cstddef>
#  include <cstdint>
#  include <string_view>

namespace skl::mics::ct {

enum class field_access : uint8_t { public_, protected_, private_ };

consteval field_access access_of(std::meta::info member) {
    if (std::meta::is_public(member)) return field_access::public_;
    if (std::meta::is_protected(member)) return field_access::protected_;
    return field_access::private_;
}

// A stable, runtime-readable description of a reflected field.  std::meta::info
// never escapes this header: it is only used during consteval table generation.
struct field_descriptor {
    std::string_view name;
    std::size_t offset = 0;
    std::size_t size = 0;
    std::size_t alignment = 0;
    field_access visibility = field_access::public_;
    bool is_bit_field = false;
    std::size_t bit_offset = 0;
    std::size_t bit_width = 0;
};

struct enumerator_descriptor {
    std::string_view name;
    std::int64_t value;
};

struct base_descriptor {
    std::string_view name;
    std::size_t offset = 0;
    std::size_t size = 0;
    std::size_t alignment = 0;
};

inline constexpr std::size_t reflection_npos = static_cast<std::size_t>(-1);

template<std::size_t N>
struct field_table_t {
    std::array<field_descriptor, N> entries{};
    std::size_t count = 0;
};

template<typename T>
consteval auto make_field_table() {
    static constexpr auto ctx = std::meta::access_context::current();
    static constexpr auto members =
        std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx));

    field_table_t<members.size()> table{};
    template for (constexpr auto m : members) {
        if constexpr (std::meta::has_identifier(m) && std::meta::is_public(m)) {
            const char* name = std::define_static_string(std::meta::identifier_of(m));
            table.entries[table.count++] = field_descriptor{
                std::string_view(name),
                static_cast<std::size_t>(std::meta::offset_of(m).bytes),
                std::meta::size_of(std::meta::type_of(m)),
                std::meta::alignment_of(std::meta::type_of(m)),
                access_of(m),
                std::meta::is_bit_field(m),
                static_cast<std::size_t>(std::meta::offset_of(m).bits),
                std::meta::bit_size_of(m)};
        }
    }
    return table;
}

template<typename T>
inline constexpr auto field_table = make_field_table<T>();

template<typename T>
constexpr std::size_t field_count() noexcept {
    return field_table<T>.count;
}

template<typename T, std::size_t I>
constexpr field_descriptor field_at() noexcept {
    static_assert(I < field_count<T>(), "reflected field index out of range");
    return field_table<T>.entries[I];
}

template<typename T>
constexpr std::size_t find_field_index(std::string_view name) noexcept {
    for (std::size_t i = 0; i != field_count<T>(); ++i) {
        if (field_table<T>.entries[i].name == name) return i;
    }
    return reflection_npos;
}

template<typename T>
constexpr const field_descriptor *find_field(std::string_view name) noexcept {
    const auto index = find_field_index<T>(name);
    return index == reflection_npos ? nullptr : &field_table<T>.entries[index];
}

// Visits addressable, named non-static data members in declaration order.
// Bit-fields and unnamed members are skipped by both field_table and
// for_each_field because `&[:member:]` is not available for them.
template<typename T, typename F>
constexpr void for_each_field(F &&f) {
    static constexpr auto ctx = std::meta::access_context::current();
    static constexpr auto members =
        std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx));

    template for (constexpr auto m : members) {
        if constexpr (std::meta::has_identifier(m) && std::meta::is_public(m) && !std::meta::is_bit_field(m)) {
            constexpr auto member_ptr = &[:m:];
            f(member_ptr, std::meta::identifier_of(m));
        }
    }
}

// Visits public, named, non-template, non-special methods in declaration order.
// The callback receives the member/function pointer and the method name.
template<typename T, typename F>
constexpr void for_each_method(F &&f) {
    static constexpr auto ctx = std::meta::access_context::current();
    static constexpr auto members = std::define_static_array(std::meta::members_of(^^T, ctx));
    template for (constexpr auto m : members) {
        if constexpr (std::meta::is_function(m) && !std::meta::is_special_member_function(m)
                      && !std::meta::is_function_template(m) && !std::meta::is_deleted(m)
                      && !std::meta::is_pure_virtual(m) && std::meta::has_identifier(m)
                      && std::meta::is_public(m)) {
            constexpr auto member_ptr = &[:m:];
            f(member_ptr, std::meta::identifier_of(m));
        }
    }
}

template<typename T>
consteval auto make_base_table() {
    static constexpr auto ctx = std::meta::access_context::current();
    static constexpr auto bases = std::define_static_array(std::meta::bases_of(^^T, ctx));

    std::array<base_descriptor, bases.size()> table{};
    std::size_t i = 0;
    template for (constexpr auto b : bases) {
        if constexpr (std::meta::has_identifier(b)) {
            using base_type = typename[: std::meta::type_of(b) :];
            const char* name = std::define_static_string(std::meta::identifier_of(b));
            table[i++] = base_descriptor{
                std::string_view(name),
                static_cast<std::size_t>(std::meta::offset_of(b).bytes),
                sizeof(base_type),
                alignof(base_type)};
        }
    }
    return table;
}

template<typename T>
inline constexpr auto base_table = make_base_table<T>();

template<typename T>
constexpr std::size_t base_count() noexcept {
    return base_table<T>.size();
}

template<typename T, std::size_t I>
constexpr base_descriptor base_at() noexcept {
    static_assert(I < base_count<T>(), "reflected base index out of range");
    return base_table<T>[I];
}

template<typename T>
constexpr std::size_t find_base_index(std::string_view name) noexcept {
    for (std::size_t i = 0; i != base_count<T>(); ++i) {
        if (base_table<T>[i].name == name) return i;
    }
    return reflection_npos;
}

template<typename T>
constexpr const base_descriptor *find_base(std::string_view name) noexcept {
    const auto index = find_base_index<T>(name);
    return index == reflection_npos ? nullptr : &base_table<T>[index];
}

template<typename T, typename F>
constexpr void for_each_base(F &&f) {
    static constexpr auto ctx = std::meta::access_context::current();
    static constexpr auto bases = std::define_static_array(std::meta::bases_of(^^T, ctx));
    template for (constexpr auto b : bases) {
        if constexpr (std::meta::has_identifier(b)) {
            using base_type = typename[: std::meta::type_of(b) :];
            const char* name = std::define_static_string(std::meta::identifier_of(b));
            f(base_descriptor{std::string_view(name),
                static_cast<std::size_t>(std::meta::offset_of(b).bytes),
                sizeof(base_type),
                alignof(base_type)});
        }
    }
}

template<typename E>
consteval auto make_enumerator_table() {
    static constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^E));

    std::array<enumerator_descriptor, enumerators.size()> table{};
    std::size_t i = 0;
    template for (constexpr auto e : enumerators) {
        const char* name = std::define_static_string(std::meta::identifier_of(e));
        table[i++] = enumerator_descriptor{
            std::string_view(name), static_cast<std::int64_t>(std::meta::extract<E>(e))};
    }
    return table;
}

template<typename E>
inline constexpr auto enumerator_table = make_enumerator_table<E>();

template<typename E>
constexpr std::size_t enumerator_count() noexcept {
    return enumerator_table<E>.size();
}

template<typename E, std::size_t I>
constexpr enumerator_descriptor enumerator_at() noexcept {
    static_assert(I < enumerator_count<E>(), "reflected enumerator index out of range");
    return enumerator_table<E>[I];
}

template<typename E>
constexpr std::size_t find_enumerator_index(std::string_view name) noexcept {
    for (std::size_t i = 0; i != enumerator_count<E>(); ++i) {
        if (enumerator_table<E>[i].name == name) return i;
    }
    return reflection_npos;
}

template<typename E>
constexpr const enumerator_descriptor *find_enumerator(std::string_view name) noexcept {
    const auto index = find_enumerator_index<E>(name);
    return index == reflection_npos ? nullptr : &enumerator_table<E>[index];
}

template<typename E, typename F>
constexpr void for_each_enumerator(F &&f) {
    static constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^E));
    template for (constexpr auto e : enumerators) {
        f(std::meta::extract<E>(e), std::meta::identifier_of(e));
    }
}

}   // namespace skl::mics::ct

#endif   // SKL_MICS_USE_STD_REFLECTION
#endif
