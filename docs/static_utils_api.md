# Static Reflection & Utils API Reference

This document covers the compile-time static reflection system (`CT/`) and shared utility (`Util/`).

> **Namespace mapping:** `Reflect::Static` → `skl::mics::ct` (alias `SRefl`), `Reflect::Utils` → `skl::mics::util` (alias `URefl`), `Reflect::Static::Fp` → `skl::mics::ct::fp`

---

## 1. Util (`Util/`)

### 1.1 `Hash.h` — FNV-1a Hash Functions

**Namespace:** `skl::mics::util` / `URefl`

| Symbol        | Type                 | Description                                         |
| ------------- | -------------------- | --------------------------------------------------- |
| `hash64_t`    | `uint64_t`           | 64-bit hash type alias                              |
| `hash32_t`    | `uint32_t`           | 32-bit hash type alias                              |
| `fnv1a(s, n)` | `constexpr hash64_t` | FNV-1a hash of byte buffer `s` of length `n`        |
| `cstr64(s)`   | `constexpr hash64_t` | FNV-1a hash of null-terminated C string             |
| `cstr32(s)`   | `constexpr hash32_t` | 32-bit truncated FNV-1a hash of C string            |
| `mix(a, b)`   | `constexpr hash64_t` | Hash combine: `a ^ (b + MIX + (a << 6) + (a >> 2))` |
| `version(v)`  | `constexpr hash64_t` | Alias for `cstr64(v)`, used for version strings     |

**Calling conventions:** MICS does not define or encode them. Calling conventions are ABI/loader metadata owned by ABIX (`skl::abix::cc::tag` in `SKL/ABIX/Util/AbiHash.h`). `compute_fn_hash` deliberately excludes them.

**Usage Example:**

```cpp
constexpr auto h = URefl::cstr64("MyType");           // compile-time hash
constexpr auto combined = URefl::mix(h, URefl::cstr64("::field")); // combine
```

---

### 1.2 `TypeHash.h` — Compile-time Type → Hash

**Namespace:** `skl::mics::util`

| Symbol                    | Type                 | Description                                              |
| ------------------------- | -------------------- | -------------------------------------------------------- |
| `type_hash<T>()`          | `constexpr hash64_t` | Generate unique compile-time hash for type `T`           |
| `type_tag<T>`             | struct               | User-extensible tag with `STATIC_TYPE_TAG(T, tag)` macro |
| `STATIC_TYPE_TAG(T, tag)` | macro                | Register a custom hash tag for user type `T`             |

**Built-in type tags:** `void`, `bool`, `char`, `int8_t`, `uint8_t`, `int16_t`, `uint16_t`, `int32_t`, `uint32_t`, `long`, `unsigned long`, `int64_t`, `uint64_t`, `float`, `double`, `long double`, `char8_t`, `char16_t`, `char32_t`, `wchar_t`

**Pointer/Reference derivation:**

- `T*` → `mix(cstr64("p"), type_hash<T>)`
- `T&` → `mix(cstr64("l"), type_hash<T>)`
- `T&&` → `mix(cstr64("r"), type_hash<T>)`

**Custom Type Registration:**

```cpp
struct MyStruct { int x; };
STATIC_TYPE_TAG(MyStruct, "MyStruct");
// type_hash<MyStruct>() now returns cstr64("MyStruct")
```

---

### 1.3 `Array.h` — Fixed-Size Compile-Time Array

**Namespace:** `skl::mics::util` / `URefl`

`URefl::array<T, Count>` is a minimal aggregate over a C array. It has no allocator, no bounds checking and no dependency on `std::array`; every operation is `constexpr`, so it can carry inline TypeID lists, method-signature lists and zero-based slot tables.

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

**Basic use:**

```cpp
namespace URefl = skl::mics::util;

constexpr URefl::array<int, 3> a{1, 2, 3};
static_assert(a.size() == 3);
static_assert(a[1] == 2);

// CTAD names the type from the list.
constexpr auto b = URefl::array{1, 2, 3};   // array<int, 3>
static_assert(a == b);

// The empty form is array<empty_element, 0>.
constexpr URefl::array empty{};
static_assert(empty.size() == 0);
static_assert(empty.data() != nullptr);   // one dummy slot is still allocated
```

