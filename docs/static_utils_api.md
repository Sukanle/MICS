# Static Reflection & Utils API Reference

This document describes the `mcpp` branch. The compile-time reflection code lives in `packages/comptime` (module `skl.mics.comptime`) and the shared utility code lives in `packages/utils` (module `skl.mics.utils`). Import the top-level modules; the partitions are implementation details.

```cpp
import skl.mics.utils;
import skl.mics.comptime;
```

> **Namespace mapping:** `skl::mics::ct` is the compile-time reflection namespace, `skl::mics::utils` does not exist (the utility namespace is `skl::mics::utils`), and `skl::mics::ct::fp` is the type-list functional layer.

---

## 1. Utils (`skl.mics.utils`)

### 1.1 `:hash` — FNV-1a Hash Functions

**Namespace:** `skl::mics::utils`

| Symbol        | Type                 | Description                                         |
| ------------- | -------------------- | --------------------------------------------------- |
| `hash64_t`    | `uint64_t`           | 64-bit hash type alias                              |
| `hash32_t`    | `uint32_t`           | 32-bit hash type alias                              |
| `fnv1a(s, n)` | `constexpr hash64_t` | FNV-1a hash of byte buffer `s` of length `n`        |
| `cstr64(s)`   | `constexpr hash64_t` | FNV-1a hash of null-terminated C string             |
| `cstr32(s)`   | `constexpr hash32_t` | 32-bit truncated FNV-1a hash of C string            |
| `mix(a, b)`   | `constexpr hash64_t` | Hash combine: `a ^ (b + MIX + (a << 6) + (a >> 2))` |
| `version(v)`  | `constexpr hash64_t` | Alias for `cstr64(v)`, used for version strings     |

Calling conventions are not encoded by MICS. They are ABI/loader metadata owned by ABIX (`skl::abix::cc::tag` in `SKL/ABIX/Util/AbiHash.h`); `compute_fn_hash` deliberately excludes them.

```cpp
using namespace skl::mics::utils;

constexpr auto h = cstr64("MyType");
constexpr auto combined = mix(h, cstr64("::field"));
```

### 1.2 `:type.hash` — Compile-time Type to Hash

**Namespace:** `skl::mics::utils`

| Symbol             | Type                 | Description                                        |
| ------------------ | -------------------- | -------------------------------------------------- |
| `type_hash<T>()`   | `constexpr hash64_t` | Generate a stable compile-time hash for type `T`   |
| `type_hash_v<T>`   | `hash64_t`           | Variable-template form of `type_hash<T>()`         |
| `type_tag<T>`      | struct               | User-extensible tag; specialize it to register `T` |
| `integral_type<T>` | concept              | Integral types excluding `bool` and `char`         |

The hash path covers:

- integral types by width and signedness (`i8`/`u8` ... `i64`/`u64`), excluding `bool` and `char`;
- `void`, `bool`, `char`, `char8_t`, `char16_t`, `char32_t`, `wchar_t`;
- floating-point types by format (`is_iec559`, mantissa width and storage width), so `float`/`double`/`long double` stay distinct when their formats differ;
- pointers and references as `mix(cstr64("p"|"l"|"r"), type_hash<U>())`;
- user types registered with a `type_tag` specialization.

`type_hash<T>()` for an unregistered class, union, enum, function or member-pointer type is a compile-time error. Register the type first:

```cpp
struct MyStruct { int x; };

template<>
struct skl::mics::utils::type_tag<MyStruct> {
    static constexpr bool defined = true;
    static constexpr skl::mics::utils::hash64_t value = skl::mics::utils::cstr64("MyStruct");
};

static_assert(skl::mics::utils::type_hash_v<MyStruct> == skl::mics::utils::cstr64("MyStruct"));
```

The `STATIC_TYPE_TAG` macro in `packages/utils/modules/TypeHash.cppm` is defined inside the module unit and is not visible to importers. Specialize `type_tag<T>` directly in user code.

