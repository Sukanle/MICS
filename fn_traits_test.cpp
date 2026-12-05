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

// Regression tests for the fn_traits / field_traits fixes:
//   - non-member noexcept function pointers retain noexcept
//   - C-style variadic free/member functions are supported
//   - free/static variable and function registration macros compile
//   - is_static/is_const/is_volatile/is_lvalue/is_rvalue/is_noexcept/is_variadic
//     are available on every field_traits branch
//   - hash (signature) and qualified_hash (function type identity) differ

#include "SKL/MICS/MICS.h"

#include <type_traits>

#include <catch2/catch_test_macros.hpp>

// Works in C++17 (no NTTP string) and C++20 (NTTP template_string).
#define FT(T, C, Name) SRefl::fn_traits<T, C SKL_MAKE_TEMPLATE_STRING(Name)>
#define FTF(T, C, Name) SRefl::field_traits<T, C SKL_MAKE_TEMPLATE_STRING(Name)>

void fn_traits_free_fn(int) noexcept {}
constexpr int fn_traits_free_var = 7;
void fn_traits_variadic_fn(int, ...) {}
void fn_traits_variadic_fn0(...) {}

struct FnTraitsProbe {
    int x = 1;
    static constexpr int sv = 3;

    int f0(int) { return 0; }
    int f1(int) noexcept { return 0; }
    int f2(int) & { return 0; }
    int f3(int) & noexcept { return 0; }
    int f4(int) && { return 0; }
    int f5(int) && noexcept { return 0; }
    int f6(int) const { return 0; }
    int f7(int) const noexcept { return 0; }
    int f8(int) const & { return 0; }
    int f9(int) const & noexcept { return 0; }
    int f10(int) const && { return 0; }
    int f11(int) const && noexcept { return 0; }
    int f12(int) volatile { return 0; }
    int f13(int) volatile noexcept { return 0; }
    int f14(int) volatile & { return 0; }
    int f15(int) volatile & noexcept { return 0; }
    int f16(int) volatile && { return 0; }
    int f17(int) volatile && noexcept { return 0; }
    int f18(int) const volatile { return 0; }
    int f19(int) const volatile noexcept { return 0; }
    int f20(int) const volatile & { return 0; }
    int f21(int) const volatile & noexcept { return 0; }
    int f22(int) const volatile && { return 0; }
    int f23(int) const volatile && noexcept { return 0; }

    int v0(int, ...) { return 0; }
    int v1(int, ...) noexcept { return 0; }
    int v2(int, ...) & { return 0; }
    int v3(int, ...) & noexcept { return 0; }
    int v4(int, ...) && { return 0; }
    int v5(int, ...) && noexcept { return 0; }
    int v6(int, ...) const { return 0; }
    int v7(int, ...) const noexcept { return 0; }
    int v8(int, ...) const & { return 0; }
    int v9(int, ...) const & noexcept { return 0; }
    int v10(int, ...) const && { return 0; }
    int v11(int, ...) const && noexcept { return 0; }
    int v12(int, ...) volatile { return 0; }
    int v13(int, ...) volatile noexcept { return 0; }
    int v14(int, ...) volatile & { return 0; }
    int v15(int, ...) volatile & noexcept { return 0; }
    int v16(int, ...) volatile && { return 0; }
    int v17(int, ...) volatile && noexcept { return 0; }
    int v18(int, ...) const volatile { return 0; }
    int v19(int, ...) const volatile noexcept { return 0; }
    int v20(int, ...) const volatile & { return 0; }
    int v21(int, ...) const volatile & noexcept { return 0; }
    int v22(int, ...) const volatile && { return 0; }
    int v23(int, ...) const volatile && noexcept { return 0; }

    static void sm(int) noexcept {}
};

