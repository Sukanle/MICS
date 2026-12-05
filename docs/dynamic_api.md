# Dynamic Reflection API Reference

This document covers the runtime dynamic reflection system (`SKL/MICS/RT/`).

---

## Architecture Overview

```mermaid
flowchart TD
    subgraph RH["Reflect.h (entry)"]
        direction TB

        subgraph RM["Registration Macros (simplified)"]
            M1["SKL_RFD_CLASS / SKL_RFD_PROPERTY / SKL_RFD_METHOD / ..."]
            M2["(legacy: SKL_RFD_REGISTER_BEGIN / SKL_RFD_FIELD / ...)"]
        end

        subgraph TI["TypeInfo (descriptor)"]
            T1["FieldAccessor[]  (FieldInfo + getter/setter)"]
            T2["FnInfo[]  (method metadata + invoker)"]
            T3["BaseInfo[]  (base class info)"]
            T4["EnumInfo*  (enum values, if applicable)"]
        end

        subgraph RG["Registry (singleton)"]
            R1["find_by_id() / find_by_name() / for_each()"]
        end

        subgraph AN["Any (type-erased value container)"]
            A1["SBO ≤ 16 bytes, try_cast&lt;T&gt;()"]
        end

        M1 -->|populates| TI
        TI -->|registered to| RG
    end
```

---

## Borrowed Tables, `TypeStorage` and `as_span`

`TypeInfo`, `EnumInfo` and `FnInfo` own no storage. Each table is a `URefl::span<const T>`: two words, read-only, trivially copyable, and directly expressible as an `abix_span`-style descriptor. This is what makes `TypeInfo` constexpr and keeps static registration free of heap allocation.

The owner must be explicit:

```cpp
DRefl::TypeStorage storage;                       // owns every backing array
auto fields = storage.own(URefl::as_span(field_vector));
storage.view() = DRefl::TypeInfo{"T", id, DRefl::Kind::Struct, sizeof(T),
                                 {}, fields, {}, nullptr};
storage.freeze();                                 // reject further growth
DRefl::Registry::instance().register_type(storage.view());
```

`TypeStorage` can also use an arena (`from_arena`) or an injected `alloc_policy` (`from_policy`). Keep it alive for as long as the registry can return the descriptor; in a plugin, bind it to the module instance and unregister before unload.

`URefl::as_span` is structural, not a container alias: `std::vector`, `etl::vector`, `eastl::vector`, `std::array`, a C array and `URefl::vector` all work through `data()`/`size()`. `std::deque` does not compile, and passing a temporary range is rejected by a deleted overload.

## 1. `Config.h` — Core Type Definitions

**Namespace:** `skl::mics::rt` / `DRefl`

### Type Aliases

| Symbol            | Type               | Description                         |
| ----------------- | ------------------ | ----------------------------------- |
| `TypeId`          | `uint64_t`         | Unique type identifier (hash-based) |
| `FieldId`         | `uint32_t`         | Field identifier                    |
| `MethodId`        | `uint32_t`         | Method identifier                   |
| `INVALID_TYPE_ID` | `constexpr TypeId` | Sentinel value `0`                  |

### Enumerations

**`Kind`** — Type classification:

| Value       | Description        |
| ----------- | ------------------ |
| `Class`     | `class` type       |
| `Struct`    | `struct` type      |
| `Enum`      | Enumeration type   |
| `Primitive` | Built-in primitive |
| `Pointer`   | Pointer type       |
| `Reference` | Reference type     |

**`FieldKind`** — Field/method classification:

| Value       | Description                |
| ----------- | -------------------------- |
| `MemberVar` | Non-static member variable |
| `StaticVar` | Static member variable     |
| `MemberFn`  | Non-static member function |
| `StaticFn`  | Static member function     |

**`Visibility`** — Access level:

| Value       | Description      |
| ----------- | ---------------- |
| `Public`    | Public access    |
| `Protected` | Protected access |
| `Private`   | Private access   |

---