`type_hash128<T>()` is provided by the runtime package and returns a 128-bit `skl::mics::rt::TypeId`; see the dynamic API document.

### 1.3 `:array` — Fixed-Size Compile-Time Array

**Namespace:** `skl::mics::utils`

`array<T, Count>` is a minimal aggregate over a C array. It has no allocator, no bounds checking and no dependency on `std::array`; every operation is `constexpr`.

| Symbol                                                  | Description                                                                                      |
| ------------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| `array<T, Count = 0>`                                   | Aggregate with a public `T values[Count == 0 ? 1 : Count]`; `size()` returns `Count`             |
| `array{...}`                                            | Deduction guide; deduces `T` and the element count from a braced list                            |
| `array{}`                                               | Deduction guide for the empty form: `array<empty_element, 0>`                                    |
| `empty_element`                                         | Tag type with always-equal comparison, used by the empty CTAD form                               |
| `data()`                                                | Pointer to the first element; valid for the array's lifetime                                     |
| `size()`                                                | `static constexpr size_t`; returns `Count`                                                       |
| `operator[](i)`                                         | Unchecked element access, mutable and const overloads                                            |
| `begin()` / `end()`                                     | Pointer iterators, mutable and const overloads                                                   |
| `operator==` / `operator!=`                             | `constexpr` element-wise comparison; requires `T::operator==`                                    |
| `make_index_sequence<T, N, Start>(std::index_sequence)` | Builds `T{Start, Start + 1, ...}` for the supplied index sequence                                |
| `make_iota<T, N, Start = 1>()`                          | Builds `T{Start, ..., Start + N - 1}`; the default start is **1**, pass `0` for zero-based slots |

```cpp
namespace util = skl::mics::utils;

constexpr utils::array<int, 3> a{1, 2, 3};
static_assert(a.size() == 3);
static_assert(a[1] == 2);

constexpr auto b = utils::array{1, 2, 3};   // array<int, 3>
static_assert(a == b);

constexpr utils::array empty{};
static_assert(empty.size() == 0);
static_assert(empty.data() != nullptr);   // one dummy slot is still allocated
```

`Count == 0` is stored as one dummy element rather than a zero-length C array, so `data()` remains a valid pointer and `begin() == end()`.

`make_iota` is useful for zero-based slot tables:

```cpp
struct Slots {
    uint32_t area;
    uint32_t resize;
};

constexpr Slots slots = utils::make_iota<Slots, 2, 0>();
static_assert(slots.area == 0);
static_assert(slots.resize == 1);
```

### 1.4 `:allocator` — Allocation Policy

**Namespace:** `skl::mics::utils`

An allocation policy is the only extension point MICS containers use.

| Symbol                   | Description                                                                |
| ------------------------ | -------------------------------------------------------------------------- |
| `allocate_fn`            | `void *(*)(size_t size, size_t align, void *context)`                      |
| `deallocate_fn`          | `void (*)(void *ptr, void *context)`                                       |
| `alloc_policy`           | `{ allocate, deallocate, context }`                                        |
| `default_alloc_policy()` | Aligned `malloc`/`free` policy; usable in freestanding builds via builtins |
| `malloc_alloc_policy()`  | Alias for `default_alloc_policy()`                                         |

Contract:

- `allocate` returns storage aligned to `align` (a power of two), or null.
- `deallocate` receives exactly the pointer returned by `allocate` and the same `context`; it must accept null as a no-op.
- `context` must outlive every allocation made with this policy.

### 1.5 `:vector` — STL-free Immutable Container

**Namespace:** `skl::mics::utils`

`vector<T>` is an immutable, build-then-freeze container. It is a utility, not a replacement for `std::vector` and not an ABI carrier for runtime descriptors (use `span` for that).

