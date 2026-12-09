# Dynamic Reflection API Reference

This document describes the runtime dynamic reflection package on the `mcpp` branch: `packages/runtime` (module `skl.mics.runtime`). Import the top-level module; the partitions are implementation details.

```cpp
import skl.mics.runtime;
```

The runtime package depends on `skl.mics.comptime` and `skl.mics.utils`. It uses the compile-time function traits for method metadata and the utility containers for borrowed string/span views.

---

## Module Layout

| Partition                 | Contents                                                           |
| ------------------------- | ------------------------------------------------------------------ |
| `skl.mics.runtime:config` | `TypeId`, `FieldId`, `MethodId`, `Kind`, `FieldKind`, `Visibility` |
| `:type.hash`              | `type_hash128<T>()` → 128-bit `TypeId`                             |
| `:info.field`             | `FieldInfo`, `FieldAccessor`                                       |
| `:info.function`          | `ParamInfo`, `FnInfo`, `MethodInvoker`                             |
| `:info.enumerate`         | `EnumEntry`, `EnumInfo`                                            |
| `:info.type`              | `BaseInfo`, `TypeInfo`                                             |
| `:type.storage`           | `TypeStorage` (explicit owner for runtime-built tables)            |
| `:registry`               | `Registry` (singleton type registry)                               |
| `:any`                    | `Any` (type-erased value container)                                |
| `:reflect`                | `type_id_of<T>()` and field-accessor helpers                       |
| `:reflect.auto_`          | Optional C++26 `std::meta` registration                            |

---

## Architecture Overview

```mermaid
flowchart TD
    M["import skl.mics.runtime"] --> CFG[":config"]
    M --> IF[":info.field"]
    M --> IFn[":info.function"]
    M --> IE[":info.enumerate"]
    M --> IT[":info.type"]
    M --> TS[":type.storage"]
    M --> RG[":registry"]
    M --> AN[":any"]
    M --> RF[":reflect"]
    M --> RA[":reflect.auto_ (optional C++26)"]

    IF --> IT
    IFn --> IT
    IE --> IT
    TS --> IT
    RG --> IT
    RA --> RG
```

---

## Borrowed Tables, `TypeStorage` and `as_span`

`TypeInfo`, `EnumInfo` and `FnInfo` own no storage. Each table is a `skl::mics::utils::span<const T>`: two words, read-only, trivially copyable, and directly expressible as an `abix_span`-style descriptor. This keeps `TypeInfo` constexpr and keeps static registration free of heap allocation.

The owner must be explicit:

```cpp
skl::mics::rt::TypeStorage storage;                 // owns every backing array
auto fields = storage.own(skl::mics::utils::as_span(field_vector));
storage.view() = skl::mics::rt::TypeInfo{"T", id, skl::mics::rt::Kind::Struct, sizeof(T),
                                         {}, fields, {}, nullptr};
storage.freeze();                                   // reject further growth
skl::mics::rt::Registry::instance().register_type(storage.view());
```

`TypeStorage` can also use an arena (`from_arena`) or an injected `alloc_policy` (`from_policy`). Keep it alive for as long as the registry can return the descriptor; in a plugin, bind it to the module instance and unregister before unload.

`as_span` is structural, not a container alias: `std::vector`, `std::array`, ETL/EASTL vectors, a C array and `skl::mics::utils::vector` all work through `data()`/`size()`. `std::deque` does not compile, and passing a temporary range is rejected by a deleted overload. See the static API document for the `span_source` concept.

## 1. `:config` — Core Type Definitions

**Namespace:** `skl::mics::rt`

### Type Aliases

| Symbol            | Type                          | Description                     |
| ----------------- | ----------------------------- | ------------------------------- |
| `TypeId`          | struct `{ uint64_t lo, hi; }` | Canonical 128-bit type identity |
| `FieldId`         | `uint32_t`                    | Field identifier                |
| `MethodId`        | `uint32_t`                    | Method identifier               |
| `INVALID_TYPE_ID` | `constexpr TypeId`            | Zero-valued sentinel            |

