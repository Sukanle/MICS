# 动态反射 API 参考手册

<p align="center">
  <a href="dynamic_api.md">English</a> · 中文
</p>

本文档介绍了 `mcpp` 分支上的运行时动态反射包：`packages/runtime`（模块 `skl.mics.runtime`）。请导入顶层模块，各模块分区属于实现细节。

```cpp
import skl.mics.runtime;
```

该运行时包依赖于 `skl.mics.comptime` 和 `skl.mics.utils`。它利用编译期函数萃取来获取方法元数据，并借助工具容器来处理借用的字符串/span 视图。

## 模块布局

| 模块分区                  | 内容                                                               |
| ------------------------- | ------------------------------------------------------------------ |
| `skl.mics.runtime:config` | `TypeId`、`FieldId`、`MethodId`、`Kind`、`FieldKind`、`Visibility` |
| `:type.hash`              | `type_hash128<T>()` → 128 位 `TypeId`                              |
| `:info.field`             | `FieldInfo`、`FieldAccessor`                                       |
| `:info.function`          | `ParamInfo`、`FnInfo`、`MethodInvoker`                             |
| `:info.enumerate`         | `EnumEntry`、`EnumInfo`                                            |
| `:info.type`              | `BaseInfo`、`TypeInfo`                                             |
| `:type.storage`           | `TypeStorage`（专为运行时生成的表设置的显式所有者）                |
| `:registry`               | `Registry`（单例类型注册表）                                       |
| `:any`                    | `Any`（类型擦除值容器）                                            |
| `:reflect`                | `type_id_of<T>()` 以及字段访问辅助函数                             |
| `:reflect.auto_`          | 可选的 C++26 `std::meta` 注册功能                                  |

## 架构概览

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

## 借用表、`TypeStorage` 与 `as_span`

`TypeInfo`、`EnumInfo` 和 `FnInfo` 自身不拥有任何存储空间。每个表都是一种 `skl::mics::util::span<const T>`：由两个字长（word）组成，可平凡复制，并可直接表示为 `abix_span` 风格的描述符。这种方式使得 `TypeInfo` 保持 constexpr 属性，同时也能让静态注册无需进行堆内存分配。

必须明确指定其所有者：

```cpp
skl::mics::rt::TypeStorage storage;                 // owns every backing array
auto fields = storage.own(skl::mics::util::as_span(field_vector));
storage.view() = skl::mics::rt::TypeInfo{"T", id, skl::mics::rt::Kind::Struct, sizeof(T),
                                         {}, fields, {}, nullptr};
storage.freeze();                                   // reject further growth
skl::mics::rt::Registry::instance().register_type(storage.view());
```

`TypeStorage` 也可以使用 arena（`from_arena`）或注入的 `alloc_policy`（`from_policy`）。只要注册表还可能返回该描述符，就必须保持它存活；在插件中，应将其绑定到模块实例上，并在卸载前注销。

`as_span` 基于结构适配，而不是容器别名：`std::vector`、`std::array`、ETL/EASTL 向量、C 数组以及 `skl::mics::util::vector` 都可通过 `data()`/`size()` 来操作。`std::deque` 无法编译，且传递临时范围也会被已删除的重载版本拒绝。有关 `span_source` 的概念，请参阅静态 API 文档。

## 1. `:config` — 核心类型定义

**命名空间：** `skl::mics::rt`

### 类型别名

| 符号              | 类型                          | 描述                    |
| ----------------- | ----------------------------- | ----------------------- |
| `TypeId`          | struct `{ uint64_t lo, hi; }` | 标准的 128 位类型标识符 |
| `FieldId`         | `uint32_t`                    | 字段标识符              |
| `MethodId`        | `uint32_t`                    | 方法标识符              |
| `INVALID_TYPE_ID` | `constexpr TypeId`            | 零值哨兵值              |