`Count == 0` is deliberately stored as one dummy element rather than a zero-length C array: `data()` remains a valid pointer and `begin() == end()`, while `size()` stays `0`. The object is still non-empty in terms of `sizeof`.

**Building slot tables with `make_iota`:**

```cpp
struct Slots {
    uint32_t area;
    uint32_t resize;
};

// Zero-based: {0, 1}. Use this shape for InterfaceProxy slot tables.
constexpr Slots slots = URefl::make_iota<Slots, 2, 0>();
static_assert(slots.area == 0);
static_assert(slots.resize == 1);

// The default start is 1: {1, 2}.
struct OneBased {
    uint32_t first;
    uint32_t second;
};
constexpr OneBased one_based = URefl::make_iota<OneBased, 2>();
static_assert(one_based.first == 1);
static_assert(one_based.second == 2);
```

`make_iota` is aggregate initialization, not introspection: `T` must be an aggregate with `N` members initialized by the generated values, in field order. It does not validate that the field count matches at the point of declaration, so a mismatch is reported when the aggregate is instantiated.

**Explicit index sequence form:**

`make_index_sequence<T, N, Start>(std::make_index_sequence<N>{})` is the underlying operation; `make_iota` is the convenient wrapper:

```cpp
constexpr Slots offset = URefl::make_index_sequence<Slots, 2, 10>(std::make_index_sequence<2>{});
static_assert(offset.area == 10);
static_assert(offset.resize == 11);
```

**Intended uses:**

- Inline `model::TypeId` parameter lists for `method_signature`.
- Per-interface signature tables (`Traits::signatures`).
- Typed, zero-based slot tables (`Traits::Slots` plus `make_iota<Slots, N, 0>()`).
- Small fixed lookup tables in `constexpr` code.

**Constraints:**

- `T` is homogeneous; mixed element types do not deduce.
- No growth, no allocator, no bounds checking; `operator[]` is intentionally unchecked.
- `make_iota` requires an aggregate target and enough initializable fields.
- The default `Start` of `1` is historical; interfaces should pass `0` explicitly.

---

### 1.4 `vector.h` — STL-free Immutable Container

**Namespace:** `skl::mics::util`

`URefl::vector<T>` is an immutable, build-then-freeze container. It is a utility, not a replacement for `std::vector` and not an ABI carrier for runtime descriptors (use `span` for that).

| Constraint                     | Implementation                                              |
| ------------------------------ | ----------------------------------------------------------- |
| No default construction        | `vector() = delete`                                         |
| No copy                        | Copy constructor/assignment both `= delete`                 |
| Move-only                      | Move constructor/assignment (for return values)             |
| Single legal source            | Constructed via `vector_builder<T>` friend factory          |
| Immutable                      | All member functions are `const`, no mutation interface     |
| Allocation                     | Injected `alloc_policy`; default is aligned malloc/free     |
| External holding/serialization | `Util/Interop/StdVector.h`: `to_std(v)`, `make_vector(src)` |

`Util/Vector.h` is STL-free and suitable for freestanding / `-fno-exceptions` builds. `<vector>` only appears in the optional `Util/Interop/StdVector.h` header.

**Layout:** four words (`data`, `size`, `capacity`, `alloc_policy*`), 32 bytes on a 64-bit target. The policy pointer is what makes `release()` / `adopt()` safe across policy boundaries; do not transfer a `Buffer` to a different policy.

**Main API:**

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

**`vector_builder<T>`** — Mutable builder, the only legal source for constructing `vector`:

| Method                  | Description                                |
| ----------------------- | ------------------------------------------ |
| `push_back(val)`        | Append element                             |
| `emplace_back(args...)` | In-place construct element                 |
| `reserve(n)`            | Reserve capacity                           |
| `build() &&`            | Consume builder, return immutable `vector` |
| `append(ptr, count)`    | Append a contiguous range                  |

**Factory functions (interop header):**

| Function                             | Description                                    |
| ------------------------------------ | ---------------------------------------------- |
| `make_vector(const std::vector<T>&)` | Build immutable `vector` from `std::vector<T>` |
| `make_vector(std::vector<T>&&)`      | Move elements into an immutable `vector`       |

**Usage Example:**

