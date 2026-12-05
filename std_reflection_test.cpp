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

// C++26 std::meta backend tests.  This file is only added to MICSTest when
// MICS_STD_REFLECTION is enabled.

#include "SKL/MICS/MICS.h"

#if SKL_MICS_USE_STD_REFLECTION

#  include <cstddef>
#  include <cstdint>
#  include <string_view>

#  include <catch2/catch_test_macros.hpp>

struct StdReflectProbe {
    int x;
    double y;
};

enum class StdReflectColor : int {
    Red,
    Green = 5,
    Blue
};

STATIC_TYPE_TAG(StdReflectProbe, "StdReflectProbe");
STATIC_TYPE_TAG(StdReflectColor, "StdReflectColor");

// Macro backend, kept alongside the std::meta backend for comparison.
SKL_RFS_CLASS(StdReflectProbe)
SKL_RFS_PROPERTY(x)
SKL_RFS_PROPERTY(y)
SKL_RFS_CLASS();

SKL_RFS_ENUM_BEGIN(StdReflectColor)
SKL_RFS_ENUM_VALUE(StdReflectColor::Red, "Red")
SKL_RFS_ENUM_VALUE(StdReflectColor::Green, "Green")
SKL_RFS_ENUM_VALUE(StdReflectColor::Blue, "Blue")
SKL_RFS_ENUM_END();

// Phase 1: static field/enumerator tables.
static_assert(SRefl::field_count<StdReflectProbe>() == 2);
static_assert(SRefl::field_at<StdReflectProbe, 0>().name == "x");
static_assert(SRefl::field_at<StdReflectProbe, 1>().name == "y");
static_assert(SRefl::field_at<StdReflectProbe, 1>().offset == offsetof(StdReflectProbe, y));
static_assert(SRefl::find_field_index<StdReflectProbe>("y") == 1);
static_assert(SRefl::find_field_index<StdReflectProbe>("missing") == SRefl::reflection_npos);
static_assert(SRefl::find_field<StdReflectProbe>("x") != nullptr);
static_assert(SRefl::find_field<StdReflectProbe>("x")->offset == offsetof(StdReflectProbe, x));

static_assert(SRefl::enumerator_count<StdReflectColor>() == 3);
static_assert(SRefl::enumerator_at<StdReflectColor, 0>().name == "Red");
static_assert(SRefl::enumerator_at<StdReflectColor, 1>().value == 5);
static_assert(SRefl::find_enumerator_index<StdReflectColor>("Blue") == 2);
static_assert(SRefl::find_enumerator_index<StdReflectColor>("Nope") == SRefl::reflection_npos);

// Rich field metadata, including a bit-field entry in the descriptor table.
struct StdRichProbe {
    int a;
    unsigned bits : 3;
    double b;
};
STATIC_TYPE_TAG(StdRichProbe, "StdRichProbe");

static_assert(SRefl::field_count<StdRichProbe>() == 3);
static_assert(SRefl::field_at<StdRichProbe, 0>().size == sizeof(int));
static_assert(SRefl::field_at<StdRichProbe, 0>().alignment == alignof(int));
static_assert(SRefl::field_at<StdRichProbe, 0>().visibility == SRefl::field_access::public_);
static_assert(!SRefl::field_at<StdRichProbe, 0>().is_bit_field);
static_assert(SRefl::field_at<StdRichProbe, 1>().is_bit_field);
static_assert(SRefl::field_at<StdRichProbe, 1>().bit_width == 3);
static_assert(SRefl::field_at<StdRichProbe, 2>().size == sizeof(double));

// Phase 2: automatic dynamic registration.
struct StdAutoProbe {
    int a;
    double b;
};

enum class StdAutoColor {
    Red,
    Green = 5,
    Blue
};

struct StdAutoMethods {
    int value = 5;

    int add(int a, int b) { return a + b; }
    int get() const { return value; }
    void set(int v) { value = v; }
    static int twice(int x) { return x * 2; }
    int overloaded(int x) { return x + 1; }
    double overloaded(double x) { return x + 0.5; }
    int rvalue_only() && { return value; }
    virtual int virtue() const noexcept { return value; }
};