`TypeId` 被刻意设计为两个字长（word）。跨越运行时/ABIX 元数据边界时，不得将其截断为单个 64 位哈希值。`type_hash128<T>()` 会保持低位字与既定的 `type_hash<T>()` 一致，而高位字则从另一个域派生。

### 枚举类型

**`Kind`** — 类型分类：

| 值          | 描述          |
| ----------- | ------------- |
| `Class`     | `class` 类型  |
| `Struct`    | `struct` 类型 |
| `Enum`      | 枚举类型      |
| `Primitive` | 内置原始类型  |
| `Pointer`   | 指针类型      |
| `Reference` | 引用类型      |

**`FieldKind`** — 字段/方法分类：

| 值          | 描述           |
| ----------- | -------------- |
| `MemberVar` | 非静态成员变量 |
| `StaticVar` | 静态成员变量   |
| `MemberFn`  | 非静态成员函数 |
| `StaticFn`  | 静态成员函数   |

**`Visibility`** — 访问级别：

| 值          | 描述       |
| ----------- | ---------- |
| `Public`    | 公共访问   |
| `Protected` | 受保护访问 |
| `Private`   | 私有访问   |

## 2. `:info.field` — 字段描述符与访问器

**命名空间：** `skl::mics::rt`

### `FieldInfo`

| 成员           | 类型          | 描述                              |
| -------------- | ------------- | --------------------------------- |
| `name`         | `const char*` | 字段名称                          |
| `type_id`      | `TypeId`      | 字段类型标识                      |
| `offset`       | `uint32_t`    | 相对于对象起始位置的字节偏移量    |
| `kind`         | `FieldKind`   | 成员/静态变量或函数               |
| `visibility`   | `Visibility`  | 访问级别                          |
| `size`         | `uint32_t`    | 字段在字节级的大小（rich 描述符） |
| `alignment`    | `uint32_t`    | 字段的对齐方式（rich 描述符）     |
| `bit_offset`   | `uint32_t`    | 位偏移量（rich 描述符）           |
| `bit_width`    | `uint32_t`    | 位宽度（rich 描述符）             |
| `is_bit_field` | `bool`        | 该成员是否为位字段（rich 描述符） |

`is_function()`、`is_variable()` 与 `is_static()` 用于对条目进行分类。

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

获取器会返回指向 `obj` 内部该成员的指针；设置器则通过指向新值的指针来写入数据。数组成员则由所提供的设置器辅助函数通过 `memcpy` 进行复制。

## 3. `:info.function` — 方法描述符与调用器

**命名空间：** `skl::mics::rt`

### `ParamInfo`

| 成员      | 类型          | 描述           |
| --------- | ------------- | -------------- |
| `name`    | `const char*` | 参数名称       |
| `type_id` | `TypeId`      | 参数类型标识符 |

### `FnInfo`

| 成员             | 类型                          | 描述                     |
| ---------------- | ----------------------------- | ------------------------ |
| `name`           | `const char*`                 | 函数名称                 |
| `return_type_id` | `TypeId`                      | 返回类型标识             |
| `params`         | `util::span<const ParamInfo>` | 借用参数表               |
| `invoker`        | `MethodInvoker`               | 经过类型擦除后的调用函数 |
| `visibility`     | `Visibility`                  | 访问级别                 |
| `is_const`       | `bool`                        | 带 const 限定的成员函数  |
| `is_static`      | `bool`                        | 自由函数或静态函数       |
| `is_virtual`     | `bool`                        | 虚方法（完整描述符）     |
| `is_noexcept`    | `bool`                        | `noexcept`               |
| `is_variadic`    | `bool`                        | C 风格的可变参数函数     |
| `qualifiers`     | `uint8_t`                     | `fn_qualify` 位掩码      |
| `qualified_hash` | `uint64_t`                    | 完整的函数类型标识       |

### `MethodInvoker`

```cpp
using MethodInvoker = void (*)(void *obj, void **args, void *result);
```

