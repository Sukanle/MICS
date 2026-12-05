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

#include "SKL/MICS/MICS.h"

#include <string_view>

#include <catch2/catch_test_macros.hpp>

struct TableProbe {
    int a = 1;
    double b = 2.0;

    int add(int x, int y) { return x + y; }
    int get() const noexcept { return a; }
    int over(int x) { return x + 1; }
    double over(double x) { return x + 0.5; }
};

// Fields of different types use separate homogeneous tables.
SKL_RFS_TABLE_BEGIN(table_probe_ints)
SKL_RFS_TABLE_FIELD(TableProbe, a)
SKL_RFS_TABLE_END()

SKL_RFS_TABLE_BEGIN(table_probe_doubles)
SKL_RFS_TABLE_FIELD(TableProbe, b)
SKL_RFS_TABLE_END()

// Methods of different signatures use separate homogeneous tables.
SKL_RFS_METHOD_TABLE_BEGIN(table_probe_add)
SKL_RFS_METHOD(TableProbe, add)
SKL_RFS_METHOD_TABLE_END()

SKL_RFS_METHOD_TABLE_BEGIN(table_probe_get)
SKL_RFS_METHOD(TableProbe, get)
SKL_RFS_METHOD_TABLE_END()

SKL_RFS_METHOD_TABLE_BEGIN(table_probe_over_int)
SKL_RFS_METHOD_OVR(TableProbe, over, int (TableProbe::*)(int))
SKL_RFS_METHOD_TABLE_END()

static_assert(table_probe_ints.size() == 1);
static_assert(table_probe_doubles.size() == 1);
static_assert(table_probe_add.size() == 1);
static_assert(table_probe_get.size() == 1);
static_assert(table_probe_over_int.size() == 1);

TEST_CASE("compact macro tables traverse fields and methods", "[static][table]") {
    TableProbe object;
    object.a = 7;
    object.b = 3.5;

    std::size_t int_fields = 0;
    SRefl::for_each_table_field(table_probe_ints, [&](const auto &field) {
        ++int_fields;
        REQUIRE(std::string_view(field.name) == "a");
        REQUIRE((object.*(field.ptr)) == 7);
    });
    REQUIRE(int_fields == 1);

    std::size_t double_fields = 0;
    SRefl::for_each_table_field(table_probe_doubles, [&](const auto &field) {
        ++double_fields;
        REQUIRE(std::string_view(field.name) == "b");
        REQUIRE((object.*(field.ptr)) == 3.5);
    });
    REQUIRE(double_fields == 1);

    std::size_t add_methods = 0;
    SRefl::for_each_table_method(table_probe_add, [&](const auto &method) {
        ++add_methods;
        REQUIRE(std::string_view(method.name) == "add");
        REQUIRE((object.*(method.ptr))(2, 3) == 5);
    });
    REQUIRE(add_methods == 1);

    std::size_t get_methods = 0;
    SRefl::for_each_table_method(table_probe_get, [&](const auto &method) {
        ++get_methods;
        REQUIRE(std::string_view(method.name) == "get");
        REQUIRE((object.*(method.ptr))() == 7);
    });
    REQUIRE(get_methods == 1);

    std::size_t int_overloads = 0;
    SRefl::for_each_table_method(table_probe_over_int, [&](const auto &method) {
        ++int_overloads;
        REQUIRE(std::string_view(method.name) == "over");
        REQUIRE((object.*(method.ptr))(41) == 42);
    });
    REQUIRE(int_overloads == 1);
}
