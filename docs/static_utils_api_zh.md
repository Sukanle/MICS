# 静态反射与工具 API 参考

本文档涵盖编译期静态反射系统（`ct/`）和共享工具（`utils/`）。

> **命名空间映射：** `Reflect::Static` → `skl::mics::ct`（别名 `SRefl`），`Reflect::Utils` → `skl::mics::util`（别名 `URefl`），`Reflect::Static::utils` → `skl::mics::ct::fp`

---

## 1. 工具库（`utils/`）

### 1.1 `hash.h` — FNV-1a 哈希函数

**命名空间：** `skl::mics::util` / `URefl`

| 符号          | 类型                 | 说明                                            |
| ------------- | -------------------- | ----------------------------------------------- |
| `hash64_t`    | `uint64_t`           | 64 位哈希类型别名                               |
| `hash32_t`    | `uint32_t`           | 32 位哈希类型别名                               |
| `fnv1a(s, n)` | `constexpr hash64_t` | 对字节缓冲区 `s`（长度为 `n`）进行 FNV-1a 哈希  |
| `cstr64(s)`   | `constexpr hash64_t` | 对以 null 结尾的 C 字符串进行 FNV-1a 哈希       |
| `cstr32(s)`   | `constexpr hash32_t` | 对 C 字符串进行 32 位截断 FNV-1a 哈希           |
| `mix(a, b)`   | `constexpr hash64_t` | 哈希组合：`a ^ (b + MIX + (a << 6) + (a >> 2))` |
| `version(v)`  | `constexpr hash64_t` | `cstr64(v)` 的别名，用于版本字符串              |

**调用约定标签：**

```cpp
namespace skl::mics::util::cc {
    enum class tag : uint8_t {
        Cdecl      = 0,
        Stdcall    = 1,
        Fastcall   = 2,
        Vectorcall = 3
    };
}
```

**使用示例：**

```cpp
constexpr auto h = URefl::cstr64("MyType");           // 编译期哈希
constexpr auto combined = URefl::mix(h, URefl::cstr64("::field")); // 组合哈希
```

---

### 1.2 `type_hash.h` — 编译期类型 → 哈希映射

**命名空间：** `skl::mics::util`

| 符号                      | 类型                 | 说明                                              |
| ------------------------- | -------------------- | ------------------------------------------------- |
| `type_hash<T>()`          | `constexpr hash64_t` | 为类型 `T` 生成唯一的编译期哈希值                 |
| `type_tag<T>`             | struct               | 用户可通过 `STATIC_TYPE_TAG(T, tag)` 宏扩展的标签 |
| `STATIC_TYPE_TAG(T, tag)` | 宏                   | 为用户类型 `T` 注册自定义哈希标签                 |

**内置类型标签：** `void`、`bool`、`char`、`int8_t`、`uint8_t`、`int16_t`、`uint16_t`、`int32_t`、`uint32_t`、`long`、`unsigned long`、`int64_t`、`uint64_t`、`float`、`double`、`long double`、`char8_t`、`char16_t`、`char32_t`、`wchar_t`

**指针/引用派生规则：**

- `T*` → `mix(cstr64("p"), type_hash<T>)`
- `T&` → `mix(cstr64("l"), type_hash<T>)`
- `T&&` → `mix(cstr64("r"), type_hash<T>)`

**自定义类型注册：**

```cpp
struct MyStruct { int x; };
STATIC_TYPE_TAG(MyStruct, "MyStruct");
// type_hash<MyStruct>() 现在返回 cstr64("MyStruct")
```

---

### 1.3 `array.h` — 定长编译期数组

**命名空间：** `skl::mics::util` / `URefl`

`URefl::array<T, Count>` 是对 C 数组的最小聚合封装。它不使用分配器、不做边界检查、不依赖 `std::array`；所有操作都是 `constexpr`，适合承载内联的 TypeID 列表、方法签名列表和零基槽位表。