`TypeId` is deliberately two words. Do not truncate it to a single 64-bit hash when crossing the runtime/ABIX metadata boundary. `type_hash128<T>()` keeps the low word stable with the established `type_hash<T>()` and derives the high word from a second domain.

### Enumerations

**`Kind`** — type classification:

| Value       | Description        |
| ----------- | ------------------ |
| `Class`     | `class` type       |
| `Struct`    | `struct` type      |
| `Enum`      | Enumeration type   |
| `Primitive` | Built-in primitive |
| `Pointer`   | Pointer type       |
| `Reference` | Reference type     |

**`FieldKind`** — field/method classification:

| Value       | Description                |
| ----------- | -------------------------- |
| `MemberVar` | Non-static member variable |
| `StaticVar` | Static member variable     |
| `MemberFn`  | Non-static member function |
| `StaticFn`  | Static member function     |

**`Visibility`** — access level:

| Value       | Description      |
| ----------- | ---------------- |
| `Public`    | Public access    |
| `Protected` | Protected access |
| `Private`   | Private access   |

## 2. `:info.field` — Field Descriptors and Accessors

**Namespace:** `skl::mics::rt`

### `FieldInfo`

| Member         | Type          | Description                                         |
| -------------- | ------------- | --------------------------------------------------- |
| `name`         | `const char*` | Field name                                          |
| `type_id`      | `TypeId`      | Field type identity                                 |
| `offset`       | `uint32_t`    | Byte offset from the object start                   |
| `kind`         | `FieldKind`   | Member/static variable or function                  |
| `visibility`   | `Visibility`  | Access level                                        |
| `size`         | `uint32_t`    | Field size in bytes (rich descriptor)               |
| `alignment`    | `uint32_t`    | Field alignment (rich descriptor)                   |
| `bit_offset`   | `uint32_t`    | Bit offset (rich descriptor)                        |
| `bit_width`    | `uint32_t`    | Bit width (rich descriptor)                         |
| `is_bit_field` | `bool`        | Whether the member is a bit-field (rich descriptor) |

`is_function()`, `is_variable()` and `is_static()` classify the entry.

### `FieldAccessor`

```cpp
using FieldGetter = void *(*)(void *obj);
using FieldSetter = void (*)(void *obj, void *value);

struct FieldAccessor {
    FieldInfo info;
    FieldGetter getter;
    FieldSetter setter;
};
```

The getter returns a pointer to the member inside `obj`; the setter writes through a pointer to the new value. Array members are copied with `memcpy` by the provided setter helper.

## 3. `:info.function` — Method Descriptors and Invokers

**Namespace:** `skl::mics::rt`

### `ParamInfo`

| Member    | Type          | Description       |
| --------- | ------------- | ----------------- |
| `name`    | `const char*` | Parameter name    |
| `type_id` | `TypeId`      | Parameter type id |

### `FnInfo`

| Member           | Type                           | Description                      |
| ---------------- | ------------------------------ | -------------------------------- |
| `name`           | `const char*`                  | Function name                    |
| `return_type_id` | `TypeId`                       | Return type identity             |
| `params`         | `utils::span<const ParamInfo>` | Borrowed parameter table         |
| `invoker`        | `MethodInvoker`                | Type-erased invocation function  |
| `visibility`     | `Visibility`                   | Access level                     |
| `is_const`       | `bool`                         | Const-qualified member function  |
| `is_static`      | `bool`                         | Free or static function          |
| `is_virtual`     | `bool`                         | Virtual method (rich descriptor) |
| `is_noexcept`    | `bool`                         | `noexcept`                       |
| `is_variadic`    | `bool`                         | C-style variadic function        |
| `qualifiers`     | `uint8_t`                      | `fn_qualify` bitmask             |
| `qualified_hash` | `uint64_t`                     | Full function-type identity      |

### `MethodInvoker`

```cpp
using MethodInvoker = void (*)(void *obj, void **args, void *result);
```