// 24 member-function cv/ref/noexcept combinations.
static_assert(FT(decltype(&FnTraitsProbe::f0), FnTraitsProbe, "f0")::modifie == 0x00, "");
static_assert(FT(decltype(&FnTraitsProbe::f1), FnTraitsProbe, "f1")::modifie == 0x01, "noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f2), FnTraitsProbe, "f2")::modifie == 0x08, "&");
static_assert(FT(decltype(&FnTraitsProbe::f3), FnTraitsProbe, "f3")::modifie == 0x09, "& noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f4), FnTraitsProbe, "f4")::modifie == 0x10, "&&");
static_assert(FT(decltype(&FnTraitsProbe::f5), FnTraitsProbe, "f5")::modifie == 0x11, "&& noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f6), FnTraitsProbe, "f6")::modifie == 0x02, "const");
static_assert(FT(decltype(&FnTraitsProbe::f7), FnTraitsProbe, "f7")::modifie == 0x03, "const noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f8), FnTraitsProbe, "f8")::modifie == 0x0A, "const &");
static_assert(FT(decltype(&FnTraitsProbe::f9), FnTraitsProbe, "f9")::modifie == 0x0B, "const & noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f10), FnTraitsProbe, "f10")::modifie == 0x12, "const &&");
static_assert(FT(decltype(&FnTraitsProbe::f11), FnTraitsProbe, "f11")::modifie == 0x13, "const && noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f12), FnTraitsProbe, "f12")::modifie == 0x04, "volatile");
static_assert(FT(decltype(&FnTraitsProbe::f13), FnTraitsProbe, "f13")::modifie == 0x05, "volatile noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f14), FnTraitsProbe, "f14")::modifie == 0x0C, "volatile &");
static_assert(FT(decltype(&FnTraitsProbe::f15), FnTraitsProbe, "f15")::modifie == 0x0D, "volatile & noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f16), FnTraitsProbe, "f16")::modifie == 0x14, "volatile &&");
static_assert(FT(decltype(&FnTraitsProbe::f17), FnTraitsProbe, "f17")::modifie == 0x15, "volatile && noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f18), FnTraitsProbe, "f18")::modifie == 0x06, "const volatile");
static_assert(FT(decltype(&FnTraitsProbe::f19), FnTraitsProbe, "f19")::modifie == 0x07, "const volatile noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f20), FnTraitsProbe, "f20")::modifie == 0x0E, "const volatile &");
static_assert(FT(decltype(&FnTraitsProbe::f21), FnTraitsProbe, "f21")::modifie == 0x0F, "const volatile & noexcept");
static_assert(FT(decltype(&FnTraitsProbe::f22), FnTraitsProbe, "f22")::modifie == 0x16, "const volatile &&");
static_assert(FT(decltype(&FnTraitsProbe::f23), FnTraitsProbe, "f23")::modifie == 0x17, "const volatile && noexcept");

// The same 24 combinations for C-style variadic member functions.
static_assert(FT(decltype(&FnTraitsProbe::v0), FnTraitsProbe, "v0")::modifie == 0x20, " [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v1), FnTraitsProbe, "v1")::modifie == 0x21, "noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v2), FnTraitsProbe, "v2")::modifie == 0x28, "& [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v3), FnTraitsProbe, "v3")::modifie == 0x29, "& noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v4), FnTraitsProbe, "v4")::modifie == 0x30, "&& [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v5), FnTraitsProbe, "v5")::modifie == 0x31, "&& noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v6), FnTraitsProbe, "v6")::modifie == 0x22, "const [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v7), FnTraitsProbe, "v7")::modifie == 0x23, "const noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v8), FnTraitsProbe, "v8")::modifie == 0x2A, "const & [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v9), FnTraitsProbe, "v9")::modifie == 0x2B, "const & noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v10), FnTraitsProbe, "v10")::modifie == 0x32, "const && [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v11), FnTraitsProbe, "v11")::modifie == 0x33, "const && noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v12), FnTraitsProbe, "v12")::modifie == 0x24, "volatile [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v13), FnTraitsProbe, "v13")::modifie == 0x25, "volatile noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v14), FnTraitsProbe, "v14")::modifie == 0x2C, "volatile & [variadic]");
static_assert(
    FT(decltype(&FnTraitsProbe::v15), FnTraitsProbe, "v15")::modifie == 0x2D, "volatile & noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v16), FnTraitsProbe, "v16")::modifie == 0x34, "volatile && [variadic]");
static_assert(
    FT(decltype(&FnTraitsProbe::v17), FnTraitsProbe, "v17")::modifie == 0x35, "volatile && noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v18), FnTraitsProbe, "v18")::modifie == 0x26, "const volatile [variadic]");
static_assert(
    FT(decltype(&FnTraitsProbe::v19), FnTraitsProbe, "v19")::modifie == 0x27, "const volatile noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v20), FnTraitsProbe, "v20")::modifie == 0x2E, "const volatile & [variadic]");
static_assert(
    FT(decltype(&FnTraitsProbe::v21), FnTraitsProbe, "v21")::modifie == 0x2F, "const volatile & noexcept [variadic]");
static_assert(FT(decltype(&FnTraitsProbe::v22), FnTraitsProbe, "v22")::modifie == 0x36, "const volatile && [variadic]");
static_assert(
    FT(decltype(&FnTraitsProbe::v23), FnTraitsProbe, "v23")::modifie == 0x37, "const volatile && noexcept [variadic]");

// Non-member noexcept function pointer must not lose noexcept.
using FnTraitsProbeFnPtr = void (*)(int) noexcept;
using FnTraitsProbeFnPtrTraits = FT(FnTraitsProbeFnPtr, void, "fn_ptr");
static_assert(FnTraitsProbeFnPtrTraits::modifie == SRefl::fn_qualify::SREFL_NOEXCEPT);
static_assert(std::is_same_v<FnTraitsProbeFnPtrTraits::fn_ptr, void (*)(int) noexcept>);

// Free function type keeps noexcept and is classified as a free/static entity.
using FnTraitsFreeTraits = FT(decltype(fn_traits_free_fn), void, "free_fn");
static_assert(FnTraitsFreeTraits::modifie == SRefl::fn_qualify::SREFL_NOEXCEPT);
static_assert(FnTraitsFreeTraits::is_static);
static_assert(!FnTraitsFreeTraits::is_variadic);
static_assert(FnTraitsFreeTraits::hash == FnTraitsFreeTraits::signature_hash);

// Variadic free functions.
using FnTraitsVariadicTraits = FT(decltype(fn_traits_variadic_fn), void, "variadic");
static_assert(FnTraitsVariadicTraits::is_variadic);
static_assert(FnTraitsVariadicTraits::params_count == 1);
static_assert((FnTraitsVariadicTraits::modifie & SRefl::fn_qualify::SREFL_VARIADIC) != 0);
static_assert(FnTraitsVariadicTraits::hash != FT(void(int), void, "fixed")::hash);

using FnTraitsVariadic0Traits = FT(decltype(fn_traits_variadic_fn0), void, "variadic0");
static_assert(FnTraitsVariadic0Traits::is_variadic);
static_assert(FnTraitsVariadic0Traits::params_count == 0);

// Variadic function pointer keeps both noexcept and the variadic bit.
using FnTraitsVariadicPtr = void (*)(int, ...) noexcept;
using FnTraitsVariadicPtrTraits = FT(FnTraitsVariadicPtr, void, "variadic_ptr");
static_assert(FnTraitsVariadicPtrTraits::is_variadic);
static_assert(
    FnTraitsVariadicPtrTraits::modifie == (SRefl::fn_qualify::SREFL_NOEXCEPT | SRefl::fn_qualify::SREFL_VARIADIC));

// Variadic member function with cv/noexcept.
using FnTraitsVariadicMemberTraits = FT(decltype(&FnTraitsProbe::v7), FnTraitsProbe, "v7");
static_assert(FnTraitsVariadicMemberTraits::is_variadic);
static_assert(FnTraitsVariadicMemberTraits::is_member);
static_assert(!FnTraitsVariadicMemberTraits::is_static);
static_assert((FnTraitsVariadicMemberTraits::modifie & SRefl::fn_qualify::SREFL_CONST) != 0);
static_assert((FnTraitsVariadicMemberTraits::modifie & SRefl::fn_qualify::SREFL_NOEXCEPT) != 0);
static_assert((FnTraitsVariadicMemberTraits::modifie & SRefl::fn_qualify::SREFL_VARIADIC) != 0);

// field_traits exposes the same query set on every branch.
using FnTraitsDataMember = FTF(decltype(&FnTraitsProbe::x), FnTraitsProbe, "x");
static_assert(FnTraitsDataMember::is_variable());
static_assert(!FnTraitsDataMember::is_function());
static_assert(FnTraitsDataMember::is_member());
static_assert(!FnTraitsDataMember::is_static());
static_assert(!FnTraitsDataMember::is_const());
static_assert(!FnTraitsDataMember::is_volatile());
static_assert(!FnTraitsDataMember::is_lvalue());
static_assert(!FnTraitsDataMember::is_rvalue());
static_assert(!FnTraitsDataMember::is_noexcept());
static_assert(!FnTraitsDataMember::is_variadic());

using FnTraitsFreeField = FTF(decltype(fn_traits_free_fn), void, "free_fn");
static_assert(FnTraitsFreeField::is_function());
static_assert(!FnTraitsFreeField::is_variable());
static_assert(!FnTraitsFreeField::is_member());
static_assert(FnTraitsFreeField::is_static());
static_assert(!FnTraitsFreeField::is_const());
static_assert(!FnTraitsFreeField::is_volatile());
static_assert(!FnTraitsFreeField::is_lvalue());
static_assert(!FnTraitsFreeField::is_rvalue());
static_assert(FnTraitsFreeField::is_noexcept());
static_assert(!FnTraitsFreeField::is_variadic());

using FnTraitsFreeVar = FTF(decltype(fn_traits_free_var), void, "free_var");
static_assert(FnTraitsFreeVar::is_variable());
static_assert(!FnTraitsFreeVar::is_function());
static_assert(!FnTraitsFreeVar::is_member());
static_assert(FnTraitsFreeVar::is_static());
static_assert(FnTraitsFreeVar::is_const());
static_assert(!FnTraitsFreeVar::is_volatile());
static_assert(!FnTraitsFreeVar::is_lvalue());
static_assert(!FnTraitsFreeVar::is_rvalue());
static_assert(!FnTraitsFreeVar::is_noexcept());
static_assert(!FnTraitsFreeVar::is_variadic());

// Free/static registration macros now compile and retain the qualifiers.
static constexpr auto fn_traits_registered_fn = SKL_RFS_NOR_FN(fn_traits_free_fn);
static_assert(fn_traits_registered_fn.is_function());
static_assert(fn_traits_registered_fn.is_static());
static_assert(fn_traits_registered_fn.is_noexcept());

static constexpr auto fn_traits_registered_var = SKL_RFS_NOR_VAR(fn_traits_free_var);
static_assert(fn_traits_registered_var.is_variable());
static_assert(fn_traits_registered_var.is_static());
static_assert(fn_traits_registered_var.is_const());

static constexpr auto fn_traits_registered_static_var = SKL_RFS_NOR_VAR(FnTraitsProbe::sv);
static_assert(fn_traits_registered_static_var.is_variable());
static_assert(fn_traits_registered_static_var.is_static());
static_assert(fn_traits_registered_static_var.is_const());

static constexpr auto fn_traits_registered_fn_ptr = SKL_RFS_OVR_FN(fn_traits_free_fn, void (*)(int) noexcept);
static_assert(fn_traits_registered_fn_ptr.is_function());
static_assert(fn_traits_registered_fn_ptr.is_noexcept());

static constexpr auto fn_traits_registered_static_member = SKL_RFS_NOR_FN(FnTraitsProbe::sm);
static_assert(fn_traits_registered_static_member.is_function());
static_assert(fn_traits_registered_static_member.is_static());
static_assert(fn_traits_registered_static_member.is_noexcept());

static constexpr auto fn_traits_registered_static_member_type =
    SKL_RFS_OVR_FN(FnTraitsProbe::sm, decltype(FnTraitsProbe::sm));
static_assert(fn_traits_registered_static_member_type.is_function());
static_assert(fn_traits_registered_static_member_type.is_static());
static_assert(fn_traits_registered_static_member_type.is_noexcept());

// A function pointer type is normalized back to a function type.
static constexpr auto fn_traits_registered_static_member_ptr_type =
    SKL_RFS_OVR_FN(FnTraitsProbe::sm, decltype(&FnTraitsProbe::sm));
static_assert(fn_traits_registered_static_member_ptr_type.is_function());
static_assert(fn_traits_registered_static_member_ptr_type.is_static());
static_assert(fn_traits_registered_static_member_ptr_type.is_noexcept());

static constexpr auto fn_traits_registered_member = SKL_RFS_OVR_FN(&FnTraitsProbe::f0, decltype(&FnTraitsProbe::f0));
static_assert(fn_traits_registered_member.is_function());
static_assert(fn_traits_registered_member.is_member());
static_assert(!fn_traits_registered_member.is_static());

// Qualified member pointers still recover their class through fn_class_t.
static constexpr auto fn_traits_registered_qualified_member =
    SKL_RFS_OVR_FN(&FnTraitsProbe::f6, decltype(&FnTraitsProbe::f6));
static_assert(fn_traits_registered_qualified_member.is_const());
static_assert(fn_traits_registered_qualified_member.is_member());
static_assert(std::is_same_v<SRefl::fn_class_t<decltype(&FnTraitsProbe::f6)>, FnTraitsProbe>);
static_assert(std::is_same_v<SRefl::fn_class_t<decltype(&FnTraitsProbe::v0)>, FnTraitsProbe>);
static_assert(std::is_same_v<SRefl::fn_class_t<decltype(&FnTraitsProbe::v6)>, FnTraitsProbe>);
static_assert(std::is_same_v<SRefl::fn_class_t<decltype(&FnTraitsProbe::v23)>, FnTraitsProbe>);
static_assert(std::is_same_v<SRefl::fn_class_t<decltype(fn_traits_free_fn)>, void>);
static_assert(std::is_same_v<SRefl::normalize_fn_t<void (*)(int) noexcept>, void(int) noexcept>);

// qualified_hash also includes the class hash when the class is registered.
struct FnTraitsTaggedA {
    int f(int) { return 0; }
};
struct FnTraitsTaggedB {
    int f(int) { return 0; }
};
STATIC_TYPE_TAG(FnTraitsTaggedA, "FnTraitsTaggedA");
STATIC_TYPE_TAG(FnTraitsTaggedB, "FnTraitsTaggedB");
static_assert(FT(decltype(&FnTraitsTaggedA::f), FnTraitsTaggedA, "f")::qualified_hash
              != FT(decltype(&FnTraitsTaggedB::f), FnTraitsTaggedB, "f")::qualified_hash);

// hash is the ABI signature hash; qualified_hash distinguishes qualifiers.
static_assert(FT(decltype(&FnTraitsProbe::f0), FnTraitsProbe, "f0")::hash
              == FT(decltype(&FnTraitsProbe::f6), FnTraitsProbe, "f6")::hash);
static_assert(FT(decltype(&FnTraitsProbe::f0), FnTraitsProbe, "f0")::qualified_hash
              != FT(decltype(&FnTraitsProbe::f6), FnTraitsProbe, "f6")::qualified_hash);
static_assert(FT(decltype(&FnTraitsProbe::f0), FnTraitsProbe, "f0")::signature_hash
              == FT(decltype(&FnTraitsProbe::f0), FnTraitsProbe, "f0")::hash);
static_assert(FT(decltype(&FnTraitsProbe::f0), FnTraitsProbe, "f0")::qualified_hash
              != FT(decltype(&FnTraitsProbe::v0), FnTraitsProbe, "v0")::qualified_hash);

TEST_CASE("fn_traits fixes: qualifiers, variadic, free entities", "[static][fn]") {
    REQUIRE(SRefl::is_Kind<decltype(fn_traits_free_fn)>() == SRefl::Kind::FreeOrStatic_Fn);
    REQUIRE(SRefl::is_Kind<decltype(&FnTraitsProbe::f0)>() == SRefl::Kind::NonStaticMem_Fn);
    REQUIRE(SRefl::is_Kind<decltype(&FnTraitsProbe::x)>() == SRefl::Kind::NonStaticMem_Var);

    constexpr auto free_fn_traits = SKL_RFS_NOR_FN(fn_traits_free_fn);
    REQUIRE(free_fn_traits.is_function());
    REQUIRE(free_fn_traits.is_static());
    REQUIRE(free_fn_traits.is_noexcept());

    constexpr auto free_var_traits = SKL_RFS_NOR_VAR(fn_traits_free_var);
    REQUIRE(free_var_traits.is_variable());
    REQUIRE(free_var_traits.is_static());
    REQUIRE(free_var_traits.is_const());

    constexpr auto member_traits = SKL_RFS_OVR_FN(&FnTraitsProbe::f0, decltype(&FnTraitsProbe::f0));
    REQUIRE(member_traits.is_function());
    REQUIRE(member_traits.is_member());
    REQUIRE(!member_traits.is_static());

    REQUIRE(FnTraitsVariadicTraits::is_variadic);
    REQUIRE(FnTraitsVariadicTraits::params_count == 1);
    REQUIRE(FnTraitsVariadicMemberTraits::is_variadic);
}