| 符号                                                    | 说明                                                                          |
| ------------------------------------------------------- | ----------------------------------------------------------------------------- |
| `array<T, Count = 0>`                                   | 聚合类型，公开成员 `T values[Count == 0 ? 1 : Count]`；`size()` 返回 `Count`  |
| `array{...}`                                            | 推导指引；从花括号列表推导元素类型 `T` 和元素个数                             |
| `array{}`                                               | 空形式的推导指引：`array<empty_element, 0>`                                   |
| `empty_element`                                         | 恒等比较的标签类型，供空 CTAD 形式使用                                        |
| `data()`                                                | 指向首元素的指针；在数组生命周期内有效                                        |
| `size()`                                                | `static constexpr size_t`，返回 `Count`                                       |
| `operator[](i)`                                         | 无边界检查的下标访问，提供 mutable / const 两个重载                           |
| `begin()` / `end()`                                     | 指针迭代器，提供 mutable / const 两个重载                                     |
| `operator==` / `operator!=`                             | `constexpr` 逐元素比较；要求 `T::operator==`                                  |
| `make_index_sequence<T, N, Start>(std::index_sequence)` | 按给定索引序列构造 `T{Start, Start + 1, ...}`                                 |
| `make_iota<T, N, Start = 1>()`                          | 构造 `T{Start, ..., Start + N - 1}`；默认起始值是 **1**，零基槽位需显式传 `0` |

**基本用法：**

```cpp
namespace URefl = skl::mics::util;

constexpr URefl::array<int, 3> a{1, 2, 3};
static_assert(a.size() == 3);
static_assert(a[1] == 2);

// CTAD 从列表推导类型。
constexpr auto b = URefl::array{1, 2, 3};   // array<int, 3>
static_assert(a == b);

// 空形式是 array<empty_element, 0>。
constexpr URefl::array empty{};
static_assert(empty.size() == 0);
static_assert(empty.data() != nullptr);   // 仍保留一个占位元素
```

`Count == 0` 时故意保留一个占位元素，而不是使用零长 C 数组：这样 `data()` 仍是有效指针，`begin() == end()`，而 `size()` 保持 `0`。对象在 `sizeof` 意义上仍然非空。

**用 `make_iota` 构造槽位表：**

```cpp
struct Slots {
    uint32_t area;
    uint32_t resize;
};

// 零基：{0, 1}。InterfaceProxy 的 Slot 表应使用这种形式。
constexpr Slots slots = URefl::make_iota<Slots, 2, 0>();
static_assert(slots.area == 0);
static_assert(slots.resize == 1);

// 默认从 1 开始：{1, 2}。
struct OneBased {
    uint32_t first;
    uint32_t second;
};
constexpr OneBased one_based = URefl::make_iota<OneBased, 2>();
static_assert(one_based.first == 1);
static_assert(one_based.second == 2);
```

`make_iota` 使用的是聚合初始化，而不是反射：`T` 必须是一个聚合类型，并且有 `N` 个可按字段顺序由生成值初始化的成员。它在声明点不会校验字段数量；数量不匹配会在聚合体实例化时报错。

**显式索引序列形式：**

`make_index_sequence<T, N, Start>(std::make_index_sequence<N>{})` 是底层操作，`make_iota` 只是便捷包装：

```cpp
constexpr Slots offset =
    URefl::make_index_sequence<Slots, 2, 10>(std::make_index_sequence<2>{});
static_assert(offset.area == 10);
static_assert(offset.resize == 11);
```

**典型用途：**

- 为 `method_signature` 提供内联的 `model::TypeId` 参数列表；
- 接口的签名表（`Traits::signatures`）；
- 类型化零基槽位表（`Traits::Slots` + `make_iota<Slots, N, 0>()`）；
- `constexpr` 代码中的小型定长查找表。

**限制：**

- `T` 必须是同一种类型；混合元素类型无法推导。
- 不支持扩容、分配器和边界检查；`operator[]` 刻意不检查。
- `make_iota` 要求目标类型是聚合，并且有足够的可初始化字段。
- `Start` 默认是 `1`（历史行为）；接口槽位应显式传 `0`。

---

### 1.4 `vector.h` — 不依赖 STL 的不可变容器

**命名空间：** `skl::mics::util`

`URefl::vector<T>` 是不可变、build-then-freeze 的容器。它是工具类型，不是 `std::vector` 的替代品，也不是运行时描述符的 ABI 载体（后者使用 `span`）。