`obj` is the receiver for a member function and ignored for a free/static function. `args` holds one `void*` per named parameter, in declaration order. `result` points to storage for the return value, or is null when the caller does not need it. The caller owns every pointed-to value; the invoker never allocates.

## 4. `:info.enumerate` — Enum Descriptors

**Namespace:** `skl::mics::rt`

### `EnumEntry`

| Member  | Type                 | Description      |
| ------- | -------------------- | ---------------- |
| `value` | `int64_t`            | Enumerator value |
| `name`  | `utils::string_view` | Enumerator name  |

### `EnumInfo`

| Member               | Type                           | Description                      |
| -------------------- | ------------------------------ | -------------------------------- |
| `name`               | `const char*`                  | Enum type name                   |
| `type_id`            | `TypeId`                       | Enum type identity               |
| `underlying_type_id` | `TypeId`                       | Underlying integer type identity |
| `entries`            | `utils::span<const EnumEntry>` | Borrowed enumerator table        |
| `is_scoped`          | `bool`                         | Whether the enum is scoped       |

`find_name(value)` returns the matching enumerator name or `nullptr`; `find_value(name, out)` returns `true` and writes the value when the name exists.

## 5. `:info.type` — Type Descriptors

**Namespace:** `skl::mics::rt`

### `BaseInfo`

| Member      | Type          | Description                       |
| ----------- | ------------- | --------------------------------- |
| `type_id`   | `TypeId`      | Base type identity                |
| `name`      | `const char*` | Base type name                    |
| `offset`    | `int32_t`     | Byte offset in the derived object |
| `size`      | `uint32_t`    | Base size in bytes                |
| `alignment` | `uint32_t`    | Base alignment                    |

### `TypeInfo`

| Member      | Type                               | Description              |
| ----------- | ---------------------------------- | ------------------------ |
| `name`      | `const char*`                      | Type name                |
| `type_id`   | `TypeId`                           | Type identity            |
| `kind`      | `Kind`                             | Type classification      |
| `size`      | `size_t`                           | Object size              |
| `bases`     | `utils::span<const BaseInfo>`      | Borrowed base table      |
| `fields`    | `utils::span<const FieldAccessor>` | Borrowed field table     |
| `methods`   | `utils::span<const FnInfo>`        | Borrowed method table    |
| `enum_info` | `const EnumInfo*`                  | Optional enum descriptor |

Lookup helpers:

- `find_field(name)` returns the first `FieldAccessor` with a matching name.
- `find_method(name)` returns the first `FnInfo` with a matching name.
- `has_base(id)` checks the base table by `TypeId`.

`TypeInfo` owns nothing, is trivially copyable and can be built in a constant expression. The producer owns every table it points at.

## 6. `:any` — Type-Erased Value Container

**Namespace:** `skl::mics::rt`

`Any` is a lightweight type-erased value container similar to `std::any`, optimized for reflection use cases.

### Design

- **SBO (Small Buffer Optimization):** trivially copyable values up to 16 bytes are stored inline in a union buffer, avoiding heap allocation.
- **Larger objects:** allocated on the heap with a function-pointer-based `Handler` (clone/destroy).
- **Type safety:** `type_id()` returns the 128-bit `TypeId` of the contained type.
- **Construction constraint:** the forwarding constructor is disabled for `Any` itself: `requires (!std::same_as<std::decay_t<T>, Any>)`.

### API

| Method                | Returns    | Description                                       |
| --------------------- | ---------- | ------------------------------------------------- |
| `Any()`               | —          | Default constructor, empty                        |
| `Any(T&& value)`      | —          | Construct from a value; disabled for `Any` itself |
| `Any(const Any&)`     | —          | Copy constructor (deep copy via clone handler)    |
| `Any(Any&&)`          | —          | Move constructor (steals buffer)                  |
| `operator=(Any)`      | `Any&`     | Copy-and-swap assignment                          |
| `swap(Any&)`          | `void`     | Swap contents                                     |
| `type_id()`           | `TypeId`   | 128-bit type identity of the contained value      |
| `has_value()`         | `bool`     | Whether the `Any` contains a value                |
| `operator bool()`     | `bool`     | Same as `has_value()`                             |
| `raw_ptr()`           | `void*`    | Raw pointer to the contained value                |
| `try_cast<T>()`       | `T*`       | Cast to `T*` if type matches, `nullptr` otherwise |
| `try_cast<T>() const` | `const T*` | Const version                                     |
| `type_id_of<T>()`     | `TypeId`   | Static helper: `type_hash128<T>()`                |