## 2. `FieldInfo.h` — Field Descriptors & Accessors

**Namespace:** `skl::mics::rt` / `DRefl`

### `FieldInfo`

| Member       | Type          | Description                                 |
| ------------ | ------------- | ------------------------------------------- |
| `name`       | `const char*` | Field name                                  |
| `type_id`    | `TypeId`      | Hash of field type                          |
| `offset`     | `uint32_t`    | Byte offset within the class                |
| `kind`       | `FieldKind`   | MemberVar / StaticVar / MemberFn / StaticFn |
| `visibility` | `Visibility`  | Public / Protected / Private                |

**Methods:**

| Method          | Returns | Description                                |
| --------------- | ------- | ------------------------------------------ |
| `is_function()` | `bool`  | `kind == MemberFn \|\| kind == StaticFn`   |
| `is_variable()` | `bool`  | `kind == MemberVar \|\| kind == StaticVar` |
| `is_static()`   | `bool`  | `kind == StaticVar \|\| kind == StaticFn`  |

### `FieldAccessor`

| Member   | Type          | Description                                            |
| -------- | ------------- | ------------------------------------------------------ |
| `info`   | `FieldInfo`   | Field metadata                                         |
| `getter` | `FieldGetter` | `void*(*)(void* obj)` — type-erased getter             |
| `setter` | `FieldSetter` | `void(*)(void* obj, void* value)` — type-erased setter |

**Usage Example:**

```cpp
auto *field = type_info->find_field("age");
if (field && field->getter) {
    int *age = static_cast<int*>(field->getter(&obj));
    *age = 42;
    // or equivalently:
    int newAge = 30;
    field->setter(&obj, &newAge);
}
```

---

## 3. `FnInfo.h` — Method Descriptors & Invokers

**Namespace:** `skl::mics::rt` / `DRefl`

### `ParamInfo`

| Member    | Type          | Description            |
| --------- | ------------- | ---------------------- |
| `name`    | `const char*` | Parameter name         |
| `type_id` | `TypeId`      | Hash of parameter type |

### `FnInfo`

| Member           | Type                           | Description                                     |
| ---------------- | ------------------------------ | ----------------------------------------------- |
| `name`           | `const char*`                  | Method name                                     |
| `return_type_id` | `TypeId`                       | Hash of return type                             |
| `params`         | `URefl::span<const ParamInfo>` | Parameter list (borrowed view)                  |
| `invoker`        | `MethodInvoker`                | `void(*)(void* obj, void** args, void* result)` |
| `visibility`     | `Visibility`                   | Access level                                    |
| `is_const`       | `bool`                         | Whether the method is `const`-qualified         |
| `is_static`      | `bool`                         | Whether the method is `static`                  |

### `MethodInvoker`

```cpp
using MethodInvoker = void (*)(void *obj, void **args, void *result);
```

- `obj`: pointer to the object instance (ignored for static methods)
- `args`: array of `void*` pointers, each pointing to an argument value
- `result`: `void*` pointing to caller-allocated result storage

**Usage Example:**

```cpp
auto *method = type_info->find_method("getMarried");
if (method && method->invoker) {
    Person other;
    void *args[] = { &other };
    bool success = false;
    method->invoker(&obj, args, &success);
}
```

---

## 4. `EnumInfo.h` — Enum Descriptors

**Namespace:** `skl::mics::rt` / `DRefl`

### `EnumEntry`

| Member  | Type                 | Description                           |
| ------- | -------------------- | ------------------------------------- |
| `name`  | `URefl::string_view` | Enum value name                       |
| `value` | `int64_t`            | Enum value (as signed 64-bit integer) |

### `EnumInfo`

| Member               | Type                           | Description                            |
| -------------------- | ------------------------------ | -------------------------------------- |
| `name`               | `const char*`                  | Enum type name                         |
| `type_id`            | `TypeId`                       | Hash of the enum type                  |
| `underlying_type_id` | `TypeId`                       | Hash of the underlying integer type    |
| `entries`            | `URefl::span<const EnumEntry>` | All enum value entries (borrowed view) |
| `is_scoped`          | `bool`                         | Whether it's `enum class` (scoped)     |