| 约束            | 实现                                                        |
| --------------- | ----------------------------------------------------------- |
| 禁止默认构造    | `vector() = delete`                                         |
| 禁止拷贝        | 拷贝构造/赋值均 `= delete`                                  |
| 仅允许移动      | 移动构造/赋值（用于返回值）                                 |
| 唯一合法来源    | 通过 `vector_builder<T>` 友元工厂构建                       |
| 不可修改        | 所有成员函数均为 `const`，不提供修改接口                    |
| 分配            | 注入 `alloc_policy`；默认对齐 malloc/free                   |
| 外部持有/序列化 | `Util/Interop/StdVector.h`：`to_std(v)`、`make_vector(src)` |

`Util/Vector.h` 不依赖 STL，可用于 freestanding / `-fno-exceptions` 构建；`<vector>` 只出现在可选的 `Util/Interop/StdVector.h` 中。

**布局：** 四个字（`data`、`size`、`capacity`、`alloc_policy*`），64 位目标上 32 字节。保留 policy 指针，`release()` / `adopt()` 才能跨 policy 安全转移；不要把 `Buffer` 交给不同的 policy。

**主要 API：**

| 方法                | 返回值                | 说明                   |
| ------------------- | --------------------- | ---------------------- |
| `size()`            | `size_t`              | 元素个数               |
| `capacity()`        | `size_t`              | 分配容量               |
| `empty()`           | `bool`                | 是否为空               |
| `operator[](i)`     | `const T&`            | 下标访问（无边界检查） |
| `at(i)`             | `const T&`            | 下标访问（有边界检查） |
| `front()`           | `const T&`            | 第一个元素             |
| `back()`            | `const T&`            | 最后一个元素           |
| `data()`            | `const T*`            | 原始指针               |
| `allocator()`       | `const alloc_policy&` | 底层分配策略           |
| `begin()` / `end()` | `const T*`            | 迭代器（const-only）   |

**`vector_builder<T>`** — 可变构建器，唯一合法的 `vector` 构造来源：

| 方法                    | 说明                              |
| ----------------------- | --------------------------------- |
| `push_back(val)`        | 追加元素                          |
| `emplace_back(args...)` | 原位构造元素                      |
| `reserve(n)`            | 预留容量                          |
| `build() &&`            | 消费 builder，返回不可变 `vector` |
| `append(ptr, count)`    | 追加连续区间                      |

**工厂函数（interop 头）：**

| 函数                                 | 说明                                    |
| ------------------------------------ | --------------------------------------- |
| `make_vector(const std::vector<T>&)` | 从 `std::vector<T>` 构建不可变 `vector` |
| `make_vector(std::vector<T>&&)`      | 移动元素构建不可变 `vector`             |

**使用示例：**

```cpp
// 通过 builder 构建
URefl::vector_builder<int> b;
b.push_back(1);
b.push_back(2);
b.push_back(3);
URefl::vector<int> v = std::move(b).build();

// 只读访问
for (size_t i = 0; i < v.size(); ++i) {
    printf("%d\n", v[i]);
}

// 转换为 std::vector 进行外部操作
#include "SKL/MICS/Util/Interop/StdVector.h"
std::vector<int> sv = URefl::to_std(v);
sv.push_back(4);  // 对 std::vector 的修改不影响原始 v
```

---

### 1.5 `fn_hash.h` — 函数签名折叠哈希

**命名空间：** `skl::mics::util`

| 符号                                       | 类型                 | 说明                                                                      |
| ------------------------------------------ | -------------------- | ------------------------------------------------------------------------- |
| `compute_fn_hash<RetHash, ArgHashes...>()` | `constexpr hash64_t` | 将「返回类型哈希 + 参数类型哈希序列」折叠成不含调用约定的稳定函数签名哈希 |

函数签名折叠哈希的唯一核心：把函数签名折成不含调用约定的稳定哈希，作为两处手写算法的单一来源（single source of truth）。`skl::mics::ct::fn_traits` 与 ABIX 跨 DLL 反射层（`skl::abix::fn_sig`）共用：

- 调用方把各自的编译期类型哈希作为模板参数传入（静态反射传 `type_hash_v<Ret>` / `type_hash_v<Args>`）。
- 本函数**故意不**编码调用约定；调用约定由上层自行处理（如 ABIX 在调用后自行混入其 `cc::tag` 协议码）。

**使用示例：**

```cpp
constexpr auto h = URefl::compute_fn_hash<URefl::type_hash_v<int>, URefl::type_hash_v<int>>();
```

---

## 2. 静态反射（`ct/`）