struct StdBaseA {
    int a;
};
struct StdBaseB {
    double b;
};
struct StdDerived : StdBaseA, StdBaseB {
    int c;
};

STATIC_TYPE_TAG(StdAutoProbe, "StdAutoProbe");
STATIC_TYPE_TAG(StdAutoColor, "StdAutoColor");
STATIC_TYPE_TAG(StdAutoMethods, "StdAutoMethods");
STATIC_TYPE_TAG(StdBaseA, "StdBaseA");
STATIC_TYPE_TAG(StdBaseB, "StdBaseB");
STATIC_TYPE_TAG(StdDerived, "StdDerived");

SKL_RFD_AUTO(StdAutoProbe)
SKL_RFD_ENUM_AUTO(StdAutoColor)
SKL_RFD_AUTO(StdAutoMethods)
SKL_RFD_AUTO(StdDerived)

// Phase 3: direct base tables.
static_assert(SRefl::base_count<StdDerived>() == 2);
static_assert(SRefl::base_at<StdDerived, 0>().name == "StdBaseA");
static_assert(SRefl::base_at<StdDerived, 1>().name == "StdBaseB");
static_assert(SRefl::base_at<StdDerived, 0>().offset == 0);
static_assert(SRefl::find_base_index<StdDerived>("StdBaseB") == 1);
static_assert(SRefl::find_base_index<StdDerived>("missing") == SRefl::reflection_npos);

TEST_CASE("std::meta static tables match the macro backend", "[static][std-reflection]") {
    using Macro = SRefl::TypeInfo<StdReflectProbe>;
    REQUIRE(Macro::Registry::_x.getName() == "x");
    REQUIRE(Macro::Registry::_y.getName() == "y");

    REQUIRE(SRefl::field_count<StdReflectProbe>() == 2);
    REQUIRE(SRefl::find_field<StdReflectProbe>("x") != nullptr);
    REQUIRE(SRefl::find_field<StdReflectProbe>("x")->offset == offsetof(StdReflectProbe, x));
    REQUIRE(SRefl::find_field<StdReflectProbe>("missing") == nullptr);

    bool saw_x = false;
    bool saw_y = false;
    SRefl::for_each_field<StdReflectProbe>([&](auto member_ptr, std::string_view name) {
        StdReflectProbe probe{};
        if (name == "x") {
            probe.*member_ptr = 42;
            saw_x = probe.x == 42;
        } else if (name == "y") {
            probe.*member_ptr = 3.5;
            saw_y = probe.y == 3.5;
        }
    });
    REQUIRE(saw_x);
    REQUIRE(saw_y);

    REQUIRE(SRefl::enumerator_count<StdReflectColor>() == 3);
    std::int64_t green = 0;
    bool saw_green = false;
    SRefl::for_each_enumerator<StdReflectColor>([&](StdReflectColor value, std::string_view name) {
        if (name == "Green") {
            green = static_cast<std::int64_t>(value);
            saw_green = true;
        }
    });
    REQUIRE(saw_green);
    REQUIRE(green == 5);
}

TEST_CASE("std::meta auto-registers dynamic fields and enums", "[dynamic][std-reflection]") {
    auto &registry = DRefl::Registry::instance();

    auto *type = registry.find_by_name("StdAutoProbe");
    REQUIRE(type != nullptr);
    REQUIRE(type->fields.size() == 2);

    auto *field_a = type->find_field("a");
    auto *field_b = type->find_field("b");
    REQUIRE(field_a != nullptr);
    REQUIRE(field_b != nullptr);
    REQUIRE(field_a->getter != nullptr);
    REQUIRE(field_a->setter != nullptr);
    REQUIRE(field_b->getter != nullptr);
    REQUIRE(field_b->setter != nullptr);
    REQUIRE(field_a->info.size == sizeof(int));
    REQUIRE(field_a->info.alignment == alignof(int));
    REQUIRE(field_a->info.bit_width == sizeof(int) * 8U);
    REQUIRE(!field_a->info.is_bit_field);

    StdAutoProbe probe{};
    *static_cast<int *>(field_a->getter(&probe)) = 7;
    REQUIRE(probe.a == 7);

    int value = 9;
    field_a->setter(&probe, &value);
    REQUIRE(probe.a == 9);

    double double_value = 2.5;
    field_b->setter(&probe, &double_value);
    REQUIRE(probe.b == 2.5);

    auto *enum_type = registry.find_by_name("StdAutoColor");
    REQUIRE(enum_type != nullptr);
    REQUIRE(enum_type->enum_info != nullptr);
    REQUIRE(enum_type->enum_info->entries.size() == 3);

    std::int64_t green = 0;
    REQUIRE(enum_type->enum_info->find_value("Green", green));
    REQUIRE(green == 5);

    const char *green_name = enum_type->enum_info->find_name(5);
    REQUIRE(green_name != nullptr);
    REQUIRE(std::string_view(green_name) == "Green");
}