| Constraint                     | Implementation                                            |
| ------------------------------ | --------------------------------------------------------- |
| No default construction        | `vector() = delete`                                       |
| No copy                        | Copy constructor/assignment both `= delete`               |
| Move-only                      | Move constructor/assignment                               |
| Single legal source            | Constructed via `vector_builder<T>` friend factory        |
| Immutable                      | All member functions are `const`, no mutation interface   |
| Allocation                     | Injected `alloc_policy`; default is aligned malloc/free   |
| External holding/serialization | `:interop.std.vector`: `to_std(v)`, `make_vector(source)` |

Layout: four words (`data`, `size`, `capacity`, `alloc_policy*`), 32 bytes on a 64-bit target. The policy pointer makes `release()` / `adopt()` safe across policy boundaries.

Main API:

| Method              | Returns               | Description                          |
| ------------------- | --------------------- | ------------------------------------ |
| `size()`            | `size_t`              | Element count                        |
| `capacity()`        | `size_t`              | Allocated capacity                   |
| `empty()`           | `bool`                | Whether empty                        |
| `operator[](i)`     | `const T&`            | Subscript access (no bounds check)   |
| `at(i)`             | `const T&`            | Subscript access (with bounds check) |
| `front()`           | `const T&`            | First element                        |
| `back()`            | `const T&`            | Last element                         |
| `data()`            | `const T*`            | Raw pointer                          |
| `allocator()`       | `const alloc_policy&` | Backing allocation policy            |
| `begin()` / `end()` | `const T*`            | Iterators (const-only)               |

`vector_builder<T>` is the mutable builder and the only legal source for constructing `vector`:

| Method                  | Description                                |
| ----------------------- | ------------------------------------------ |
| `push_back(val)`        | Append element                             |
| `emplace_back(args...)` | In-place construct element                 |
| `reserve(n)`            | Reserve capacity                           |
| `build() &&`            | Consume builder, return immutable `vector` |
| `append(ptr, count)`    | Append a contiguous range                  |

```cpp
utils::vector_builder<int> builder;
builder.push_back(1);
builder.push_back(2);
builder.push_back(3);
utils::vector<int> values = std::move(builder).build();

for (size_t i = 0; i != values.size(); ++i)
    printf("%d\n", values[i]);

std::vector<int> copy = utils::to_std(values);
```

### 1.6 `:string.view` — Lightweight String View

**Namespace:** `skl::mics::utils`

`string_view` is a non-owning `{ const char*, size_t }` pair with `constexpr` access and comparison.

| Method                               | Description                              |
| ------------------------------------ | ---------------------------------------- |
| `string_view()`                      | Empty view                               |
| `string_view(const char (&)[N])`     | View over a string literal, size `N - 1` |
| `string_view(const char*, size_t)`   | View over a buffer                       |
| `string_view(const char*)`           | View over a null-terminated string       |
| `data()` / `size()` / `empty()`      | Accessors                                |
| `operator==` / `operator<`           | Lexicographic comparison                 |
| `substr(pos)` / `substr(pos, count)` | Sub-view                                 |

The optional `:interop.std.string_view` partition provides `from_std(std::string_view)` and `to_std(string_view)`.

### 1.7 `:span` — Borrowed Contiguous View

**Namespace:** `skl::mics::utils`

`span<T>` is a deliberately C-ABI-shaped borrowed view: two words, no ownership and no mutation. The layout maps to an `abix_span`-style descriptor.

| Member                          | Description                   |
| ------------------------------- | ----------------------------- |
| `span()`                        | Empty view                    |
| `span(T*, size_t)`              | View over a pointer and count |
| `span(T (&)[N])`                | View over a C array           |
| `data()` / `size()` / `empty()` | Accessors                     |
| `begin()` / `end()`             | Pointer iterators             |
| `operator[](i)`                 | Unchecked access              |
| `first(count)`                  | Prefix view                   |

`as_span` adapts any contiguous range that exposes `data()` and `size()` through the `span_source` concept:

```cpp
template<class R>
concept span_source = requires(R &range) {
    { *range.data() };
    { range.size() } -> std::convertible_to<size_t>;
};
```

