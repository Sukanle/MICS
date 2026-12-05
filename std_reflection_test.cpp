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

STATIC_TYPE_TAG(StdAutoProbe, "StdAutoProbe");
STATIC_TYPE_TAG(StdAutoColor, "StdAutoColor");

SKL_RFD_AUTO(StdAutoProbe)
SKL_RFD_ENUM_AUTO(StdAutoColor)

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

#endif   // SKL_MICS_USE_STD_REFLECTION
