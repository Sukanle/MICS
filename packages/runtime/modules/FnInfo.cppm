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

export module skl.mics.runtime:info.function;

import std.compat;
import skl.mics.utils;
import :config;

export namespace skl::mics::rt {

using MethodInvoker = void (*)(void *obj, void **args, void *result);

struct ParamInfo {
    const char *name = nullptr;
    TypeId type_id{};
};

// Borrowed view of a parameter table. `params` may be empty; the owner of the
// backing array is the same producer that owns the enclosing TypeInfo tables.
struct FnInfo {
    const char *name = nullptr;
    TypeId return_type_id = INVALID_TYPE_ID;
    skl::mics::utils::span<const ParamInfo> params{};
    MethodInvoker invoker = nullptr;
    Visibility visibility = Visibility::Public;
    bool is_const = false;
    bool is_static = false;
    bool is_virtual = false;
    bool is_noexcept = false;
    bool is_variadic = false;
    // MICS fn_qualify bits (const/volatile/&/&&/noexcept/variadic) and the full
    // function-type hash.  The bits are defined in CT/FnTraits.h; RT keeps them
    // as a plain byte to avoid a CT dependency.
    uint8_t qualifiers = 0;
    uint64_t qualified_hash = 0;

    constexpr FnInfo() noexcept = default;

    constexpr FnInfo(const char *function_name, TypeId return_id,
        skl::mics::utils::span<const ParamInfo> parameter_table, MethodInvoker invoke,
        Visibility vis = Visibility::Public, bool cnst = false, bool st = false) noexcept
        : name(function_name)
        , return_type_id(return_id)
        , params(parameter_table)
        , invoker(invoke)
        , visibility(vis)
        , is_const(cnst)
        , is_static(st) {}
};

static_assert(std::is_trivially_copyable<FnInfo>::value, "FnInfo must stay a plain borrowed descriptor");

}   // namespace skl::mics::rt
