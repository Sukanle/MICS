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
#ifndef SKL_MICS_UTIL_ALLOCATOR_H
#define SKL_MICS_UTIL_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

namespace skl::mics::util {

namespace detail {
#if defined(__GNUC__) || defined(__clang__)
// <stdlib.h> hides malloc/free in a freestanding translation unit even though
// the builtins remain usable. This keeps the default policy valid with
// -ffreestanding without pulling in a hosted libc declaration.
#  define SKL_MICS_ALLOC_MALLOC(size) __builtin_malloc(size)
#  define SKL_MICS_ALLOC_FREE(ptr) __builtin_free(ptr)
#else
#  define SKL_MICS_ALLOC_MALLOC(size) ::malloc(size)
#  define SKL_MICS_ALLOC_FREE(ptr) ::free(ptr)
#endif
}   // namespace detail

// An allocation policy is the only extension point MICS containers use.
//
// It is deliberately *not* a container type: a host can route MICS allocations
// through its own arena, ABIX's abix_allocator table, a pool, or plain
// malloc/free without changing the layout or the public API of vector<T>.
//
// Contract:
//   * `allocate` returns storage aligned to `align` (a power of two), or null.
//   * `deallocate` receives exactly the pointer returned by `allocate` and the
//     same `context`; it must accept null as a no-op.
//   * `context` lifetime must outlive every allocation made with this policy.
using allocate_fn = void *(*)(size_t size, size_t align, void *context);
using deallocate_fn = void (*)(void *ptr, void *context);

struct alloc_policy {
    allocate_fn allocate;
    deallocate_fn deallocate;
    void *context;
};

using AllocPolicy = alloc_policy;

namespace detail {

inline void *malloc_aligned(size_t size, size_t align, void * /*context*/) noexcept {
    if (size == 0) return nullptr;

    if (align < alignof(void *)) align = alignof(void *);
    // Round a non-power-of-two request up instead of silently misaligning it.
    if ((align & (align - 1)) != 0) {
        size_t rounded = 1;
        while (rounded < align && rounded <= (SIZE_MAX >> 1))
            rounded <<= 1;
        align = rounded;
    }

    // Keep room for the alignment adjustment and the original malloc pointer.
    if (size > SIZE_MAX - align - sizeof(void *)) return nullptr;

    void *raw = SKL_MICS_ALLOC_MALLOC(size + align - 1 + sizeof(void *));
    if (!raw) return nullptr;

    const uintptr_t base = reinterpret_cast<uintptr_t>(raw) + sizeof(void *);
    const uintptr_t aligned = (base + (align - 1)) & ~static_cast<uintptr_t>(align - 1);
    reinterpret_cast<void **>(aligned)[-1] = raw;
    return reinterpret_cast<void *>(aligned);
}

inline void malloc_deallocate(void *ptr, void * /*context*/) noexcept {
    if (!ptr) return;
    SKL_MICS_ALLOC_FREE(reinterpret_cast<void **>(ptr)[-1]);
}

}   // namespace detail

// The default policy keeps MICS self-contained: plain malloc/free with a small
// alignment header, so over-aligned element types do not invoke UB.
inline const alloc_policy &default_alloc_policy() noexcept {
    static const alloc_policy policy{&detail::malloc_aligned, &detail::malloc_deallocate, nullptr};
    return policy;
}

inline const alloc_policy &malloc_alloc_policy() noexcept { return default_alloc_policy(); }

}   // namespace skl::mics::util

#endif   // SKL_MICS_UTIL_ALLOCATOR_H
