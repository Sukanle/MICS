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

export module skl.mics.runtime:type.hash;

import std.compat;
import skl.mics.utils;
import :config;

export namespace skl::mics::utils {

// The low word preserves the established type hash. The high word is a
// deterministic second domain, so runtime TypeId remains 128-bit without
// changing the existing hash64 API used by function and string metadata.
template<typename T>
constexpr skl::mics::rt::TypeId type_hash128() noexcept {
    const hash64_t low = type_hash<T>();
    const hash64_t high = mix(cstr64("abix.type"), low);
    return {low, high};
}

}   // namespace skl::mics::utils