```cpp
// Build via builder
URefl::vector_builder<int> b;
b.push_back(1);
b.push_back(2);
b.push_back(3);
URefl::vector<int> v = std::move(b).build();

// Read-only access
for (size_t i = 0; i < v.size(); ++i) {
    printf("%d\n", v[i]);
}

// Convert to std::vector for external manipulation
#include "SKL/MICS/Util/Interop/StdVector.h"
std::vector<int> sv = URefl::to_std(v);
sv.push_back(4);  // modification to std::vector does not affect original v
```

---

### 1.5 `fn_hash.h` — Function-Signature Folding Hash

**Namespace:** `skl::mics::util`

| Symbol                                     | Type                 | Description                                                                                           |
| ------------------------------------------ | -------------------- | ----------------------------------------------------------------------------------------------------- |
| `compute_fn_hash<RetHash, ArgHashes...>()` | `constexpr hash64_t` | Fold a return-type hash plus a sequence of argument-type hashes into a stable function-signature hash |

The single source of truth for folding a function signature into a hash that deliberately excludes any calling-convention encoding. MICS `skl::mics::ct::fn_traits` uses it; ABIX keeps an identical copy in `SKL/ABIX/Util/AbiHash.h` for the cross-DLL signature layer, guarded by golden tests:

- Callers pass their own compile-time type hashes as template arguments (`type_hash_v<Ret>` / `type_hash_v<Args>` for static reflection).
- It never encodes the calling convention; upper layers fold it in separately (ABIX mixes `skl::abix::cc::tag` after the call).

**Usage Example:**

```cpp
constexpr auto h = URefl::compute_fn_hash<URefl::type_hash_v<int>, URefl::type_hash_v<int>>();
```

---

## 2. Static Reflection (`ct/`)

### 2.1 `config.h` — Core Type Definitions

**Namespace:** `skl::mics::ct`

| Symbol                              | Type       | Description                                               |
| ----------------------------------- | ---------- | --------------------------------------------------------- |
| `template_depth`                    | `uint8_t`  | Alias for template recursion depth counter                |
| `template_constants`                | `uint8_t`  | Alias for template constant values                        |
| `type_list<Args...>`                | struct     | Heterogeneous type list, `count = sizeof...(Args)`        |
| `empty_list`                        | type alias | `type_list<>`                                             |
| `is_type_list_of<T>`                | trait      | `::value` is `true` if `T` is a `type_list<...>`          |
| `is_virtual_base_of<Base, Derived>` | trait      | Detects virtual base class relationships                  |
| `MAX_TEMPLATE_DEPTH`                | macro      | Default: `std::numeric_limits<template_depth>::max()`     |
| `MAX_TEMPLATE_CONSTANTS`            | macro      | Default: `std::numeric_limits<template_constants>::max()` |

---

### 2.2 `template_string.h` — Non-Type Template String

**Namespace:** `skl::mics::ct`

Compile-time string as a non-type template parameter (C++20 `__cpp_nontype_template_args`).

| Macro                                    | Description                                |
| ---------------------------------------- | ------------------------------------------ |
| `SKL_DEFAULT_TEMPLATE_STRING(name, str)` | Declare with default value                 |
| `SKL_NORMAL_TEMPLATE_STRING(name)`       | Declare without default                    |
| `SKL_MAKE_TEMPLATE_STRING(str)`          | Pass string literal as template argument   |
| `SKL_TEMPLATE_STRING_SUPPORTED`          | `1` if compiler supports it, `0` otherwise |

**Fallback:** When `SKL_TEMPLATE_STRING_SUPPORTED == 0`, uses `const char*` with `nullptr` default.

```cpp
template<SKL_NORMAL_TEMPLATE_STRING(Name)>
struct my_trait {
    static constexpr auto name = NameAccessor<Name>();
};
// Usage: my_trait<SKL_MAKE_TEMPLATE_STRING("hello")>
```

---

### 2.3 `fp.h` / `base_fp.h` — Type List Functional Programming

**Namespace:** `skl::mics::ct::fp`

A compile-time functional programming library operating on `type_list<...>`.

#### Element Access

| Operation      | Signature                | Description              |
| -------------- | ------------------------ | ------------------------ |
| `nth<List, N>` | `using = type`           | N-th element (0-indexed) |
| `head<List>`   | `using = type`           | First element            |
| `tail<List>`   | `using = type`           | Last element             |
| `other<List>`  | `using = type_list<...>` | All but first element    |