`obj` 是成员函数的接收对象，而对于自由函数或静态函数则会被忽略。`args` 按声明顺序为每个命名参数保存一个 `void*`。`result` 指向返回值的存储位置；若调用方不需要返回值，则该值为 null。所有被指向的值均由调用方负责管理，调用器不会进行任何分配操作。

## 4. `:info.enumerate` — 枚举描述符

**命名空间：** `skl::mics::rt`

### `EnumEntry`

| 成员    | 类型                | 描述     |
| ------- | ------------------- | -------- |
| `value` | `int64_t`           | 枚举值   |
| `name`  | `util::string_view` | 枚举名称 |

### `EnumInfo`

| 成员                 | 类型                          | 描述               |
| -------------------- | ----------------------------- | ------------------ |
| `name`               | `const char*`                 | 枚举类型名称       |
| `type_id`            | `TypeId`                      | 枚举类型标识       |
| `underlying_type_id` | `TypeId`                      | 底层整数类型标识   |
| `entries`            | `util::span<const EnumEntry>` | 借用的枚举表       |
| `is_scoped`          | `bool`                        | 是否为 scoped enum |

`find_name(value)` 会返回对应的枚举名称，若不存在则返回 `nullptr`；当名称存在时，`find_value(name, out)` 会返回 `true` 并同时写入该值。

## 5. `:info.type` — 类型描述符

**命名空间：** `skl::mics::rt`

### `BaseInfo`

| 成员        | 类型          | 描述                   |
| ----------- | ------------- | ---------------------- |
| `type_id`   | `TypeId`      | 基类型标识             |
| `name`      | `const char*` | 基类型名称             |
| `offset`    | `int32_t`     | 派生对象中的字节偏移量 |
| `size`      | `uint32_t`    | 基类型的字节数大小     |
| `alignment` | `uint32_t`    | 基类型对齐方式         |

### `TypeInfo`

| 成员        | 类型                              | 描述             |
| ----------- | --------------------------------- | ---------------- |
| `name`      | `const char*`                     | 类型名称         |
| `type_id`   | `TypeId`                          | 类型标识         |
| `kind`      | `Kind`                            | 类型分类         |
| `size`      | `size_t`                          | 对象大小         |
| `bases`     | `util::span<const BaseInfo>`      | 被借用的基表     |
| `fields`    | `util::span<const FieldAccessor>` | 被借用的字段表   |
| `methods`   | `util::span<const FnInfo>`        | 被借用的方法表   |
| `enum_info` | `const EnumInfo*`                 | 可选的枚举描述符 |

查询辅助函数：

- `find_field(name)` 会返回名称匹配的第一个 `FieldAccessor`。
- `find_method(name)` 会返回名称匹配的第一个 `FnInfo`。
- `has_base(id)` 会通过 `TypeId` 来检查基表。

`TypeInfo` 不拥有任何资源，可平凡复制，且可在常量表达式中构建。其指向的所有表均由对应的生成者负责管理。

## 6. `:any` — 类型擦除值容器

**命名空间：** `skl::mics::rt`

`Any` 是一种轻量级的类型擦除值容器，与 `std::any` 类似，专为反射用例进行了优化。

### 设计思路

- **SBO（小缓冲区优化）：** 大小不超过 16 字节的可平凡复制值会被直接存储在联合缓冲区中，从而避免堆内存分配。
- **较大对象：** 通过基于函数指针的 `Handler` 机制在堆上分配，并执行克隆/销毁操作。
- **类型安全：** `type_id()` 会返回所存储类型对应的 128 位 `TypeId` 值。
- **构造限制：** 对于 `Any` 类型本身，其转发构造函数是被禁用的：`requires (!std::same_as<std::decay_t<T>, Any>)`。

### API 接口