### 2.1 `config.h` — 核心类型定义

**命名空间：** `skl::mics::ct` / `SRefl`

| 符号                                | 类型      | 说明                                                   |
| ----------------------------------- | --------- | ------------------------------------------------------ |
| `template_depth`                    | `uint8_t` | 模板递归深度计数器别名                                 |
| `template_constants`                | `uint8_t` | 模板常量值别名                                         |
| `type_list<Args...>`                | struct    | 异构类型列表，`count = sizeof...(Args)`                |
| `empty_list`                        | 类型别名  | `type_list<>`                                          |
| `is_type_list_of<T>`                | trait     | 若 `T` 是 `type_list<...>`，则 `::value` 为 `true`     |
| `is_virtual_base_of<Base, Derived>` | trait     | 检测虚基类关系                                         |
| `MAX_TEMPLATE_DEPTH`                | 宏        | 默认：`std::numeric_limits<template_depth>::max()`     |
| `MAX_TEMPLATE_CONSTANTS`            | 宏        | 默认：`std::numeric_limits<template_constants>::max()` |

---

### 2.2 `template_string.h` — 非类型模板字符串

**命名空间：** `skl::mics::ct`

编译期字符串作为非类型模板参数（C++20 `__cpp_nontype_template_args`）。

| 宏                                       | 说明                           |
| ---------------------------------------- | ------------------------------ |
| `SKL_DEFAULT_TEMPLATE_STRING(name, str)` | 带默认值声明                   |
| `SKL_NORMAL_TEMPLATE_STRING(name)`       | 不带默认值声明                 |
| `SKL_MAKE_TEMPLATE_STRING(str)`          | 将字符串字面量作为模板参数传递 |
| `SKL_TEMPLATE_STRING_SUPPORTED`          | 编译器支持时为 `1`，否则为 `0` |

**回退方案：** 当 `SKL_TEMPLATE_STRING_SUPPORTED == 0` 时，使用 `const char*` 并以 `nullptr` 为默认值。

```cpp
template<SKL_NORMAL_TEMPLATE_STRING(Name)>
struct my_trait {
    static constexpr auto name = NameAccessor<Name>();
};
// 用法：my_trait<SKL_MAKE_TEMPLATE_STRING("hello")>
```

---

### 2.3 `fp.h` / `base_fp.h` — 类型列表函数式编程

**命名空间：** `skl::mics::ct::fp`

一个编译期函数式编程库，操作对象为 `type_list<...>`。

#### 元素访问

| 操作           | 签名                     | 说明                     |
| -------------- | ------------------------ | ------------------------ |
| `nth<List, N>` | `using = type`           | 第 N 个元素（从 0 开始） |
| `head<List>`   | `using = type`           | 第一个元素               |
| `tail<List>`   | `using = type`           | 最后一个元素             |
| `other<List>`  | `using = type_list<...>` | 除第一个外的所有元素     |

#### 修改操作

| 操作                   | 签名                            | 说明              |
| ---------------------- | ------------------------------- | ----------------- |
| `push_front<List, T>`  | `using = type_list<T, Args...>` | 在头部插入 `T`    |
| `push_back<List, T>`   | `using = type_list<Args..., T>` | 在尾部追加 `T`    |
| `pop_front<List>`      | `using = type_list<...>`        | 移除第一个元素    |
| `pop_back<List>`       | `using = type_list<...>`        | 移除最后一个元素  |
| `concat<Lists...>`     | `using = type_list<...>`        | 连接多个列表      |
| `remove<List, Target>` | `using = type_list<...>`        | 移除所有 `Target` |

#### 查询与统计

| 操作                       | 签名                           | 说明                              |
| -------------------------- | ------------------------------ | --------------------------------- |
| `size<List>`               | `constexpr template_constants` | 元素个数                          |
| `count<List, F>`           | `constexpr template_constants` | 统计满足 `F<T>::value` 的元素个数 |
| `find_index<List, Target>` | `constexpr signed`             | `Target` 的索引，未找到返回 `-1`  |

#### 高阶操作