#### Modification

| Operation              | Signature                       | Description                     |
| ---------------------- | ------------------------------- | ------------------------------- |
| `push_front<List, T>`  | `using = type_list<T, Args...>` | Prepend `T`                     |
| `push_back<List, T>`   | `using = type_list<Args..., T>` | Append `T`                      |
| `pop_front<List>`      | `using = type_list<...>`        | Remove first element            |
| `pop_back<List>`       | `using = type_list<...>`        | Remove last element             |
| `concat<Lists...>`     | `using = type_list<...>`        | Concatenate multiple lists      |
| `remove<List, Target>` | `using = type_list<...>`        | Remove all `Target` occurrences |

#### Query & Statistics

| Operation                  | Signature                      | Description                             |
| -------------------------- | ------------------------------ | --------------------------------------- |
| `size<List>`               | `constexpr template_constants` | Element count                           |
| `count<List, F>`           | `constexpr template_constants` | Count elements satisfying `F<T>::value` |
| `find_index<List, Target>` | `constexpr signed`             | Index of `Target`, `-1` if not found    |

#### Higher-Order

| Operation                   | Signature                | Description                                   |
| --------------------------- | ------------------------ | --------------------------------------------- |
| `map<List, F, T>`           | `using = type_list<...>` | Replace elements where `F<T>::value` with `T` |
| `transform<F, List>`        | `using = type_list<...>` | Apply `F<T>::type` to each element            |
| `flat_map<F, List>`         | `using = type_list<...>` | Apply `F<T>::type` and flatten                |
| `filter<List, F>`           | `using = type_list<...>` | Keep elements where `F<T>::value`             |
| `filter_args<List, F, Arg>` | `using = type_list<...>` | Filter with additional argument               |
| `fold<List, Init, Func>`    | `using = type`           | Left-fold with `Func<Acc, T>::type`           |
| `unique<List>`              | `using = type_list<...>` | Deduplicate, keep first occurrence            |

**Usage Example:**

```cpp
using List = type_list<int, char, double, int>;
using Filtered = fp::filter<List, std::is_integral>;    // type_list<int, char, int>
using Unique = fp::unique<Filtered>;                      // type_list<int, char>
constexpr auto n = fp::size<Unique>;                      // 2
```

---

### 2.4 `var_traits.h` — Variable / Field Traits

**Namespace:** `skl::mics::ct`

| Symbol                         | Description                                                             |
| ------------------------------ | ----------------------------------------------------------------------- |
| `var_type<T>`                  | Base: `type = T`, `var_ptr = T*`                                        |
| `var_type<T Class::*>`         | Member pointer: `m_var_ptr = T Class::*`, `class_t = Class`, `type = T` |
| `__base_var_traits<T, Name>`   | `name`, `is_const()`, `is_volatile()`, `is_const_v`, `is_volatile_v`    |
| `var_traits<T, Name>`          | Free/static variable: `is_member = false`                               |
| `var_traits<T Class::*, Name>` | Member variable: `is_member = false` (pointer stored as value)          |

---

### 2.5 `fn_traits.h` — Function / Method Traits

**Namespace:** `skl::mics::ct`

| Symbol                                     | Description                                                                                        |
| ------------------------------------------ | -------------------------------------------------------------------------------------------------- |
| `fn_type<Signature>`                       | Extracts `ret_t`, `class_t`, `args_t` (as `std::tuple`), `is_variadic`                             |
| `__base_fn_traits<Signature, Class, Name>` | `name`, `is_member`, `is_static`, `params_count`, `hash`, `is_variadic`                            |
| `fn_traits<Signature, Class, Name>`        | Full traits with `fn_ptr`/`m_fn_ptr`, `modifie`, `signature_hash`, `qualified_hash`, `is_variadic` |

**`hash` and `qualified_hash`:** `hash` (also exposed as `signature_hash`) is the ABI-style signature hash computed from the return type and named parameter types, with an extra `variadic` marker for C-style variadics; it deliberately excludes the calling convention. `qualified_hash` additionally mixes `modifie` (cv/ref/noexcept/variadic) and, for member functions whose class is registered with `STATIC_TYPE_TAG`, the class hash. Use `qualified_hash` when you need a unique function-type identity; use `hash` when you need the ABI signature identity.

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