| 方法                  | 返回值     | 描述                                         |
| --------------------- | ---------- | -------------------------------------------- |
| `Any()`               | —          | 默认构造函数，创建空容器                     |
| `Any(T&& value)`      | —          | 根据某个值构造对象；对 `Any` 类型本身无效    |
| `Any(const Any&)`     | —          | 拷贝构造函数（通过克隆处理程序进行深度复制） |
| `Any(Any&&)`          | —          | 移动构造函数（直接接管缓冲区）               |
| `operator=(Any)`      | `Any&`     | 执行复制并交换的赋值操作                     |
| `swap(Any&)`          | `void`     | 交换容器内的内容                             |
| `type_id()`           | `TypeId`   | 返回所存储值的 128 位类型标识符              |
| `has_value()`         | `bool`     | 判断 `Any` 容器中是否包含值                  |
| `operator bool()`     | `bool`     | 与 `has_value()` 功能相同                    |
| `raw_ptr()`           | `void*`    | 指向所存储值的原始指针                       |
| `try_cast<T>()`       | `T*`       | 若类型匹配则返回 `T*`，否则返回 `nullptr`    |
| `try_cast<T>() const` | `const T*` | 常量版本                                     |
| `type_id_of<T>()`     | `TypeId`   | 静态辅助函数：`type_hash128<T>()`            |

```cpp
skl::mics::rt::Any a = 42;                 // int, SBO inline
skl::mics::rt::Any b = std::string("hello"); // string, heap allocated

int *p = a.try_cast<int>();                // succeeds, *p == 42
float *q = a.try_cast<float>();            // fails, q == nullptr

auto tid = a.type_id();
```

## 7. `:type.storage` — 显式表所有者

**命名空间：** `skl::mics::rt`

`TypeStorage` 承担着 `TypeInfo` 所指向的底层数组的所有权。它支持三种分配路径：

| 工厂/方法                  | 描述                                                         |
| -------------------------- | ------------------------------------------------------------ |
| `TypeStorage(policy)`      | 通过注入的 `util::alloc_policy` 进行分配                     |
| `from_policy(policy)`      | 与构造函数功能相同                                           |
| `from_arena(arena)`        | 从调用方拥有的 `Arena { buffer, capacity, used }` 中进行分配 |
| `own(span<const T>)`       | 将连续的数据范围复制到存储空间中；返回一个借用的 span        |
| `adopt(T*, count, policy)` | 接管现有的已分配内存块的所有权                               |
| `freeze()`                 | 拒绝后续的 `own`/`adopt` 调用                                |
| `frozen()` / `valid()`     | 状态查询                                                     |
| `view()`                   | 借用 `TypeInfo` 描述符（包含常量及可变重载版本）             |
| `reset()`                  | 释放所有已拥有的内存块并清除对应的描述符                     |

只有可平凡复制的描述符才能被拥有。块表具有固定的容量（`MAX_BLOCKS == 8`）；若分配失败或存储空间被冻结，该操作即视为失败，此时 `valid()` 会作为健康状态指示器。返回的 span/描述符仅借用该存储空间，其有效性持续至 `reset()`、发生移动赋值、被销毁，或者（对于 arena 存储而言）该 arena 被重新使用为止。

## 8. `:registry` — 全局类型注册表

**命名空间：** `skl::mics::rt`

`Registry` 是一个单例对象，用于收集 `TypeInfo` 描述符。它维护着两个列表：

- **静态条目：** 嵌入在静态注册块中的 `Registry::Entry` 节点。`register_entry` 会在不进行内存分配的情况下将它们关联起来，因此该描述符在整个镜像生命周期内都具有稳定的地址。
- **动态条目：** `register_type` 通过 `default_alloc_policy()` 为每个条目分配一个 `Entry` 节点；`unregister` 则会释放这些节点。

### API