**Methods:**

| Method                  | Returns       | Description                                                  |
| ----------------------- | ------------- | ------------------------------------------------------------ |
| `find_name(value)`      | `const char*` | Lookup name by value, `nullptr` if not found                 |
| `find_value(name, out)` | `bool`        | Lookup value by name, sets `out` and returns `true` if found |

**Usage Example:**

```cpp
auto *ei = type_info->enum_info;
if (ei) {
    auto *name = ei->find_name(2);        // "write" for Permission::write
    int64_t val;
    if (ei->find_value("read", val)) {    // val = 1
        // ...
    }
}
```

---

## 5. `TypeInfo.h` — Type Descriptor

**Namespace:** `skl::mics::rt` / `DRefl`

### `BaseInfo`

| Member    | Type          | Description                                                     |
| --------- | ------------- | --------------------------------------------------------------- |
| `type_id` | `TypeId`      | Hash of base class type                                         |
| `name`    | `const char*` | Base class name                                                 |
| `offset`  | `int32_t`     | Byte offset of base subobject in derived class (0 = first base) |

### `TypeInfo`

| Member      | Type                               | Description                                              |
| ----------- | ---------------------------------- | -------------------------------------------------------- |
| `name`      | `const char*`                      | Type name                                                |
| `type_id`   | `TypeId`                           | Unique hash identifier                                   |
| `kind`      | `Kind`                             | Class / Struct / Enum / Primitive / Pointer / Reference  |
| `size`      | `size_t`                           | `sizeof(T)`                                              |
| `bases`     | `URefl::span<const BaseInfo>`      | Direct base classes (borrowed view)                      |
| `fields`    | `URefl::span<const FieldAccessor>` | Registered fields (borrowed view)                        |
| `methods`   | `URefl::span<const FnInfo>`        | Registered methods (borrowed view)                       |
| `enum_info` | `const EnumInfo*`                  | Pointer to enum info (non-null only when `kind == Enum`) |

**Methods:**

| Method              | Returns                | Description                                 |
| ------------------- | ---------------------- | ------------------------------------------- |
| `find_field(name)`  | `const FieldAccessor*` | Find field by name, `nullptr` if not found  |
| `find_method(name)` | `const FnInfo*`        | Find method by name, `nullptr` if not found |
| `has_base(type_id)` | `bool`                 | Check if `type_id` is a direct base class   |

**Usage Example:**

```cpp
auto *ti = Registry::instance().find_by_name("Person");
if (ti) {
    for (auto &f : ti->fields) {
        printf("Field: %s (offset=%u)\n", f.info.name, f.info.offset);
    }
    for (auto &m : ti->methods) {
        printf("Method: %s (params=%zu)\n", m.name, m.params.size());
    }
}
```

---

## 6. `Any.h` — Type-Erased Value Container

**Namespace:** `skl::mics::rt` / `DRefl`

`Any` is a lightweight type-erased value container similar to `std::any`, optimized for reflection use cases.

### Design

- **SBO (Small Buffer Optimization):** Values ≤ 16 bytes are stored inline in a union buffer, avoiding heap allocation
- **Larger objects:** Allocated on heap with function-pointer-based `Handler` (clone/destroy)
- **Type safety:** `type_id()` returns the `TypeId` hash of the contained type

### API

| Method                | Returns    | Description                                       |
| --------------------- | ---------- | ------------------------------------------------- |
| `Any()`               | —          | Default constructor, empty                        |
| `Any(T&& value)`      | —          | Construct from any movable value                  |
| `Any(const Any&)`     | —          | Copy constructor (deep copy via clone handler)    |
| `Any(Any&&)`          | —          | Move constructor (steals buffer)                  |
| `operator=(Any)`      | `Any&`     | Copy-and-swap assignment                          |
| `swap(Any&)`          | `void`     | Swap contents                                     |
| `type_id()`           | `TypeId`   | Type hash of contained value                      |
| `has_value()`         | `bool`     | Whether the Any contains a value                  |
| `operator bool()`     | `bool`     | Same as `has_value()`                             |
| `raw_ptr()`           | `void*`    | Raw pointer to contained value (SBO or heap)      |
| `try_cast<T>()`       | `T*`       | Cast to `T*` if type matches, `nullptr` otherwise |
| `try_cast<T>() const` | `const T*` | Const version                                     |