**Macro helpers:**

- `SREFL_FNT_HELP(fn, ...)` — Resolves member function pointer type with optional class context

**Usage Example:**

```cpp
using Traits = fn_traits<decltype(&MyClass::method), MyClass, SKL_MAKE_TEMPLATE_STRING("method")>;
static_assert(Traits::is_member);
static_assert(Traits::params_count == 2);
constexpr auto h = Traits::hash;             // ABI signature hash
constexpr auto t = Traits::qualified_hash;   // unique function-type identity
```

---

### 2.6 `enum_traits.h` — Enum Traits

**Namespace:** `skl::mics::ct`

| Symbol              | Description                                             |
| ------------------- | ------------------------------------------------------- |
| `is_scoped_enum<E>` | `::value` is `true` for `enum class`                    |
| `is_normal_enum<E>` | `::value` is `true` for plain `enum`                    |
| `enum_type<E>`      | `type = E`, `underlying_t = std::underlying_type_t<E>`  |
| `enum_traits<E>`    | `list` (static `std::map<E, string_view>`), `is_scoped` |

**Usage Example:**

```cpp
enum class Color { Red, Green, Blue };
// Register enum values:
enum_traits<Color>::list = {
    {Color::Red, "Red"},
    {Color::Green, "Green"},
    {Color::Blue, "Blue"}
};
static_assert(enum_traits<Color>::is_scoped);
```

---

### 2.7 `base_reflect.h` — Unified Field Traits

**Namespace:** `skl::mics::ct`

| Symbol                                      | Description                                                                          |
| ------------------------------------------- | ------------------------------------------------------------------------------------ |
| `Kind`                                      | `enum`: `FreeOrStatic_Var`, `FreeOrStatic_Fn`, `NonStaticMem_Var`, `NonStaticMem_Fn` |
| `is_Kind<T>()`                              | `consteval Kind` — classify a pointer type                                           |
| `__base_field_traits<T, Kind, Class, Name>` | Unified base for all field types                                                     |

**`__base_field_traits` members (union of all specializations):**

- `is_member()`, `is_function()`, `is_variable()`, `is_static()`
- `is_const()`, `is_volatile()`, `is_lvalue()`, `is_rvalue()`, `is_noexcept()`, `is_variadic()`
- `params_count()` (functions only)
- `_ptr` — the actual pointer value

Every branch now exposes the same query set. For `FreeOrStatic_*`, `is_static()` means "not a non-static instance member"; a free entity and a static member entity both return `true` and can only be distinguished at the registration site.

---

### 2.8 `reflect.h` — Public API

**Namespace:** `skl::mics::ct`

| Symbol                                       | Description                                                         |
| -------------------------------------------- | ------------------------------------------------------------------- |
| `NOT<F, Args...>`                            | `constexpr bool` — negate `F<Args...>::value`                       |
| `TypeInfo<T>`                                | Primary template (specialized for each registered type)             |
| `is_type_list<T>`                            | Trait: `::value` is `true` for `type_list`                          |
| `cv_combinations<T>` / `ref_combinations<T>` | Generate `type_list` of cv-qualified / ref-qualified variants       |
| `strip_prefix(name, prefix)`                 | Remove prefix from `string_view` (fallback when no template string) |
| `field_traits<T, Class, Name>`               | User-facing field traits (inherits `__base_field_traits`)           |
| `type_info<T>()`                             | `consteval` — returns `TypeInfo<T>{}`                               |

**`field_traits` members:**

- `getName()` — runtime name access
- `from_TempName()` — `consteval` name from template parameter
- `_ptr` — the actual pointer to the field/method

**Usage Example:**

```cpp
constexpr auto ft = field_traits<decltype(&Person::name), Person, SKL_MAKE_TEMPLATE_STRING("name")>{&Person::name};
auto name = ft.getName();                       // "name"
auto tmp = ft.from_TempName();                  // "name" (compile-time)

constexpr auto info = type_info<Person>();
// SRefl::TypeInfo<Person> exposes named Registry::_member entries;
// .fields / .methods / .bases belong to DRefl::TypeInfo (runtime descriptor).
```