| 操作                        | 签名                     | 说明                                  |
| --------------------------- | ------------------------ | ------------------------------------- |
| `map<List, F, T>`           | `using = type_list<...>` | 将满足 `F<T>::value` 的元素替换为 `T` |
| `transform<F, List>`        | `using = type_list<...>` | 对每个元素应用 `F<T>::type`           |
| `flat_map<F, List>`         | `using = type_list<...>` | 应用 `F<T>::type` 并展平              |
| `filter<List, F>`           | `using = type_list<...>` | 保留满足 `F<T>::value` 的元素         |
| `filter_args<List, F, Arg>` | `using = type_list<...>` | 带额外参数的过滤                      |
| `fold<List, Init, Func>`    | `using = type`           | 使用 `Func<Acc, T>::type` 左折叠      |
| `unique<List>`              | `using = type_list<...>` | 去重，保留首次出现                    |

**使用示例：**

```cpp
using List = type_list<int, char, double, int>;
using Filtered = fp::filter<List, std::is_integral>;    // type_list<int, char, int>
using Unique = fp::unique<Filtered>;                      // type_list<int, char, int>
constexpr auto n = fp::size<Unique>;                      // 2
```

---

### 2.4 `var_traits.h` — 变量/字段萃取

**命名空间：** `skl::mics::ct`

| 符号                           | 说明                                                                 |
| ------------------------------ | -------------------------------------------------------------------- |
| `var_type<T>`                  | 基础：`type = T`，`var_ptr = T*`                                     |
| `var_type<T Class::*>`         | 成员指针：`m_var_ptr = T Class::*`，`class_t = Class`，`type = T`    |
| `__base_var_traits<T, Name>`   | `name`、`is_const()`、`is_volatile()`、`is_const_v`、`is_volatile_v` |
| `var_traits<T, Name>`          | 自由/静态变量：`is_member = false`                                   |
| `var_traits<T Class::*, Name>` | 成员变量：`is_member = false`（指针以值形式存储）                    |

---

### 2.5 `fn_traits.h` — 函数/方法萃取

**命名空间：** `skl::mics::ct`

| 符号                                       | 说明                                                                                           |
| ------------------------------------------ | ---------------------------------------------------------------------------------------------- |
| `fn_type<Signature>`                       | 提取 `ret_t`、`class_t`、`args_t`（作为 `std::tuple`）、`is_variadic`                          |
| `__base_fn_traits<Signature, Class, Name>` | `name`、`is_member`、`is_static`、`params_count`、`hash`、`is_variadic`                        |
| `fn_traits<Signature, Class, Name>`        | 完整萃取，含 `fn_ptr`/`m_fn_ptr`、`modifie`、`signature_hash`、`qualified_hash`、`is_variadic` |

**`hash` 与 `qualified_hash`：** `hash`（同时以 `signature_hash` 暴露）是由返回类型和具名参数类型计算的 ABI 风格签名哈希，C 风格可变参数会额外混入 `variadic` 标记；它故意不含调用约定。`qualified_hash` 额外混入 `modifie`（cv/ref/noexcept/variadic），并在成员函数的类已用 `STATIC_TYPE_TAG` 注册时混入类哈希。需要唯一函数类型标识时用 `qualified_hash`；需要 ABI 签名标识时用 `hash`。

**可变参数：** 对 `Ret(Args..., ...)`，`params_count` 是 `sizeof...(Args)`（仅具名参数），`is_variadic` 为 `true`，`modifie` 中会置 `SREFL_VARIADIC` 位。`Ret(...)` 视为没有具名参数的可变参数函数，`params_count == 0`。

**仍存在的限制：** 调用约定（`__stdcall`、`__fastcall` 等）未编码；`virtual`、`constexpr`、`consteval`、`inline`、`static`、`explicit`、`override`、`final` 等非类型说明符不在 `decltype(&T::fn)` 中，这些 traits 无法恢复。需要时请使用注册元数据或 C++26 反射。

**`fn_qualify` 位掩码常量：**

| 常量             | 值     | 含义                  |
| ---------------- | ------ | --------------------- |
| `SREFL_NOTHING`  | `0x00` | 无修饰符              |
| `SREFL_NOEXCEPT` | `0x01` | `noexcept`            |
| `SREFL_CONST`    | `0x02` | `const`               |
| `SREFL_VOLATILE` | `0x04` | `volatile`            |
| `SREFL_CV`       | `0x06` | `const volatile`      |
| `SREFL_LVALUE`   | `0x08` | `&`（左值引用限定）   |
| `SREFL_RVALUE`   | `0x10` | `&&`（右值引用限定）  |
| `SREFL_VARIADIC` | `0x20` | C 风格 `...` 可变参数 |