TEST_CASE("std::meta auto-registers methods", "[dynamic][std-reflection]") {
    auto &registry = DRefl::Registry::instance();
    auto *type = registry.find_by_name("StdAutoMethods");
    REQUIRE(type != nullptr);
    REQUIRE(type->fields.size() == 1);
    REQUIRE(type->methods.size() == 8);

    auto *add = type->find_method("add");
    REQUIRE(add != nullptr);
    REQUIRE(add->invoker != nullptr);
    REQUIRE(!add->is_static);
    REQUIRE(!add->is_const);
    REQUIRE(add->params.size() == 2);
    REQUIRE(add->params[0].name != nullptr);
    REQUIRE(std::string_view(add->params[0].name) == "a");
    REQUIRE(add->params[1].name != nullptr);
    REQUIRE(std::string_view(add->params[1].name) == "b");
    REQUIRE(add->return_type_id == DRefl::type_id_of<int>());
    REQUIRE(add->params[0].type_id == DRefl::type_id_of<int>());

    StdAutoMethods object{};
    int a = 3;
    int b = 4;
    void *add_args[] = {&a, &b};
    int add_result = 0;
    add->invoker(&object, add_args, &add_result);
    REQUIRE(add_result == 7);

    auto *get = type->find_method("get");
    REQUIRE(get != nullptr);
    REQUIRE(get->is_const);
    REQUIRE(!get->is_static);
    int get_result = 0;
    get->invoker(&object, nullptr, &get_result);
    REQUIRE(get_result == 5);

    auto *set = type->find_method("set");
    REQUIRE(set != nullptr);
    int new_value = 11;
    void *set_args[] = {&new_value};
    set->invoker(&object, set_args, nullptr);
    REQUIRE(object.value == 11);

    auto *twice = type->find_method("twice");
    REQUIRE(twice != nullptr);
    REQUIRE(twice->is_static);
    int x = 6;
    void *twice_args[] = {&x};
    int twice_result = 0;
    twice->invoker(nullptr, twice_args, &twice_result);
    REQUIRE(twice_result == 12);

    auto *rvalue_only = type->find_method("rvalue_only");
    REQUIRE(rvalue_only != nullptr);
    int rvalue_result = 0;
    rvalue_only->invoker(&object, nullptr, &rvalue_result);
    REQUIRE(rvalue_result == 11);

    auto *virtue = type->find_method("virtue");
    REQUIRE(virtue != nullptr);
    REQUIRE(virtue->is_virtual);
    REQUIRE(virtue->is_noexcept);
    REQUIRE(virtue->is_const);
    REQUIRE((virtue->qualifiers & SRefl::fn_qualify::SREFL_CONST) != 0);
    REQUIRE((virtue->qualifiers & SRefl::fn_qualify::SREFL_NOEXCEPT) != 0);
    REQUIRE(virtue->qualified_hash != 0);
    int virtue_result = 0;
    virtue->invoker(&object, nullptr, &virtue_result);
    REQUIRE(virtue_result == object.value);
    REQUIRE(!add->is_virtual);
    REQUIRE(!add->is_noexcept);
    REQUIRE(add->qualified_hash != 0);
    REQUIRE(add->qualifiers == 0);

    std::size_t overload_count = 0;
    bool saw_int_overload = false;
    bool saw_double_overload = false;
    for (const auto &method : type->methods) {
        if (!method.name || std::string_view(method.name) != "overloaded") continue;
        ++overload_count;
        if (method.return_type_id == DRefl::type_id_of<int>()) {
            saw_int_overload = true;
            int arg = 5;
            void *overload_args[] = {&arg};
            int overload_result = 0;
            method.invoker(&object, overload_args, &overload_result);
            REQUIRE(overload_result == 6);
        } else if (method.return_type_id == DRefl::type_id_of<double>()) {
            saw_double_overload = true;
            double arg = 1.0;
            void *overload_args[] = {&arg};
            double overload_result = 0.0;
            method.invoker(&object, overload_args, &overload_result);
            REQUIRE(overload_result == 1.5);
        }
    }
    REQUIRE(overload_count == 2);
    REQUIRE(saw_int_overload);
    REQUIRE(saw_double_overload);

    auto *int_overload = SRefl::find_method_by_return_type(*type, "overloaded", DRefl::type_id_of<int>());
    auto *double_overload = SRefl::find_method_by_return_type(*type, "overloaded", DRefl::type_id_of<double>());
    REQUIRE(int_overload != nullptr);
    REQUIRE(double_overload != nullptr);
    REQUIRE(int_overload->params.size() == 1);
    REQUIRE(double_overload->params.size() == 1);
    REQUIRE(SRefl::find_method_by_arity(*type, "add", 2) != nullptr);
    REQUIRE(SRefl::find_method_by_arity(*type, "add", 1) == nullptr);

    std::size_t method_count = 0;
    bool saw_add = false;
    bool saw_twice = false;
    SRefl::for_each_method<StdAutoMethods>([&](auto, std::string_view name) {
        ++method_count;
        if (name == "add") saw_add = true;
        if (name == "twice") saw_twice = true;
    });
    REQUIRE(method_count == 8);
    REQUIRE(saw_add);
    REQUIRE(saw_twice);
}