---

## 3. Registration Macros (Static)

### Simplified Macros (Recommended)

| Macro                      | Description                                   |
| -------------------------- | --------------------------------------------- |
| `RFS_CLASS(ClassName)`     | Begin object registration, declares `class_t` |
| `SKL_RFS_PROPERTY(member)` | Register a member (auto-register by default)  |
| `RFS_CLASS_END()`          | End registration block                        |

### Legacy Macros (Backward Compatible)

| Macro                                                  | Description                                                |
| ------------------------------------------------------ | ---------------------------------------------------------- |
| `SKL_RFS_OBJ_BEGIN(ClassName)`                         | Begin object registration, declares `class_t`              |
| `RFS_OBJ_MEM(member)`                                  | Register a member (auto-register by default)               |
| `RFS_OBJ_REG(member)`                                  | Explicitly register a member                               |
| `RFS_OBJ_REG_TEM(member)`                              | Template-based explicit registration                       |
| `SKL_RFS_OBJ_END()`                                    | End registration block                                     |
| `ENABLE_REFLECT_SKIP`                                  | Define to disable auto-registration via `RFS_OBJ_MEM`      |
| `REFLECT_DEFAULT_REGISTER` / `RELECT_DEFAULT_REGISTER` | Restore default registration in `ENABLE_REFLECT_SKIP` mode |

### Free / Static Entities (Static Reflection)

| Macro                         | Description                                                                                       |
| ----------------------------- | ------------------------------------------------------------------------------------------------- |
| `SKL_RFS_NOR_VAR(VAR)`        | Register a free/static variable; for static reflection the variable must be a constant expression |
| `SKL_RFS_NOR_FN(FN)`          | Register a free/static function; the name is derived from `FN`                                    |
| `SKL_RFS_OVR_FN(FN, FN_TYPE)` | Explicitly provide a function type, function pointer, or member function pointer (for overloads)  |

`SKL_RFS_OVR_FN` normalizes function pointers to function types through `normalize_fn_t` and recovers the owning class from member function pointers through `fn_class_t`, so `void(*)(int)`, `void(int)` and `int (S::*)(int)` are all accepted.

### Mapping

| Simplified            | Legacy Equivalent      |
| --------------------- | ---------------------- |
| `RFS_CLASS(T)`        | `SKL_RFS_OBJ_BEGIN(T)` |
| `SKL_RFS_PROPERTY(m)` | `RFS_OBJ_MEM(m)`       |
| `RFS_CLASS_END()`     | `SKL_RFS_OBJ_END()`    |

---

## 4. User Aliases

Defined in `mics.h` (root):

```cpp
namespace SRefl = ::skl::mics::ct;     // Compile-time static reflection
namespace DRefl = ::skl::mics::rt;     // Runtime dynamic reflection
namespace URefl = ::skl::mics::util;   // ABI-stable utility container
```

These provide convenient shorthand:

- `SRefl::type_info<T>()` — static reflection entry
- `DRefl::Registry::instance()` — dynamic reflection entry
- `URefl::vector<T>` — STL-free immutable container
- `URefl::string_view` — lightweight string view

---

## 5. Optional C++26 `std::meta` Backend

The macro backend remains the default and keeps the C++17 baseline. Enable the std backend with:

```bash
cmake -S . -B build -DMICS_STD_REFLECTION=ON
```

GCC 16 requires `-std=c++26 -freflection`. CMake probes `<meta>`, `^^T` and `std::meta::members_of`; if the probe fails, it falls back to the macro backend.

Public API (`skl::mics::ct`):

| API                                                                                  | Description                                                                       |
| ------------------------------------------------------------------------------------ | --------------------------------------------------------------------------------- |
| `field_count<T>()` / `field_at<T, I>()` / `find_field<T>(name)`                      | Descriptor table for non-static data members in declaration order                 |
| `for_each_field<T>(f)`                                                               | Visits addressable, named non-static data members; callback gets pointer and name |
| `enumerator_count<E>()` / `enumerator_at<E, I>()` / `find_enumerator<E>()`           | Descriptor table for enumerators                                                  |
| `for_each_enumerator<E>(f)`                                                          | Visits enumerators; callback gets value and name                                  |
| `base_count<T>()` / `base_at<T, I>()` / `find_base<T>(name)` / `for_each_base<T>(f)` | Direct base-class descriptors                                                     |
| `SKL_RFD_AUTO(T)` / `SKL_RFD_ENUM_AUTO(E)`                                           | Automatic dynamic registration for fields, bases and methods                      |

