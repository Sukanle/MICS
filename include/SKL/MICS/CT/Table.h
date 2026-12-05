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
#ifndef SKL_MICS_CT_TABLE_H_
#define SKL_MICS_CT_TABLE_H_

#include "SKL/MICS/Util/Array.h"   // IWYU pragma: keep

namespace skl::mics::ct {

// Compact, typed macro tables.  A table is a homogeneous array of
// {name, member pointer} or {name, function pointer} entries.  It does not
// materialize a distinct field_traits type or a named Registry::_field object
// per member, which makes bulk traversal much cheaper to compile than the
// named static-reflection API.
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

template<typename T, typename M, size_t N, typename F>
constexpr void for_each_table_field(const skl::mics::util::array<table_field<T, M>, N> &fields, F &&f) {
    for (const auto &field : fields)
        f(field);
}

template<typename T, typename Ptr, size_t N, typename F>
constexpr void for_each_table_method(const skl::mics::util::array<table_method<T, Ptr>, N> &methods, F &&f) {
    for (const auto &method : methods)
        f(method);
}

}   // namespace skl::mics::ct

// Build a homogeneous field table.  Fields of different types need separate
// tables; non-static data members only (bit-fields cannot be addressed).
#define SKL_RFS_TABLE_BEGIN(NAME) static constexpr auto NAME = ::skl::mics::util::array {
#define SKL_RFS_TABLE_FIELD(TYPE, MEM) ::skl::mics::ct::table_field<TYPE, decltype(TYPE::MEM)>{#MEM, &TYPE::MEM},
#define SKL_RFS_TABLE_END() \
    }                       \
    ;

// Build a homogeneous method table.  Methods of different signatures need
// separate tables.  For an overloaded method, use SKL_RFS_METHOD_OVR with the
// selected pointer type.
#define SKL_RFS_METHOD_TABLE_BEGIN(NAME) static constexpr auto NAME = ::skl::mics::util::array {
#define SKL_RFS_METHOD(TYPE, MEM) ::skl::mics::ct::table_method<TYPE, decltype(&TYPE::MEM)>{#MEM, &TYPE::MEM},
#define SKL_RFS_METHOD_OVR(TYPE, MEM, PTR_TYPE) \
    ::skl::mics::ct::table_method<TYPE, PTR_TYPE>{#MEM, static_cast<PTR_TYPE>(&TYPE::MEM)},
#define SKL_RFS_METHOD_TABLE_END() \
    }                              \
    ;

#endif