```cpp
skl::mics::rt::Any a = 42;                 // int, SBO inline
skl::mics::rt::Any b = std::string("hello"); // string, heap allocated

int *p = a.try_cast<int>();                // succeeds, *p == 42
float *q = a.try_cast<float>();            // fails, q == nullptr

auto tid = a.type_id();
```

## 7. `:type.storage` — Explicit Table Owner

**Namespace:** `skl::mics::rt`

`TypeStorage` owns the backing arrays a `TypeInfo` points at. It supports three allocation paths:

| Factory / method           | Description                                                     |
| -------------------------- | --------------------------------------------------------------- |
| `TypeStorage(policy)`      | Allocate through an injected `utils::alloc_policy`              |
| `from_policy(policy)`      | Same as the constructor                                         |
| `from_arena(arena)`        | Allocate from a caller-owned `Arena { buffer, capacity, used }` |
| `own(span<const T>)`       | Copy a contiguous range into storage; returns a borrowed span   |
| `adopt(T*, count, policy)` | Take ownership of an existing allocation                        |
| `freeze()`                 | Reject further `own`/`adopt` calls                              |
| `frozen()` / `valid()`     | State queries                                                   |
| `view()`                   | Borrowed `TypeInfo` descriptor (const and mutable overloads)    |
| `reset()`                  | Free every owned block and clear the descriptor                 |

Only trivially copyable descriptors may be owned. The block table has a fixed capacity (`MAX_BLOCKS == 8`); a failed allocation or a frozen storage marks the operation unsuccessful and leaves `valid()` as the health signal. The returned span/descriptor borrows this storage and is valid until `reset()`, move assignment, destruction, or (for arena storage) the arena is reused.

## 8. `:registry` — Global Type Registry

**Namespace:** `skl::mics::rt`

`Registry` is a singleton that collects `TypeInfo` descriptors. It keeps two intrusive lists:

- **Static entries:** `Registry::Entry` nodes embedded in static registration blocks. `register_entry` links them without allocation, and the descriptor has a stable address for the image lifetime.
- **Dynamic entries:** `register_type` allocates one `Entry` node through `default_alloc_policy()`; `unregister` releases it.

### API

| Method                  | Returns           | Description                                                       |
| ----------------------- | ----------------- | ----------------------------------------------------------------- |
| `instance()`            | `Registry&`       | Get the singleton instance                                        |
| `register_entry(entry)` | `void`            | Link a static `Registry::Entry` (no allocation)                   |
| `register_type(info)`   | `void`            | Copy a runtime `TypeInfo` by value (no-op if duplicate `type_id`) |
| `register_callback(cb)` | `void`            | Store and immediately invoke a registration callback              |
| `invoke_callbacks()`    | `void`            | Replay all stored callbacks                                       |
| `find_by_id(id)`        | `const TypeInfo*` | Lookup by 128-bit `TypeId`                                        |
| `find_by_name(name)`    | `const TypeInfo*` | Lookup by type name string                                        |
| `type_count()`          | `size_t`          | Number of registered types                                        |
| `type_at(index)`        | `const TypeInfo*` | Get a type by index, `nullptr` if out of bounds                   |
| `for_each(fn)`          | `void`            | Iterate all registered types with callback `fn(const TypeInfo*)`  |
| `unregister(id)`        | `bool`            | Remove one type before a plugin image unloads                     |
| `clear()`               | `void`            | Unlink every static entry and free every dynamic entry            |