Current limits:

- Named `SRefl::TypeInfo<T>::Registry::_x` access still requires `SKL_RFS_*` macros.
- Only direct public members are reflected; inherited, unnamed and static data members are not included. Named bit-fields are present in `field_table` but skipped by `for_each_field`.
- `for_each_field` skips bit-fields and unnamed members; `field_table` includes named bit-fields but not unnamed members.
- Public-only by default; private/protected access needs an unchecked policy (not exposed yet).
- `SKL_RFD_AUTO` registers public non-template, non-variadic methods; variadic, deleted, pure-virtual and special members are skipped. Overloads are separate entries; `find_method` returns the first, so iterate `methods` when overloads matter.
- Method invokers expect the caller to provide one `void*` per named parameter; default arguments are not filled in automatically.
- Do not mix the macro and `std::meta` backends in one binary: registration tables and ODR may diverge.
- Custom display names via annotations are deferred: GCC 16.2 reports a correct `annotations_of(...).size()`, but iterating the returned vector inside a `consteval` function is unreliable; enable them once the compiler implementation is stable.

Compile-time and object-size measurements are in [`std_reflection_benchmark.md`](std_reflection_benchmark.md); the backend remains **OFF by default**.

For overloaded methods, use `find_method_by_return_type(type, name, id)` or `find_method_by_arity(type, name, count)` from `RT/AutoReflect.h`; `find_method` itself returns the first name match.

---

## 6. Compact Macro Tables (C++17/20)

`CT/Table.h` provides a cheaper traversal-oriented alternative to the named `Registry::_field` API. A table is a homogeneous `util::array` of `{name, member pointer}` or `{name, function pointer}` entries; it does not materialize a distinct `field_traits` type or a named static object per field.

```cpp
struct Point { int x; int y; };

SKL_RFS_TABLE_BEGIN(point_ints)
SKL_RFS_TABLE_FIELD(Point, x)
SKL_RFS_TABLE_FIELD(Point, y)
SKL_RFS_TABLE_END()

SKL_RFS_METHOD_TABLE_BEGIN(point_methods)
SKL_RFS_METHOD(Point, length_squared)
SKL_RFS_METHOD_TABLE_END()
```

Macros:

| Macro                                                                                                                                       | Description              |
| ------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------ |
| `SKL_RFS_TABLE_BEGIN(NAME)` / `SKL_RFS_TABLE_FIELD(TYPE, MEM)` / `SKL_RFS_TABLE_END()`                                                      | Homogeneous field table  |
| `SKL_RFS_METHOD_TABLE_BEGIN(NAME)` / `SKL_RFS_METHOD(TYPE, MEM)` / `SKL_RFS_METHOD_OVR(TYPE, MEM, PTR_TYPE)` / `SKL_RFS_METHOD_TABLE_END()` | Homogeneous method table |
| `for_each_table_field(table, f)` / `for_each_table_method(table, f)`                                                                        | Traversal helpers        |

Limits:

- Fields of different types need separate tables; methods of different signatures need separate tables.
- Only non-static data members can be addressed; static data members and bit-fields are not supported.
- Overloaded methods use `SKL_RFS_METHOD_OVR` with the selected pointer type.
- This API does not replace `Registry::_field`; it is intended for bulk validation, serialization and tooling.

### Rich static descriptors

| Descriptor              | Fields                                                                                         |
| ----------------------- | ---------------------------------------------------------------------------------------------- |
| `field_descriptor`      | `name`, `offset`, `size`, `alignment`, `visibility`, `is_bit_field`, `bit_offset`, `bit_width` |
| `enumerator_descriptor` | `name`, `value`                                                                                |
| `base_descriptor`       | `name`, `offset`, `size`, `alignment`                                                          |

`field_table` includes named public bit-fields with their bit offset/width; `for_each_field` skips them because `&[:member:]` is not available. Descriptor sizes and alignments come from `std::meta::size_of` / `alignment_of`.