**Usage Example:**

```cpp
Any a = 42;                         // int, SBO inline
Any b = std::string("hello");       // string, heap allocated

int *p = a.try_cast<int>();         // succeeds, *p == 42
float *q = a.try_cast<float>();     // fails, q == nullptr

auto tid = a.type_id();             // type_hash<int>()
```

---

## 7. `Registry.h` — Global Type Registry

**Namespace:** `skl::mics::rt` / `DRefl`

`Registry` is a singleton that collects all statically-registered `TypeInfo` instances.

### API

| Method                  | Returns           | Description                                                                  |
| ----------------------- | ----------------- | ---------------------------------------------------------------------------- |
| `instance()`            | `Registry&`       | Get the singleton instance                                                   |
| `register_entry(entry)` | `void`            | Link a static `Registry::Entry` (no allocation; used by `SKL_RFD_*`)         |
| `register_type(info)`   | `void`            | Copy a runtime `TypeInfo` by value (no-op if duplicate `type_id`)            |
| `register_callback(cb)` | `void`            | Register an external callback, invoked immediately to inject reflection data |
| `invoke_callbacks()`    | `void`            | Trigger all registered callbacks (for deferred registration)                 |
| `find_by_id(id)`        | `const TypeInfo*` | Lookup by `TypeId` hash                                                      |
| `find_by_name(name)`    | `const TypeInfo*` | Lookup by type name string                                                   |
| `type_count()`          | `size_t`          | Number of registered types                                                   |
| `type_at(index)`        | `const TypeInfo*` | Get type by index, `nullptr` if out of bounds                                |
| `for_each(fn)`          | `void`            | Iterate all registered types with callback `fn(const TypeInfo*)`             |
| `unregister(id)`        | `bool`            | Remove one type before a plugin image unloads                                |
| `clear()`               | `void`            | Remove all registered types                                                  |

**Usage Example:**

```cpp
auto &reg = Registry::instance();

// Find by name
if (auto *ti = reg.find_by_name("Person")) {
    // ...
}

// Iterate all
reg.for_each([](const TypeInfo *ti) {
    printf("Registered: %s (id=%llu)\n", ti->name, ti->type_id);
});
```

---

## 8. `Reflect.h` — Registration Macros & Public API

**Namespace:** `skl::mics::rt` / `DRefl`

### `type_id_of<T>()`

```cpp
template<typename T>
constexpr TypeId type_id_of() noexcept;
```

Returns the compile-time `TypeId` hash for type `T`. Delegates to `URefl::type_hash<T>()`.

### Registration Macros

#### Simplified Macros (Recommended)

```cpp
SKL_RFD_CLASS(ClassName)
    SKL_RFD_PROPERTY(member)                       // Register a member variable
    SKL_RFD_PROPERTY(member, SKL_REFT_META_STRING)     // With forced string storage
    SKL_RFD_METHOD(method)                         // Register a member function
    SKL_RFD_METHOD(method, SKL_REFT_META_STRING)       // With forced string storage
SKL_RFD_CLASS_END()
```

| Macro                                            | Description                                                          |
| ------------------------------------------------ | -------------------------------------------------------------------- |
| `SKL_RFD_CLASS(ClassName)`                       | Begin class registration, creates `TypeInfo`                         |
| `SKL_RFD_PROPERTY(member)`                       | Register a non-static member variable (auto-generates getter/setter) |
| `SKL_RFD_PROPERTY(member, SKL_REFT_META_STRING)` | Register with forced string storage (override `SKL_REFT_META_MODE`)  |
| `SKL_RFD_METHOD(method)`                         | Register a member function (records name, signature, and invoker)    |
| `SKL_RFD_METHOD(method, SKL_REFT_META_STRING)`   | Register with forced string storage                                  |
| `SKL_RFD_CLASS_END()`                            | End class registration, registers with `Registry`                    |