`register_callback` stores at most a compile-time limit (the `SKL_MICS_RT_MAX_CALLBACKS` definition in `:registry`, default 32) callbacks; the callback is always invoked once even when the stored list is full. Registration is not thread-safe; perform it during static initialization or a single-threaded setup phase.

```cpp
auto &registry = skl::mics::rt::Registry::instance();

if (auto *type = registry.find_by_name("Player")) {
    // ...
}

registry.for_each([](const skl::mics::rt::TypeInfo *type) {
    printf("registered: %s\n", type->name);
});
```

## 9. `:reflect` — Identity and Accessor Helpers

**Namespace:** `skl::mics::rt` (helpers in `skl::mics::rt::detail`)

```cpp
template<typename T>
constexpr TypeId type_id_of() noexcept;
```

Returns `skl::mics::utils::type_hash128<T>()`. For class, union and enum types, `type_tag<T>` must have a user-provided specialization first (see the static API document; the `STATIC_TYPE_TAG` macro is internal to the utils module unit and is not visible to importers).

The `detail` namespace provides:

| Helper                         | Description                                                    |
| ------------------------------ | -------------------------------------------------------------- |
| `member_type<T Class::*>`      | Extracts `type` and `class_type` from a member pointer         |
| `make_field_getter<auto mp>()` | Creates a `FieldGetter` from a member pointer                  |
| `make_field_setter<auto mp>()` | Creates a `FieldSetter`; array members are copied via `memcpy` |

These helpers are used by generated registration code and by the optional C++26 backend.

## 10. `:reflect.auto_` — Optional C++26 `std::meta` Registration

**Namespace:** `skl::mics::ct` (the registration entry points live in `skl::mics::ct` and fill `skl::mics::rt` descriptors)

This partition only contains registration code when `SKL_MICS_USE_STD_REFLECTION` is defined. The switch is define-only: any definition enables the C++26 path, even `-DSKL_MICS_USE_STD_REFLECTION=0`; leave the macro undefined to disable it. It requires a C++26 compiler with reflection support (GCC 16: `-std=c++26 -freflection`). The default `mcpp` build is C++23, so the partition is empty unless the macro is defined explicitly.

Public entry points:

| API                                                            | Description                                                 |
| -------------------------------------------------------------- | ----------------------------------------------------------- |
| `register_reflected_class<T>(name)`                            | Build field, base and method tables for `T` and register it |
| `register_reflected_enum<E>(name)`                             | Build an enumerator table for `E` and register it           |
| `find_method_by_return_type(const TypeInfo&, name, return_id)` | Disambiguate overloads by return type                       |
| `find_method_by_arity(const TypeInfo&, name, arity)`           | Disambiguate overloads by named-parameter count             |
| `SKL_RFD_AUTO(ClassName)`                                      | Macro in `macros/MICS.h`                                    |
| `SKL_RFD_ENUM_AUTO(EnumName)`                                  | Macro in `macros/MICS.h`                                    |

`SKL_RFD_AUTO(Player)` generates a static initializer that calls `register_reflected_class<Player>("Player")`. `SKL_RFD_ENUM_AUTO(Color)` does the same for `register_reflected_enum<Color>("Color")`. Registration remains allocation-free for the descriptor tables: the arrays have static storage and `Registry::register_entry` never allocates.

Current limits:

- Public, non-static data members only; inherited, unnamed and static data members are not included.
- Bit-fields and unnamed members are skipped; named bit-fields appear only in the static descriptor table.
- Public, non-template, non-variadic, non-deleted, non-pure-virtual, non-special methods only.
- Overloads are separate entries; `find_method` returns the first, so use the return-type/arity helpers when overloads matter.
- Method invokers expect one `void*` per named parameter; default arguments are not filled in automatically.
- Do not mix the macro and `std::meta` backends in one binary.

## 11. Complete Usage Example

The macro registration layer is shipped as `macros/MICS.h` (`SKL_RFS_*`, `SKL_RFD_*` and `SKL_RFD_AUTO`). Import the modules, then include that header. The explicit `FieldAccessor`/`Registry::Entry` path and the optional C++26 backend remain available.