| 方法                    | 返回值            | 描述                                                                   |
| ----------------------- | ----------------- | ---------------------------------------------------------------------- |
| `instance()`            | `Registry&`       | 获取该单例实例                                                         |
| `register_entry(entry)` | `void`            | 以无分配的方式链接一个静态 `Registry::Entry`                           |
| `register_type(info)`   | `void`            | 按值复制一个运行时的 `TypeInfo`（如果已存在重复的 `type_id` 则无操作） |
| `register_callback(cb)` | `void`            | 存储注册回调并立即执行它                                               |
| `invoke_callbacks()`    | `void`            | 重新执行所有已存储的回调                                               |
| `find_by_id(id)`        | `const TypeInfo*` | 根据 128 位的 `TypeId` 进行查找                                        |
| `find_by_name(name)`    | `const TypeInfo*` | 根据类型名称字符串进行查找                                             |
| `type_count()`          | `size_t`          | 已注册类型的数量                                                       |
| `type_at(index)`        | `const TypeInfo*` | 根据索引获取类型，若索引超出范围则返回 `nullptr`                       |
| `for_each(fn)`          | `void`            | 使用回调 `fn(const TypeInfo*)` 遍历所有已注册的类型                    |
| `unregister(id)`        | `bool`            | 在插件镜像卸载之前移除一个类型                                         |
| `clear()`               | `void`            | 取消所有静态条目的关联，并释放所有动态条目                             |

`register_callback` 最多可存储一定数量的回调（该数量由 `:registry` 中的 `SKL_MICS_RT_MAX_CALLBACKS` 定义，默认值为 32）；即便存储列表已满，该回调也仍会被执行一次。类型注册操作并非线程安全，应在静态初始化或单线程初始化阶段进行。

```cpp
auto &registry = skl::mics::rt::Registry::instance();

if (auto *type = registry.find_by_name("Player")) {
    // ...
}

registry.for_each([](const skl::mics::rt::TypeInfo *type) {
    printf("registered: %s\n", type->name);
});
```

## 9. `:reflect` — 类型标识与访问器辅助函数

**命名空间：** `skl::mics::rt`（位于 `skl::mics::rt::detail` 中的辅助函数）

```cpp
template<typename T>
constexpr TypeId type_id_of() noexcept;
```

该函数返回 `skl::mics::util::type_hash128<T>()`。对于类、联合类型及枚举类型，必须首先提供由用户自定义的 `type_tag<T>` 特化版本（详见静态 API 文档；宏 `STATIC_TYPE_TAG` 为 utils 模块内部的实现，外部无法访问）。

`detail` 命名空间提供以下功能：

| 辅助函数                       | 描述                                                   |
| ------------------------------ | ------------------------------------------------------ |
| `member_type<T Class::*>`      | 从成员指针中提取 `type` 和 `class_type`                |
| `make_field_getter<auto mp>()` | 基于成员指针创建一个 `FieldGetter`                     |
| `make_field_setter<auto mp>()` | 创建一个 `FieldSetter`；数组成员通过 `memcpy` 进行复制 |

这些辅助函数被生成的注册代码以及可选的 C++26 后端所使用。

## 10. `:reflect.auto_` — 可选的 C++26 `std::meta` 注册功能

**命名空间：** `skl::mics::ct`（注册入口位于 `skl::mics::ct` 中，并填充 `skl::mics::rt` 描述符）

仅当 `SKL_MICS_USE_STD_REFLECTION` 被定义时，此模块分区才包含注册实现。这个开关只看“是否定义”：任何定义都会启用 C++26 路径，包括 `-DSKL_MICS_USE_STD_REFLECTION=0`；不定义才会关闭。它需要具备反射功能的 C++26 编译器（GCC 16：`-std=c++26 -freflection`）。默认的 `mcpp` 构建版本为 C++23，因此除非显式定义该宏，否则该模块分区不包含任何注册实现。

公共入口点：

| API                                                            | 描述                                           |
| -------------------------------------------------------------- | ---------------------------------------------- |
| `register_reflected_class<T>(name)`                            | 为 `T` 构建字段、基类及方法表并完成注册        |
| `register_reflected_enum<E>(name)`                             | 为 `E` 构建枚举表并完成注册                    |
| `find_method_by_return_type(const TypeInfo&, name, return_id)` | 根据返回类型区分重载版本                       |
| `find_method_by_arity(const TypeInfo&, name, arity)`           | 根据命名参数的数量区分重载版本                 |
| `SKL_RFD_AUTO(ClassName)`                                      | `packages/mics/include/SKL/MICS/MICS.h` 中的宏 |
| `SKL_RFD_ENUM_AUTO(EnumName)`                                  | `packages/mics/include/SKL/MICS/MICS.h` 中的宏 |