#### Legacy Macros (Backward Compatible)

```cpp
SKL_RFD_REGISTER_BEGIN(ClassName)
    SKL_RFD_FIELD(member)          // Register a member variable
    SKL_RFD_METHOD(method)         // Register a member function
SKL_RFD_CLASS_END()                // or SKL_RFD_REGISTER_END()
```

| Simplified            | Legacy Equivalent           |
| --------------------- | --------------------------- |
| `SKL_RFD_CLASS(T)`    | `SKL_RFD_REGISTER_BEGIN(T)` |
| `SKL_RFD_PROPERTY(m)` | `SKL_RFD_FIELD(m)`          |
| `SKL_RFD_CLASS_END()` | `SKL_RFD_REGISTER_END()`    |

#### Enum Registration

```cpp
SKL_RFD_ENUM(EnumName)
    SKL_RFD_ENUM_VALUE(value, "Name1")
    SKL_RFD_ENUM_VALUE(value, "Name2")
SKL_RFD_ENUM_END()
```

| Macro                             | Description                                                |
| --------------------------------- | ---------------------------------------------------------- |
| `SKL_RFD_ENUM(EnumName)`          | Begin enum registration, creates `EnumInfo` and `TypeInfo` |
| `SKL_RFD_ENUM_VALUE(value, name)` | Register an enum value entry                               |
| `SKL_RFD_ENUM_END()`              | End enum registration, finalizes registration              |

> **Note:** Registration macros fill per-registration static arrays; `TypeInfo` stores only borrowed `span` views. No heap allocation happens during static registration. Use `TypeStorage` when you need an explicit owner for arrays built at runtime.

### Internal Helpers (`detail` namespace)

| Function                       | Description                                                                                       |
| ------------------------------ | ------------------------------------------------------------------------------------------------- |
| `member_type<T Class::*>`      | Extracts `type` and `class_type` from member pointer                                              |
| `make_field_getter<auto mp>()` | Creates `FieldGetter` from member pointer (template param)                                        |
| `make_field_setter<auto mp>()` | Creates `FieldSetter` from member pointer (template param); array members are copied via `memcpy` |

---

## 9. Complete Usage Example

```cpp
#include "SKL/MICS/MICS.h"

// ============================================================
// Define a class
// ============================================================
class Player {
public:
    std::string name;
    int level = 1;
    float health = 100.0f;

    void takeDamage(float amount) { health -= amount; }
    bool isAlive() const { return health > 0.0f; }
};

// ============================================================
// Register with dynamic reflection
// ============================================================
SKL_RFD_CLASS(Player)
    SKL_RFD_PROPERTY(name)
    SKL_RFD_PROPERTY(level)
    SKL_RFD_PROPERTY(health)
    SKL_RFD_METHOD(takeDamage)
    SKL_RFD_METHOD(isAlive)
SKL_RFD_CLASS_END()

// ============================================================
// Register an enum
// ============================================================
enum class ItemRarity { Common, Rare, Epic, Legendary };

SKL_RFD_ENUM(ItemRarity)
    SKL_RFD_ENUM_VALUE(Common, "Common")
    SKL_RFD_ENUM_VALUE(Rare, "Rare")
    SKL_RFD_ENUM_VALUE(Epic, "Epic")
    SKL_RFD_ENUM_VALUE(Legendary, "Legendary")
SKL_RFD_ENUM_END()

// ============================================================
// Runtime usage
// ============================================================
void runtime_example() {
    using namespace DRefl;

    // --- Query type info ---
    auto *ti = Registry::instance().find_by_name("Player");
    if (!ti) return;

    // --- Create and manipulate via reflection ---
    Player p;

    // Read field
    auto *nameField = ti->find_field("name");
    if (nameField && nameField->getter) {
        auto *namePtr = static_cast<std::string*>(nameField->getter(&p));
        *namePtr = "Hero";
    }

    // Write field
    auto *hpField = ti->find_field("health");
    if (hpField && hpField->setter) {
        float newHp = 75.0f;
        hpField->setter(&p, &newHp);
    }

    // Invoke method
    auto *method = ti->find_method("takeDamage");
    if (method && method->invoker) {
        float dmg = 25.0f;
        void *args[] = { &dmg };
        method->invoker(&p, args, nullptr);
    }

    // --- Enum lookup ---
    auto *eTi = Registry::instance().find_by_name("ItemRarity");
    if (eTi && eTi->enum_info) {
        auto *name = eTi->enum_info->find_name(2);  // "Epic"
        int64_t val;
        eTi->enum_info->find_value("Legendary", val); // val = 3
    }
}
```