Overloads accept lvalue ranges, `const` ranges, C arrays, pointer/count pairs and existing spans. Passing a temporary range is rejected by a deleted overload so the returned span can never dangle:

```cpp
template<class R>
    requires (!std::is_lvalue_reference_v<R>)
void as_span(R &&) = delete;
```

```cpp
std::vector<int> source{1, 2, 3};
utils::span<const int> view = utils::as_span(source);
utils::span<const int> prefix = view.first(2);
```

`std::vector`, `std::array`, `mics::utils::vector`, ETL/EASTL vectors and C arrays all work through structure, not identity. `std::deque` does not.

### 1.8 `:fn.hash` — Function-Signature Folding Hash

**Namespace:** `skl::mics::utils`

| Symbol                                     | Type                 | Description                                                                                           |
| ------------------------------------------ | -------------------- | ----------------------------------------------------------------------------------------------------- |
| `compute_fn_hash<RetHash, ArgHashes...>()` | `constexpr hash64_t` | Fold a return-type hash plus a sequence of argument-type hashes into a stable function-signature hash |

This is the single source of truth for folding a function signature into a hash that deliberately excludes calling-convention encoding. MICS `skl::mics::ct::fn_traits` uses it; ABIX keeps an identical copy in `SKL/ABIX/Util/AbiHash.h` for the cross-DLL signature layer, guarded by golden tests.

```cpp
constexpr auto h = utils::compute_fn_hash<utils::type_hash_v<int>, utils::type_hash_v<int>>();
```

### 1.9 STL Interop Partitions

`skl.mics.utils` exports two optional partitions:

| Partition                  | Contents                                                                                          |
| -------------------------- | ------------------------------------------------------------------------------------------------- |
| `:interop.std.string_view` | `from_std(std::string_view)`, `to_std(string_view)`                                               |
| `:interop.std.vector`      | `to_std(const vector<T>&)`, `make_vector(const std::vector<T>&)`, `make_vector(std::vector<T>&&)` |

The STL boundary lives in these partitions, not in the core containers, so a freestanding or `-fno-exceptions` build can use `vector<T>` without pulling in `<vector>`.

---

## 2. Compile-time Reflection (`skl.mics.comptime`)

### 2.1 `:config` — Core Type Definitions

**Namespace:** `skl::mics::ct`

| Symbol                              | Type           | Description                                                |
| ----------------------------------- | -------------- | ---------------------------------------------------------- |
| `template_depth`                    | `uint8_t`      | Alias for template recursion depth counter                 |
| `template_constants`                | `uint8_t`      | Alias for template constant values                         |
| `type_list<Args...>`                | struct         | Heterogeneous type list, `count = sizeof...(Args)`         |
| `empty_list`                        | type alias     | `type_list<>`                                              |
| `is_type_list_of<T>`                | trait          | `::value` is `true` if `T` is a `type_list<...>`           |
| `is_type_list_of_v<T>`              | `bool`         | Variable-template form                                     |
| `is_virtual_base_of<Base, Derived>` | trait          | Detects virtual base class relationships                   |
| `MAX_TEMPLATE_DEPTH`                | internal macro | Compile definition in `:config`; not exported to importers |
| `MAX_TEMPLATE_CONSTANTS`            | internal macro | Compile definition in `:config`; not exported to importers |

`is_virtual_base_of` uses `__builtin_is_virtual_base_of` when available; otherwise it falls back to a `requires`-constrained conversion check.

### 2.2 `:traits.string` — Non-Type Template String

**Namespace:** `skl::mics::ct`

`template_string<N>` stores a string literal as a non-type template parameter. `N` includes the terminating null and must be at most 32 (so the content is at most 31 characters).

| Symbol                    | Description                                                  |
| ------------------------- | ------------------------------------------------------------ |
| `template_string<N>`      | Non-type template string; construct from `const char (&)[N]` |
| `template_string::data()` | `consteval const char*`                                      |
| `template_string::size()` | `consteval uint8_t`, `N - 1`                                 |
| `NameAccessor<Name>()`    | `consteval const char*` for a `template_string` argument     |

