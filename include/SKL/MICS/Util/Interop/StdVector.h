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
#ifndef SKL_MICS_UTIL_INTEROP_STD_VECTOR_H
#define SKL_MICS_UTIL_INTEROP_STD_VECTOR_H

// The STL boundary lives here, not in Util/Vector.h. A freestanding or
// -fno-exceptions build can include vector<T> without pulling in <vector>.

#include <vector>

#include "SKL/MICS/Util/Span.h"
#include "SKL/MICS/Util/Vector.h"

namespace skl::mics::util {

template<class _Tp>
std::vector<_Tp> to_std(const vector<_Tp> &__source) {
    std::vector<_Tp> __result;
    __result.reserve(__source.size());
    for (const auto &__value : __source)
        __result.push_back(__value);
    return __result;
}

template<class _Tp>
bool append_from_std(vector_builder<_Tp> &__builder, const std::vector<_Tp> &__source) noexcept {
    return __builder.append(__source.data(), __source.size());
}

template<class _Tp>
vector<_Tp> make_vector(const std::vector<_Tp> &__source) noexcept {
    vector_builder<_Tp> __builder;
    append_from_std(__builder, __source);
    return std::move(__builder).build();
}

template<class _Tp>
vector<_Tp> make_vector(std::vector<_Tp> &&__source) noexcept {
    vector_builder<_Tp> __builder;
    __builder.reserve(__source.size());
    for (auto &__value : __source)
        __builder.push_back(std::move(__value));
    return std::move(__builder).build();
}

}   // namespace skl::mics::util

#endif   // SKL_MICS_UTIL_INTEROP_STD_VECTOR_H