TEST_CASE("std::meta rich field descriptors include bit-fields", "[static][std-reflection]") {
    REQUIRE(SRefl::field_count<StdRichProbe>() == 3);
    REQUIRE(SRefl::field_at<StdRichProbe, 1>().is_bit_field);
    REQUIRE(SRefl::field_at<StdRichProbe, 1>().bit_width == 3);

    std::size_t visited = 0;
    SRefl::for_each_field<StdRichProbe>([&](auto, std::string_view) { ++visited; });
    REQUIRE(visited == 2);   // bit-field is in the table but is not addressable
}

TEST_CASE("std::meta enumerates bases and auto-registers them", "[dynamic][std-reflection]") {
    REQUIRE(SRefl::base_count<StdDerived>() == 2);

    std::size_t visited = 0;
    bool saw_a = false;
    bool saw_b = false;
    SRefl::for_each_base<StdDerived>([&](SRefl::base_descriptor base) {
        ++visited;
        if (base.name == "StdBaseA") saw_a = true;
        if (base.name == "StdBaseB") saw_b = true;
    });
    REQUIRE(visited == 2);
    REQUIRE(saw_a);
    REQUIRE(saw_b);

    auto &registry = DRefl::Registry::instance();
    auto *type = registry.find_by_name("StdDerived");
    REQUIRE(type != nullptr);
    REQUIRE(type->bases.size() == 2);
    REQUIRE(type->bases[0].type_id == DRefl::type_id_of<StdBaseA>());
    REQUIRE(type->bases[0].name != nullptr);
    REQUIRE(std::string_view(type->bases[0].name) == "StdBaseA");
    REQUIRE(type->bases[0].offset == 0);
    REQUIRE(type->bases[0].size == sizeof(StdBaseA));
    REQUIRE(type->bases[0].alignment == alignof(StdBaseA));
    REQUIRE(type->bases[1].type_id == DRefl::type_id_of<StdBaseB>());
    REQUIRE(type->bases[1].name != nullptr);
    REQUIRE(std::string_view(type->bases[1].name) == "StdBaseB");
    REQUIRE(type->fields.size() == 1);
}

#endif   // SKL_MICS_USE_STD_REFLECTION