```cpp
template<skl::mics::ct::template_string Name>
struct my_trait {
    static constexpr auto name = Name;
};

using traits = my_trait<"hello">;
static_assert(traits::name.size() == 5);
```

### 2.3 `:fp.base` / `:fp` — Type List Functional Programming

**Namespace:** `skl::mics::ct::fp`

A compile-time functional programming layer over `type_list<...>`. `:fp.base` contains the implementation structs (`base_*`); `:fp` exports the user-facing aliases.

#### Element Access

| Operation      | Signature                | Description              |
| -------------- | ------------------------ | ------------------------ |
| `nth<List, N>` | `using = type`           | N-th element (0-indexed) |
| `head<List>`   | `using = type`           | First element            |
| `tail<List>`   | `using = type`           | Last element             |
| `other<List>`  | `using = type_list<...>` | All but first element    |

`nth` is implemented with `std::tuple_element_t` and a constrained partial specialization; an out-of-range index is a compile-time error.

#### Modification

| Operation              | Signature                      | Description                        |
| ---------------------- | ------------------------------ | ---------------------------------- |
| `push_front<List, T>`  | `using = base_push_front<...>` | Prepend `T`; append `::type`       |
| `push_back<List, T>`   | `using = base_push_back<...>`  | Append `T`; append `::type`        |
| `pop_front<List>`      | `using = base_pop_front<...>`  | Remove first; append `::type`      |
| `pop_back<List>`       | `using = base_pop_back<...>`   | Remove last; append `::type`       |
| `concat<Lists...>`     | `using = base_concat<...>`     | Concatenate lists; append `::type` |
| `remove<List, Target>` | `using = type_list<...>`       | Remove all `Target` occurrences    |

#### Query & Statistics

| Operation                  | Signature                      | Description                                     |
| -------------------------- | ------------------------------ | ----------------------------------------------- |
| `size<List>`               | `constexpr template_constants` | Element count                                   |
| `count<List, F>`           | `constexpr template_constants` | Count elements satisfying `F<T>::value`         |
| `find_index<List, Target>` | `constexpr signed`             | Index of `Target`; not-found is a compile error |

`count` is a fold expression; `find_index` scans the pack once in a `constexpr` function instead of recursing through one `type_list` per element.

#### Higher-Order

| Operation                   | Signature                | Description                                   |
| --------------------------- | ------------------------ | --------------------------------------------- |
| `map<List, F, T>`           | `using = type_list<...>` | Replace elements where `F<T>::value` with `T` |
| `transform<F, List>`        | `using = type_list<...>` | Apply `F<T>::type` to each element            |
| `flat_map<F, List>`         | `using = type_list<...>` | Apply `F<T>::type` and flatten                |
| `filter<List, F>`           | `using = type_list<...>` | Keep elements where `F<T>::value`             |
| `filter_args<List, F, Arg>` | `using = type_list<...>` | Filter with an additional argument            |
| `fold<List, Init, Func>`    | `using = type`           | Left-fold with `Func<Acc, T>::type`           |
| `unique<List>`              | `using = type_list<...>` | Remove duplicate types                        |

`unique` is recursive. It removes duplicates but does not preserve source order when duplicates are present; do not rely on the order of the resulting list.

```cpp
using List = skl::mics::ct::type_list<int, char, double, int>;
using Filtered = skl::mics::ct::fp::filter<List, std::is_integral>;
using Unique = skl::mics::ct::fp::unique<Filtered>;
constexpr auto n = skl::mics::ct::fp::size<Unique>;
```

### 2.4 `:traits.variable` — Variable / Field Traits

**Namespace:** `skl::mics::ct`