**宏辅助：**

- `SREFL_FNT_HELP(fn, ...)` — 解析成员函数指针类型，支持可选的类上下文

**使用示例：**

```cpp
using Traits = fn_traits<decltype(&MyClass::method), MyClass, SKL_MAKE_TEMPLATE_STRING("method")>;
static_assert(Traits::is_member);
static_assert(Traits::params_count == 2);
constexpr auto h = Traits::hash;             // ABI 签名哈希
constexpr auto t = Traits::qualified_hash;   // 唯一函数类型标识
```

---

### 2.6 `enum_traits.h` — 枚举萃取

**命名空间：** `skl::mics::ct`

| 符号                | 说明                                                   |
| ------------------- | ------------------------------------------------------ |
| `is_scoped_enum<E>` | 对于 `enum class`，`::value` 为 `true`                 |
| `is_normal_enum<E>` | 对于普通 `enum`，`::value` 为 `true`                   |
| `enum_type<E>`      | `type = E`，`underlying_t = std::underlying_type_t<E>` |
| `enum_traits<E>`    | `list`（静态 `std::map<E, string_view>`）、`is_scoped` |

**使用示例：**

```cpp
enum class Color { Red, Green, Blue };
// 注册枚举值：
enum_traits<Color>::list = {
    {Color::Red, "Red"},
    {Color::Green, "Green"},
    {Color::Blue, "Blue"}
};
static_assert(enum_traits<Color>::is_scoped);
```

---

### 2.7 `base_reflect.h` — 统一字段萃取

**命名空间：** `skl::mics::ct`

| 符号                                        | 说明                                                                                 |
| ------------------------------------------- | ------------------------------------------------------------------------------------ |
| `Kind`                                      | `enum`：`FreeOrStatic_Var`、`FreeOrStatic_Fn`、`NonStaticMem_Var`、`NonStaticMem_Fn` |
| `is_Kind<T>()`                              | `consteval Kind` — 分类指针类型                                                      |
| `__base_field_traits<T, Kind, Class, Name>` | 所有字段类型的统一基类                                                               |

**`__base_field_traits` 成员（所有特化的并集）：**

- `is_member()`、`is_function()`、`is_variable()`、`is_static()`
- `is_const()`、`is_volatile()`、`is_lvalue()`、`is_rvalue()`、`is_noexcept()`、`is_variadic()`
- `params_count()`（仅函数）
- `_ptr` — 实际的指针值

现在所有分支都暴露同一组查询。对 `FreeOrStatic_*`，`is_static()` 表示“不是非静态实例成员”；自由实体和静态成员实体都返回 `true`，只能由注册点区分。

---

### 2.8 `reflect.h` — 公共 API

**命名空间：** `skl::mics::ct`

| 符号                                         | 说明                                                    |
| -------------------------------------------- | ------------------------------------------------------- |
| `NOT<F, Args...>`                            | `constexpr bool` — 对 `F<Args...>::value` 取反          |
| `TypeInfo<T>`                                | 主模板（为每个已注册类型特化）                          |
| `is_type_list<T>`                            | trait：若 `T` 是 `type_list`，则 `::value` 为 `true`    |
| `cv_combinations<T>` / `ref_combinations<T>` | 生成 cv 限定/引用限定变体的 `type_list`                 |
| `strip_prefix(name, prefix)`                 | 从 `string_view` 中移除前缀（无模板字符串时的回退方案） |
| `field_traits<T, Class, Name>`               | 面向用户的字段萃取（继承自 `__base_field_traits`）      |
| `type_info<T>()`                             | `consteval` — 返回 `TypeInfo<T>{}`                      |

**`field_traits` 成员：**

- `getName()` — 运行时名称访问
- `from_TempName()` — 来自模板参数的 `consteval` 名称
- `_ptr` — 指向字段/方法的实际指针

**使用示例：**

```cpp
constexpr auto ft = field_traits<decltype(&Person::name), Person, SKL_MAKE_TEMPLATE_STRING("name")>{&Person::name};
auto name = ft.getName();                       // "name"
auto tmp = ft.from_TempName();                  // "name"（编译期）

constexpr auto info = type_info<Person>();
// SRefl::TypeInfo<Person> 提供 Registry::_member 命名成员；
// .fields / .methods / .bases 属于 DRefl::TypeInfo（运行时描述符）。
```