`SKL_RFD_AUTO(Player)` 会生成一个静态初始化器，用于调用 `register_reflected_class<Player>("Player")`。`SKL_RFD_ENUM_AUTO(Color)` 则对 `register_reflected_enum<Color>("Color")` 执行相同操作。对于描述符表而言，注册过程无需进行内存分配：这些数组拥有静态存储空间，且 `Registry::register_entry` 永不进行内存分配操作。

当前限制：

- 仅支持公共的、非静态的数据成员；继承的、无名称的以及静态的数据成员不包含在内。
- 位域和无名称成员会被跳过；带名称的位域仅出现在静态描述符表中。
- 仅支持公共的、非模板、非可变参数、未删除、非纯虚函数、非特殊成员函数的方法。
- 重载会作为独立条目列出；`find_method` 返回第一个匹配项，因此在需要区分重载时请使用基于返回类型或参数数量的辅助函数。
- 方法调用器要求每个命名参数对应一个 `void*`；默认参数不会被自动填充。
- 禁止在同一个二进制文件中同时使用宏后端与 `std::meta` 后端。

## 11. 完整使用示例

宏注册层位于 `packages/mics/include/SKL/MICS/MICS.h`（`SKL_RFS_*`、`SKL_RFD_*`、`SKL_RFD_AUTO`）。先导入模块，再包含该头文件。显式的 `FieldAccessor`/`Registry::Entry` 路径和可选的 C++26 后端仍然可用。

```cpp
import skl.mics.runtime;
import skl.mics.utils;

using namespace skl::mics::rt;
using skl::mics::util::as_span;

struct Player {
    int level = 1;
    float health = 100.0f;

    void takeDamage(float amount) { health -= amount; }
    bool isAlive() const { return health > 0.0f; }
};

template<>
struct skl::mics::util::type_tag<Player> {
    static constexpr bool defined = true;
    static constexpr skl::mics::util::hash64_t value = skl::mics::util::cstr64("Player");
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

对于在运行时构建的表，需用 `TypeStorage::own` 替换静态数组，并注册 `storage.view()`；具体方法请参见上文。

## 12. 设计说明

1. **显式所有权：** `TypeInfo` 永不拥有存储空间；实际拥有者是 `TypeStorage`（或静态注册块）。只要注册表还可能返回描述符，就必须保持该拥有者存活。
2. **128 位标识符：** `TypeId` 由两个字长（word）组成，因此运行时与 ABIX 之间的边界不会截断类型标识符。低位字保留已定义的 `type_hash<T>()` 值，而高位字则来自另一个域。
3. **字段访问器：** `FieldGetter`/`FieldSetter` 为非捕获型 lambda，会被转换为函数指针。成员指针作为模板参数（`template<auto mp>`）传递，从而使这些 lambda 无需维护状态。
4. **线程安全性：** `Registry` 在并发注册场景下不具备线程安全性。应在静态初始化期间或单线程设置阶段进行注册。
5. **SBO 阈值：** `Any` 可在内存中直接存储大小不超过 16 字节的可平凡复制值；对于更大或非可平凡复制的值，则会在堆上分配内存。
6. **借用的表：** 所有的表（`bases`、`fields`、`methods`、`params`、`entries`）均为 `span<const T>` 视图。其描述符易于复制，且适合用于 constexpr 场景。
7. **注册回调：** 外部模块可通过 `Registry::register_callback()` 注入反射数据。回调函数会接收一个 `Registry&` 对象，并可调用 `register_entry()` 或 `register_type()`；注册表仅复制描述符，而底层数组仍归调用方所有。