| Symbol                         | Description                                                               |
| ------------------------------ | ------------------------------------------------------------------------- |
| `var_type<T>`                  | Base: `type = T`, `var_ptr = T*`                                          |
| `var_type<T Class::*>`         | Member pointer: `m_var_ptr = T Class::*`, `class_t = Class`, `type = T`   |
| `__base_var_traits<T, Name>`   | `name`, `is_const()`, `is_volatile()`, `is_const_v`, `is_volatile_v`      |
| `var_traits<T, Name>`          | Free/static variable: `is_member = false`                                 |
| `var_traits<T Class::*, Name>` | Member variable: `is_member = false`, `m_var_ptr` and `class_t` available |

The second template parameter is a direct `template_string`, not a macro:

```cpp
using traits = skl::mics::ct::var_traits<int, "value">;
static_assert(traits::name.size() == 5);
```

### 2.5 `:traits.function` — Function / Method Traits

**Namespace:** `skl::mics::ct`

| Symbol                                     | Description                                                                                        |
| ------------------------------------------ | -------------------------------------------------------------------------------------------------- |
| `function_type<T>`                         | Concept: `T` is a function type, function pointer, or member function pointer                      |
| `fn_type<Signature, Class = void>`         | Extracts `ret_t`, `class_t`, `args_t` (as `std::tuple`), `is_variadic`                             |
| `__base_fn_traits<Signature, Class, Name>` | `name`, `is_member`, `is_static`, `params_count`, `hash`, `is_variadic`                            |
| `fn_traits<Signature, Class, Name>`        | Full traits with `fn_ptr`/`m_fn_ptr`, `modifie`, `signature_hash`, `qualified_hash`, `is_variadic` |

The `fn_type`, `__base_fn_traits` and `fn_traits` primary templates carry a `static_assert(function_type<T>, ...)`. An unsupported `T` reports a readable constraint message instead of an incomplete-type error. The 24 cv/ref/noexcept specializations are still generated by macros because those qualifiers cannot be abstracted by a concept.

**`hash` and `qualified_hash`:** `hash` (also exposed as `signature_hash`) is the ABI-style signature hash computed from the return type and named parameter types, with an extra `variadic` marker for C-style variadics; it deliberately excludes the calling convention. `qualified_hash` additionally mixes `modifie` (cv/ref/noexcept/variadic) and, for member functions whose class has a `type_tag` specialization, the class hash. Use `qualified_hash` when you need a unique function-type identity; use `hash` when you need the ABI signature identity.

**Variadic functions:** for `Ret(Args..., ...)`, `params_count` is `sizeof...(Args)` (the named parameters only) and `is_variadic` is `true`; the `SREFL_VARIADIC` bit is set in `modifie`. `Ret(...)` is treated as a variadic function with `params_count == 0`.

**Remaining limits:** calling conventions (`__stdcall`, `__fastcall`, ...) are not encoded; non-type specifiers such as `virtual`, `constexpr`, `consteval`, `inline`, `static`, `explicit`, `override` and `final` are not part of `decltype(&T::fn)` and therefore cannot be recovered by these traits. Use registration metadata or C++26 reflection for those.

**`fn_qualify` bitmask constants:**

| Constant         | Value  | Meaning                     |
| ---------------- | ------ | --------------------------- |
| `SREFL_NOTHING`  | `0x00` | No qualifiers               |
| `SREFL_NOEXCEPT` | `0x01` | `noexcept`                  |
| `SREFL_CONST`    | `0x02` | `const`                     |
| `SREFL_VOLATILE` | `0x04` | `volatile`                  |
| `SREFL_CV`       | `0x06` | `const volatile`            |
| `SREFL_LVALUE`   | `0x08` | `&` (lvalue-ref qualified)  |
| `SREFL_RVALUE`   | `0x10` | `&&` (rvalue-ref qualified) |
| `SREFL_VARIADIC` | `0x20` | C-style `...` variadic      |

```cpp
struct MyClass {
    int method(int value) const &;
};

using Traits = skl::mics::ct::fn_traits<decltype(&MyClass::method), MyClass, "method">;
static_assert(Traits::is_member);
static_assert(Traits::params_count == 1);
static_assert((Traits::modifie & skl::mics::ct::fn_qualify::SREFL_CONST) != 0);
```