---

## 3. 注册宏（静态反射）

### 简化宏（推荐使用）

| 宏                         | 说明                         |
| -------------------------- | ---------------------------- |
| `RFS_CLASS(ClassName)`     | 开始对象注册，声明 `class_t` |
| `SKL_RFS_PROPERTY(member)` | 注册成员（默认自动注册）     |
| `RFS_CLASS_END()`          | 结束注册块                   |

### 旧版宏（向后兼容）

| 宏                                                     | 说明                                        |
| ------------------------------------------------------ | ------------------------------------------- |
| `SKL_RFS_OBJ_BEGIN(ClassName)`                         | 开始对象注册，声明 `class_t`                |
| `RFS_OBJ_MEM(member)`                                  | 注册成员（默认自动注册）                    |
| `RFS_OBJ_REG(member)`                                  | 显式注册成员                                |
| `RFS_OBJ_REG_TEM(member)`                              | 基于模板的显式注册                          |
| `SKL_RFS_OBJ_END()`                                    | 结束注册块                                  |
| `ENABLE_REFLECT_SKIP`                                  | 定义后禁用 `RFS_OBJ_MEM` 的自动注册         |
| `REFLECT_DEFAULT_REGISTER` / `RELECT_DEFAULT_REGISTER` | 在 `ENABLE_REFLECT_SKIP` 模式下恢复默认注册 |

### 自由/静态实体（静态反射）

| 宏                            | 说明                                                                 |
| ----------------------------- | -------------------------------------------------------------------- |
| `SKL_RFS_NOR_VAR(VAR)`        | 注册自由/静态变量；用于静态反射时变量必须是常量表达式                |
| `SKL_RFS_NOR_FN(FN)`          | 注册自由/静态函数，函数名从 `FN` 推导                                |
| `SKL_RFS_OVR_FN(FN, FN_TYPE)` | 显式给出函数类型/函数指针/成员函数指针，用于重载或类型不可推导的场景 |

`SKL_RFS_OVR_FN` 会通过 `normalize_fn_t` 把函数指针规范化为函数类型，并通过 `fn_class_t` 从成员函数指针恢复所属类，因此 `void(*)(int)`、`void(int)` 和 `int (S::*)(int)` 都可以直接使用。

### 映射关系

| 简化宏                | 旧版等价宏             |
| --------------------- | ---------------------- |
| `RFS_CLASS(T)`        | `SKL_RFS_OBJ_BEGIN(T)` |
| `SKL_RFS_PROPERTY(m)` | `RFS_OBJ_MEM(m)`       |
| `RFS_CLASS_END()`     | `SKL_RFS_OBJ_END()`    |

---

## 4. 全局别名

在根目录 `mics.h` 中定义：

```cpp
namespace SRefl = ::skl::mics::ct;     // 编译期静态反射
namespace DRefl = ::skl::mics::rt;     // 运行时动态反射
namespace URefl = ::skl::mics::util;   // ABI 稳定工具容器
```

这些提供了便捷的简写：

- `SRefl::type_info<T>()` — 静态反射入口
- `DRefl::Registry::instance()` — 动态反射入口
- `URefl::vector<T>` — 不依赖 STL 的不可变容器
- `URefl::string_view` — 轻量字符串视图

---

## 5. C++26 `std::meta` 后端（可选）

默认关闭，宏后端保持 C++17 基线。启用：

```bash
cmake -S . -B build -DMICS_STD_REFLECTION=ON
```

GCC 16 需要 `-std=c++26 -freflection`；CMake 会探测 `<meta>`、`^^T` 和 `std::meta::members_of`，探测失败时回退宏后端。

公开 API（`skl::mics::ct`）：