---

## 10. Design Notes

1. **Static initialization:** Registration happens via global object constructors before `main()`. The `static bool` guard prevents duplicate registration.
2. **Type ID consistency:** `TypeId` uses `URefl::type_hash<T>()`, ensuring the same hash across static and dynamic reflection.
3. **Field accessor design:** `FieldGetter`/`FieldSetter` use non-capturing lambdas converted to function pointers. Member pointers are passed as template parameters (`template<auto mp>`) to enable this.
4. **Thread safety:** The `Registry` is not thread-safe for concurrent registration. All registration should happen during static initialization (single-threaded).
5. **SBO threshold:** The `Any` class uses a 16-byte inline buffer. Types larger than 16 bytes or non-trivially-copyable types are heap-allocated.
6. **Borrowed tables:** All reflection tables (`bases`, `fields`, `methods`, `params`, `entries`) are `span<const T>` views. `TypeInfo` owns no storage, is trivially copyable and can be built in a constant expression. The producer owns the backing arrays; use `TypeStorage` to make that ownership explicit, and keep it alive for as long as the registry can return the descriptor.
7. **Registration callback interface:** External modules can inject reflection data via `Registry::register_callback()`. The callback receives a `Registry&` reference and can call `register_entry()` or `register_type()`. The registry copies only the descriptor; the backing arrays stay owned by the caller (`TypeStorage` or the static registration block).

---

## 11. C++26 Automatic Registration (Optional)

With `MICS_STD_REFLECTION=ON`, reflection can generate the dynamic registration tables:

```cpp
SKL_RFD_AUTO(Player)        // register non-static data members
SKL_RFD_ENUM_AUTO(Color)    // register enumerators
```

`SKL_RFD_AUTO` generates a `FieldAccessor` (getter/setter) for every addressable, named data member; `SKL_RFD_ENUM_AUTO` generates `EnumInfo` and `EnumEntry`. Registration remains static and allocation-free: the field/enum arrays have static storage and `Registry::register_entry` never allocates.

`SKL_RFD_AUTO` also registers public, direct bases and public non-template, non-variadic methods. Bit-fields, inherited members, static data members, deleted/pure-virtual/special methods and variadic methods still require explicit registration or a later phase.

### Rich runtime descriptors

`MICS_STD_REFLECTION=ON` fills additional metadata on the runtime descriptors:

| Descriptor  | Extra fields                                                                                 |
| ----------- | -------------------------------------------------------------------------------------------- |
| `FnInfo`    | `is_virtual`, `is_noexcept`, `is_variadic`, `qualifiers` (fn_qualify bits), `qualified_hash` |
| `FieldInfo` | `size`, `alignment`, `bit_offset`, `bit_width`, `is_bit_field`                               |
| `BaseInfo`  | `size`, `alignment`                                                                          |

The descriptor layout changed; rebuild all consumers/providers together. The macro registration path (`SKL_RFD_FIELD`) fills field size/alignment/bit width; auto registration additionally fills method virtual/noexcept/qualifier/hash metadata.