### 2.6 `:traits.enumerate` — Enum Traits

**Namespace:** `skl::mics::ct`

| Symbol              | Description                                            |
| ------------------- | ------------------------------------------------------ |
| `enumeration<E>`    | Concept: `std::is_enum_v<E>`                           |
| `is_scoped_enum<E>` | `::value` is `true` for `enum class`                   |
| `is_normal_enum<E>` | `::value` is `true` for plain `enum`                   |
| `enum_type<E>`      | `type = E`, `underlying_t = std::underlying_type_t<E>` |
| `enum_traits<E>`    | `Entry`, `is_scoped`                                   |

`enum_type` and `enum_traits` are constrained by `enumeration`; naming either for a non-enum type is a constraint failure. `enum_traits<E>::Entry` is a plain `{ E value; utils::string_view name; }` record. MICS does not own a global enum-value table; build a `utils::array<Entry, N>` (or another contiguous container) where you need one.

```cpp
enum class Color : std::uint8_t { red, green };

using traits = skl::mics::ct::enum_traits<Color>;
static_assert(traits::is_scoped);
static_assert(std::is_same_v<traits::underlying_t, std::uint8_t>);
```

### 2.7 `:refl.base` — Unified Field Traits

**Namespace:** `skl::mics::ct`

| Symbol                                      | Description                                                                          |
| ------------------------------------------- | ------------------------------------------------------------------------------------ |
| `Kind`                                      | `enum`: `FreeOrStatic_Var`, `FreeOrStatic_Fn`, `NonStaticMem_Var`, `NonStaticMem_Fn` |
| `is_Kind<T>()`                              | `consteval Kind` — classify a pointer type                                           |
| `__base_field_traits<T, Kind, Class, Name>` | Unified base for all field types                                                     |

`__base_field_traits` members (union of all specializations):

- `is_member()`, `is_function()`, `is_variable()`, `is_static()`
- `is_const()`, `is_volatile()`, `is_lvalue()`, `is_rvalue()`, `is_noexcept()`, `is_variadic()`
- `params_count()` (functions only)
- `_ptr` — the actual pointer value

For `FreeOrStatic_*`, `is_static()` means "not a non-static instance member"; a free entity and a static member entity both return `true` and can only be distinguished at the registration site.

### 2.8 `:refl` — Public Reflection API

**Namespace:** `skl::mics::ct`

| Symbol                                       | Description                                                      |
| -------------------------------------------- | ---------------------------------------------------------------- |
| `NOT<F, Args...>`                            | `constexpr bool` — negate `F<Args...>::value`                    |
| `reflectable_type<T>`                        | Concept: `T` is a class or enum                                  |
| `TypeInfo<T>`                                | Constrained forward declaration; specialization is user-provided |
| `is_type_list<T>` / `is_type_list_v<T>`      | Trait: `::value` is `true` for `type_list`                       |
| `cv_combinations<T>` / `ref_combinations<T>` | Generate `type_list` of cv-qualified / ref-qualified variants    |
| `field_traits<T, Class, Name>`               | User-facing field traits (inherits `__base_field_traits`)        |
| `type_info<T>()`                             | `consteval` — returns `TypeInfo<T>{}`                            |

`TypeInfo<T>` is only a forward declaration in this package. `type_info<T>()` is usable when the program provides a matching `TypeInfo<T>` definition or specialization. Runtime dynamic descriptors are a separate type in `skl.mics.runtime` (`skl::mics::rt::TypeInfo`); the two are intentionally different and should not be mixed.

```cpp
using traits = skl::mics::ct::field_traits<decltype(&Person::name), Person, "name">;
static_assert(traits::from_TempName().size() == 4);
```

---

## 3. Registration and Reflection Entry Points on `mcpp`