| API                                                                                  | 说明                                                   |
| ------------------------------------------------------------------------------------ | ------------------------------------------------------ |
| `field_count<T>()` / `field_at<T, I>()` / `find_field<T>(name)`                      | 非静态数据成员的描述表，按声明序                       |
| `for_each_field<T>(f)`                                                               | 遍历可寻址的具名非静态数据成员，回调收到成员指针和名字 |
| `enumerator_count<E>()` / `enumerator_at<E, I>()` / `find_enumerator<E>()`           | 枚举值描述表                                           |
| `for_each_enumerator<E>(f)`                                                          | 遍历枚举值，回调收到枚举值和名字                       |
| `base_count<T>()` / `base_at<T, I>()` / `find_base<T>(name)` / `for_each_base<T>(f)` | 直接基类描述表                                         |
| `SKL_RFD_AUTO(T)` / `SKL_RFD_ENUM_AUTO(E)`                                           | 自动生成动态注册表（字段/基类/方法）                   |

当前限制：

- `SRefl::TypeInfo<T>::Registry::_x` 这种命名式访问仍只能由 `SKL_RFS_*` 宏生成。
- 只反射直接 public 成员；继承成员、匿名成员和静态数据成员不包含在内。具名位域会出现在 `field_table` 中，但 `for_each_field` 会跳过。
- `for_each_field` 会跳过位域和匿名成员；`field_table` 包含具名位域，但不包含不可命名的成员。
- 默认 public-only；私有/保护成员需要 unchecked 策略（尚未开放）。
- `SKL_RFD_AUTO` 注册 public、非模板、非可变参数的方法；可变参数、deleted、纯虚和特殊成员会被跳过。重载是独立条目；`find_method` 返回第一个，需要区分重载时请遍历 `methods`。
- 方法 invoker 要求调用方为每个具名参数提供一个 `void*`；默认参数不会自动填充。
- 同一二进制不要混用宏后端和 `std::meta` 后端，否则运行时注册表和 ODR 可能不一致。
- 自定义显示名（注解）暂未启用：GCC 16.2 的 `annotations_of(...).size()` 可用，但在 `consteval` 函数内迭代返回的 vector 不可靠；等编译器实现稳定后再开放。

编译时间与 object 大小测量见 [`std_reflection_benchmark_zh.md`](std_reflection_benchmark_zh.md)；该后端 **默认保持 OFF**。

重载方法可用 `RT/AutoReflect.h` 的 `find_method_by_return_type(type, name, id)` 或 `find_method_by_arity(type, name, count)` 选择；`find_method` 只返回第一个同名条目。

---

## 6. Compact 宏表（C++17/20）

`CT/Table.h` 提供了一种更便宜的遍历型 API，用于替代命名式 `Registry::_field`。表是同质的 `util::array`，元素为 `{name, member pointer}` 或 `{name, function pointer}`；不会为每个字段生成独立的 `field_traits` 类型和命名静态对象。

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

宏：

| 宏                                                                                                                                          | 说明       |
| ------------------------------------------------------------------------------------------------------------------------------------------- | ---------- |
| `SKL_RFS_TABLE_BEGIN(NAME)` / `SKL_RFS_TABLE_FIELD(TYPE, MEM)` / `SKL_RFS_TABLE_END()`                                                      | 同质字段表 |
| `SKL_RFS_METHOD_TABLE_BEGIN(NAME)` / `SKL_RFS_METHOD(TYPE, MEM)` / `SKL_RFS_METHOD_OVR(TYPE, MEM, PTR_TYPE)` / `SKL_RFS_METHOD_TABLE_END()` | 同质方法表 |
| `for_each_table_field(table, f)` / `for_each_table_method(table, f)`                                                                        | 遍历辅助   |

限制：

- 不同类型的字段需要分开建表；不同签名的方法也需要分开建表。
- 只支持非静态数据成员；静态数据成员和位域不支持。
- 重载方法使用 `SKL_RFS_METHOD_OVR` 并显式给出选中的指针类型。
- 这套 API 不替代 `Registry::_field`；它面向批量验证、序列化和工具场景。

### 富静态描述符

| 描述符                  | 字段                                                                                           |
| ----------------------- | ---------------------------------------------------------------------------------------------- |
| `field_descriptor`      | `name`、`offset`、`size`、`alignment`、`visibility`、`is_bit_field`、`bit_offset`、`bit_width` |
| `enumerator_descriptor` | `name`、`value`                                                                                |
| `base_descriptor`       | `name`、`offset`、`size`、`alignment`                                                          |

`field_table` 包含具名 public 位域及其 bit offset/width；`for_each_field` 会跳过位域，因为 `&[:member:]` 不可用。size/alignment 来自 `std::meta::size_of` / `alignment_of`。