```cpp
import skl.mics.runtime;
import skl.mics.utils;

using namespace skl::mics::rt;
using skl::mics::utils::as_span;

struct Player {
    int level = 1;
    float health = 100.0f;

    void takeDamage(float amount) { health -= amount; }
    bool isAlive() const { return health > 0.0f; }
};

template<>
struct skl::mics::utils::type_tag<Player> {
    static constexpr bool defined = true;
    static constexpr skl::mics::utils::hash64_t value = skl::mics::utils::cstr64("Player");
};

void register_player() {
    static FieldAccessor fields[] = {
        {FieldInfo{"level", type_id_of<int>(), static_cast<uint32_t>(offsetof(Player, level))},
            +[](void *obj) -> void * { return &static_cast<Player *>(obj)->level; },
            +[](void *obj, void *value) { static_cast<Player *>(obj)->level = *static_cast<int *>(value); }},
        {FieldInfo{"health", type_id_of<float>(), static_cast<uint32_t>(offsetof(Player, health))},
            +[](void *obj) -> void * { return &static_cast<Player *>(obj)->health; },
            +[](void *obj, void *value) { static_cast<Player *>(obj)->health = *static_cast<float *>(value); }},
    };

    static ParamInfo damage_params[] = {{"amount", type_id_of<float>()}};
    static FnInfo methods[] = {
        {"takeDamage", type_id_of<void>(), as_span(damage_params),
            +[](void *obj, void **args, void *) {
                static_cast<Player *>(obj)->takeDamage(*static_cast<float *>(args[0]));
            }},
        {"isAlive", type_id_of<bool>(), {}, +[](void *obj, void **, void *result) {
                *static_cast<bool *>(result) = static_cast<const Player *>(obj)->isAlive();
            }, Visibility::Public, true},
    };

    static Registry::Entry entry{};
    entry.info = TypeInfo{"Player", type_id_of<Player>(), Kind::Class, sizeof(Player), {}, as_span(fields),
        as_span(methods), nullptr};
    Registry::instance().register_entry(entry);
}

void runtime_example() {
    auto *type = Registry::instance().find_by_name("Player");
    if (!type) return;

    Player player;

    auto *level = type->find_field("level");
    if (level && level->setter) {
        int value = 42;
        level->setter(&player, &value);
    }

    auto *damage = type->find_method("takeDamage");
    if (damage && damage->invoker) {
        float amount = 25.0f;
        void *args[] = {&amount};
        damage->invoker(&player, args, nullptr);
    }

    auto *alive = type->find_method("isAlive");
    if (alive && alive->invoker) {
        bool result = false;
        alive->invoker(&player, nullptr, &result);
    }
}
```

For runtime-built tables, replace the static arrays with `TypeStorage::own` and register `storage.view()`; see the section above.

## 12. Design Notes

1. **Explicit ownership:** `TypeInfo` never owns storage; `TypeStorage` (or a static registration block) does. Keep the owner alive for as long as the registry can return the descriptor.
2. **128-bit identity:** `TypeId` is two words so the runtime/ABIX boundary never truncates a type identity. The low word preserves the established `type_hash<T>()`; the high word is derived from a second domain.
3. **Field accessors:** `FieldGetter`/`FieldSetter` are non-capturing lambdas converted to function pointers. Member pointers are passed as template parameters (`template<auto mp>`) so the lambdas can be stateless.
4. **Thread safety:** `Registry` is not thread-safe for concurrent registration. Register during static initialization or in a single-threaded setup phase.
5. **SBO threshold:** `Any` stores trivially copyable values up to 16 bytes inline; larger or non-trivially-copyable values are heap-allocated.
6. **Borrowed tables:** every table (`bases`, `fields`, `methods`, `params`, `entries`) is a `span<const T>` view. Descriptors are trivially copyable and constexpr-friendly.
7. **Registration callbacks:** external modules can inject reflection data through `Registry::register_callback()`. The callback receives a `Registry&` and can call `register_entry()` or `register_type()`; the registry copies only the descriptor, and the backing arrays stay owned by the caller.