The macro registration layer (`SKL_RFS_*` / `SKL_RFD_*`) is shipped as `macros/MICS.h` by the `mics.all` umbrella package. The compact table layer (`CT/Table.h`) from the older CMake/header layout remains `main`-branch only.

Use one of these paths instead:

| Path                         | Where                                                                          |
| ---------------------------- | ------------------------------------------------------------------------------ |
| Compile-time traits only     | `skl.mics.comptime` (`var_traits`, `fn_traits`, `enum_traits`, `field_traits`) |
| Runtime registry             | `skl.mics.runtime` (`TypeStorage`, `Registry`, `TypeInfo`)                     |
| Automatic C++26 registration | `skl.mics.runtime` + `macros/MICS.h`                                           |

The runtime registration path is documented in [`dynamic_api.md`](dynamic_api.md). It uses explicit `FieldAccessor`/`FnInfo` tables and `Registry::register_entry` or `Registry::register_type`.

### Optional C++26 `std::meta` backend

The optional backend lives in `packages/comptime/modules/StdReflect.cppm` and `packages/runtime/modules/AutoReflect.cppm`. It is enabled only when `SKL_MICS_USE_STD_REFLECTION` is defined: the switch is define-only, so any definition (even `=0`) turns it on and leaving it undefined turns it off. Build the affected packages with `-DSKL_MICS_USE_STD_REFLECTION` and a C++26 compiler with reflection support (GCC 16: `-std=c++26 -freflection`). The default `mcpp` package standard is C++23, so the backend stays off unless the macro is defined and the toolchain and flags are changed explicitly.

Public API (`skl::mics::ct`):

| API                                                                                  | Description                                                                       |
| ------------------------------------------------------------------------------------ | --------------------------------------------------------------------------------- |
| `field_count<T>()` / `field_at<T, I>()` / `find_field<T>(name)`                      | Descriptor table for non-static data members in declaration order                 |
| `for_each_field<T>(f)`                                                               | Visits addressable, named non-static data members; callback gets pointer and name |
| `for_each_method<T>(f)`                                                              | Visits public, non-template, non-special methods; callback gets pointer and name  |
| `enumerator_count<E>()` / `enumerator_at<E, I>()` / `find_enumerator<E>(name)`       | Descriptor table for enumerators                                                  |
| `for_each_enumerator<E>(f)`                                                          | Visits enumerators; callback gets value and name                                  |
| `base_count<T>()` / `base_at<T, I>()` / `find_base<T>(name)` / `for_each_base<T>(f)` | Direct base-class descriptors                                                     |
| `SKL_RFD_AUTO(T)` / `SKL_RFD_ENUM_AUTO(E)`                                           | Automatic dynamic registration for fields, bases, methods and enumerators         |

Current limits:

- Only direct public members are reflected; inherited, unnamed and static data members are not included. Named bit-fields are present in `field_table` but skipped by `for_each_field`.
- `for_each_method` skips variadic, deleted, pure-virtual, special and template methods.
- `SKL_RFD_AUTO` registers public non-template, non-variadic methods; overloads are separate entries. `find_method` returns the first match, so iterate `methods` or use `find_method_by_return_type` / `find_method_by_arity` when overloads matter.
- Method invokers expect one `void*` per named parameter; default arguments are not filled in automatically.
- Do not mix the macro and `std::meta` backends in one binary.
- Custom display names via annotations are deferred until compiler support is stable.

Compile-time and object-size measurements are in [`std_reflection_benchmark.md`](std_reflection_benchmark.md) and [`std_reflection_stress_comparison.md`](std_reflection_stress_comparison.md); the backend remains **undefined (off) by default**.

---

## 4. Tooling

`clangd` and `clice` need a workspace-level `compile_commands.json`. Publish a root copy with:

```bash
MCPP_COMPILE_COMMANDS=compile_commands.json mcpp build --workspace --configure-only
```

The file is generated and ignored by Git. Re-run the command after changing the toolchain, a package manifest, or the workspace layout.
