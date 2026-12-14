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

export module skl.mics.comptime;

export import :config;
export import :fp.base;
export import :fp;
export import :traits.string;
export import :traits.variable;
export import :traits.enumerate;
export import :traits.function;
export import :refl.base;
export import :refl;
export import :reflect.std;
export import :table;

export namespace skl::mics::comptime {
void comptime_anchor() noexcept {}
}   // namespace skl::mics::comptime
