# 静态反射与工具类 API 参考

<p align="center">
  <a href="static_utils_api.md">English</a> · 中文
</p>

本文档介绍的是 `mcpp` 分支。编译期反射代码位于 `packages/comptime`（模块 `skl.mics.comptime`）中，而共享工具代码则位于 `packages/utils`（模块 `skl.mics.utils`）中。请导入顶层模块，各模块分区属于实现细节。

```cpp
import skl.mics.utils;
import skl.mics.comptime;
```

> **命名空间映射：** `skl::mics::ct` 为编译期反射的命名空间，`skl::mics::utils` 不存在（工具库对应的命名空间为 `skl::mics::utils`），而 `skl::mics::ct::fp` 则是类型列表功能层。

## 1. 工具库 (`skl.mics.utils`)

### 1.1 `:hash` — FNV-1a 哈希函数

**命名空间：** `skl::mics::utils`

| 符号          | 类型                 | 描述                                             |
| ------------- | -------------------- | ------------------------------------------------ |
| `hash64_t`    | `uint64_t`           | 64 位哈希类型的别名                              |
| `hash32_t`    | `uint32_t`           | 32 位哈希类型的别名                              |
| `fnv1a(s, n)` | `constexpr hash64_t` | 长度为 `n` 的字节缓冲区 `s` 的 FNV-1a 哈希值     |
| `cstr64(s)`   | `constexpr hash64_t` | 以空字符结尾的 C 字符串的 FNV-1a 哈希值          |
| `cstr32(s)`   | `constexpr hash32_t` | C 字符串的 32 位截断版 FNV-1a 哈希值             |
| `mix(a, b)`   | `constexpr hash64_t` | 哈希合并： `a ^ (b + MIX + (a << 6) + (a >> 2))` |
| `version(v)`  | `constexpr hash64_t` | `cstr64(v)` 的别名，用于处理版本字符串           |

MICS 不编码调用约定。调用约定属于 ABIX 所拥有的 ABI/loader 元数据（位于 `SKL/ABIX/Util/AbiHash.h` 中的 `skl::abix::cc::tag`）；`compute_fn_hash` 刻意不包含它。

```cpp
using namespace skl::mics::utils;

constexpr auto h = cstr64("MyType");
constexpr auto combined = mix(h, cstr64("::field"));
```

### 1.2 `:type.hash` — 编译期类型 → 哈希值

**命名空间：** `skl::mics::utils`

| 符号               | 类型                 | 描述                                 |
| ------------------ | -------------------- | ------------------------------------ |
| `type_hash<T>()`   | `constexpr hash64_t` | 为类型 `T` 生成稳定的编译期哈希值    |
| `type_hash_v<T>`   | `hash64_t`           | `type_hash<T>()` 的变量模板形式      |
| `type_tag<T>`      | struct               | 用户可扩展标签；特化它以注册类型 `T` |
| `integral_type<T>` | concept              | 排除 `bool` 和 `char` 的整数类型     |

该哈希体系覆盖以下类型：

- 按宽度与符号性划分的整数类型（`i8`/`u8` ... `i64`/`u64`），排除 `bool` 和 `char`；
- `void`、`bool`、`char`、`char8_t`、`char16_t`、`char32_t`、`wchar_t`；
- 按格式划分的浮点类型（`is_iec559`、尾数宽度及存储宽度），因此当格式不同时 `float`/`double`/`long double` 仍保持独立；
- 指针与引用，视为 `mix(cstr64("p"|"l"|"r"), type_hash<U>())`；
- 通过 `type_tag` 特化注册的用户类型。

对未注册的类、联合体、枚举、函数或成员指针类型使用 `type_hash<T>()` 会引发编译期错误。请先注册该类型：

```cpp
struct MyStruct { int x; };

template<>
struct skl::mics::utils::type_tag<MyStruct> {
    static constexpr bool defined = true;
    static constexpr skl::mics::utils::hash64_t value = skl::mics::utils::cstr64("MyStruct");
};

static_assert(skl::mics::utils::type_hash_v<MyStruct> == skl::mics::utils::cstr64("MyStruct"));
```

`packages/utils/modules/TypeHash.cppm` 中的 `STATIC_TYPE_TAG` 宏定义在模块单元内部，对 importer 不可见；请在用户代码中直接特化 `type_tag<T>`。

`type_hash128<T>()` 由运行时包提供，返回 128 位的 `skl::mics::rt::TypeId`；详情请参阅动态 API 文档。

### 1.3 `:array` — 固定大小的编译期数组

**命名空间：** `skl::mics::utils`

`array<T, Count>` 是基于 C 数组的最简聚合类型。它没有分配器、没有边界检查，也不依赖 `std::array`；所有操作均为 `constexpr`。

| 符号                                                    | 描述                                                                            |
| ------------------------------------------------------- | ------------------------------------------------------------------------------- |
| `array<T, Count = 0>`                                   | 具有公共 `T values[Count == 0 ? 1 : Count]` 的聚合类型；`size()` 返回 `Count`   |
| `array{...}`                                            | 推导指南：可从带花括号的列表中推导出 `T` 及元素数量                             |
| `array{}`                                               | 空形式的推导指南：`array<empty_element, 0>`                                     |
| `empty_element`                                         | 具有恒等比较属性的标签类型，用于空 CTAD 形式                                    |
| `data()`                                                | 指向第一个元素的指针；在数组生命周期内有效                                      |
| `size()`                                                | `static constexpr size_t`；返回 `Count`                                         |
| `operator[](i)`                                         | 未经检查的元素访问，提供可变与常量重载版本                                      |
| `begin()` / `end()`                                     | 指针迭代器，提供可变与常量重载版本                                              |
| `operator==` / `operator!=`                             | `constexpr` 的逐元素比较；需要 `T::operator==`                                  |
| `make_index_sequence<T, N, Start>(std::index_sequence)` | 为指定的索引序列构建 `T{Start, Start + 1, ...}`                                 |
| `make_iota<T, N, Start = 1>()`                          | 构建 `T{Start, ..., Start + N - 1}`；默认起始值为 **1**，如需零基索引则传入 `0` |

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

`Count == 0` 以一个占位元素的形式存储，而非零长度的 C 数组，因此 `data()` 仍为有效指针，`begin() == end()` 也同样有效。

`make_iota` 非常适用于零基索引表：

```cpp
struct Slots {
    uint32_t area;
    uint32_t resize;
};

constexpr Slots slots = utils::make_iota<Slots, 2, 0>();
static_assert(slots.area == 0);
static_assert(slots.resize == 1);
```

### 1.4 `:allocator` — 分配策略

**命名空间：** `skl::mics::utils`

分配策略是 MICS 容器唯一的扩展点。

| 符号                     | 描述                                                            |
| ------------------------ | --------------------------------------------------------------- |
| `allocate_fn`            | `void *(*)(size_t size, size_t align, void *context)`           |
| `deallocate_fn`          | `void (*)(void *ptr, void *context)`                            |
| `alloc_policy`           | `{ allocate, deallocate, context }`                             |
| `default_alloc_policy()` | 对齐的 `malloc`/`free` 分配策略；可通过内置函数在独立构建中使用 |
| `malloc_alloc_policy()`  | `default_alloc_policy()` 的别名                                 |

约定如下：

- `allocate` 返回与 `align`（2 的幂）对齐的存储空间，或返回 null。
- `deallocate` 接收 `allocate` 返回的指针以及相同的 `context` 参数；它必须将 null 视为 no-op。
- `context` 的生命周期必须长于使用该策略进行的所有分配操作。

### 1.5 `:vector` — 无 STL 的不可变容器

**命名空间：** `skl::mics::utils`

`vector<T>` 是一种不可变、构建后即冻结的容器。它仅作为工具使用，既不能替代 `std::vector`，也不作为运行时描述符的 ABI 载体（此类用途请使用 `span`）。

| 约束条件             | 实现方式                                                            |
| -------------------- | ------------------------------------------------------------------- |
| 无默认构造函数       | 使用 `vector() = delete`                                            |
| 不支持复制           | 复制构造函数与赋值操作均为 `= delete`                               |
| 仅支持移动操作       | 仅提供移动构造函数与移动赋值操作                                    |
| 仅有一个合法构造来源 | 通过 `vector_builder<T>` 友元工厂函数进行构造                       |
| 完全不可变           | 所有成员函数均为 `const`，无任何修改接口                            |
| 内存分配             | 通过注入的 `alloc_policy` 完成；默认使用对齐的 malloc/free          |
| 外部存储/序列化      | 通过 `:interop.std.vector` 实现：`to_std(v)`、`make_vector(source)` |

其布局为四个字长（word：`data`、`size`、`capacity`、`alloc_policy*`），在 64 位目标平台上占 32 字节。策略指针使得 `release()` / `adopt()` 能在不同策略边界间安全使用。

主要 API 接口如下：

| 方法                | 返回值                | 描述                     |
| ------------------- | --------------------- | ------------------------ |
| `size()`            | `size_t`              | 元素数量                 |
| `capacity()`        | `size_t`              | 已分配的容量             |
| `empty()`           | `bool`                | 是否为空                 |
| `operator[](i)`     | `const T&`            | 下标访问（无边界检查）   |
| `at(i)`             | `const T&`            | 下标访问（带边界检查）   |
| `front()`           | `const T&`            | 第一个元素               |
| `back()`            | `const T&`            | 最后一个元素             |
| `data()`            | `const T*`            | 原始指针                 |
| `allocator()`       | `const alloc_policy&` | 所使用的底层分配策略     |
| `begin()` / `end()` | `const T*`            | 迭代器（仅支持常量访问） |

`vector_builder<T>` 是用于构建 `vector` 的可变构建器，也是唯一的合法构造来源：

| 方法                    | 描述                                      |
| ----------------------- | ----------------------------------------- |
| `push_back(val)`        | 追加元素                                  |
| `emplace_back(args...)` | 在原位置构造元素                          |
| `reserve(n)`            | 预留容量                                  |
| `build() &&`            | 使用构建器完成构造，返回不可变的 `vector` |
| `append(ptr, count)`    | 追加一个连续的范围                        |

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

### 1.6 `:string.view` — 轻量级字符串视图

**命名空间：** `skl::mics::utils`

`string_view` 是一种非所有权的 `{ const char*, size_t }` 对，支持 `constexpr` 方式的访问与比较操作。

| 方法                                 | 描述                                 |
| ------------------------------------ | ------------------------------------ |
| `string_view()`                      | 空视图                               |
| `string_view(const char (&)[N])`     | 对字符串字面量的视图，长度为 `N - 1` |
| `string_view(const char*, size_t)`   | 对缓冲区的视图                       |
| `string_view(const char*)`           | 对以空字符结尾的字符串的视图         |
| `data()` / `size()` / `empty()`      | 访问器                               |
| `operator==` / `operator<`           | 字典序比较                           |
| `substr(pos)` / `substr(pos, count)` | 子视图                               |

可选的 `:interop.std.string_view` 模块分区可提供 `from_std(std::string_view)` 和 `to_std(string_view)`。

### 1.7 `:span` — 借用的连续视图

**命名空间：** `skl::mics::utils`

`span<T>` 是一种刻意采用 C ABI 风格的借用视图：仅包含两个字长（word），无所有权且不可修改。其布局对应于 `abix_span` 风格的描述符。

| 成员                            | 描述                 |
| ------------------------------- | -------------------- |
| `span()`                        | 空视图               |
| `span(T*, size_t)`              | 基于指针与计数的视图 |
| `span(T (&)[N])`                | 基于 C 数组的视图    |
| `data()` / `size()` / `empty()` | 访问器               |
| `begin()` / `end()`             | 指针迭代器           |
| `operator[](i)`                 | 未经检查的直接访问   |
| `first(count)`                  | 前缀视图             |

`as_span` 能够适配任何通过 `data()` 和 `size()` 接口暴露的连续范围，并基于 `span_source` 概念实现相关功能：

```cpp
template<class R>
concept span_source = requires(R &range) {
    { *range.data() };
    { range.size() } -> std::convertible_to<size_t>;
};
```

其重载版本支持左值范围、`const` 范围、C 数组、指针/计数对以及现有的 span 对象。若传递临时范围，相应的重载函数会被删除，从而确保返回的 span 不会悬空：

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

`std::vector`、`std::array`、`mics::utils::vector`、ETL/EASTL 向量以及 C 数组均通过结构而非类型身份进行操作。`std::deque` 则不支持此类操作。

### 1.8 `:fn.hash` — 函数签名折叠哈希

**命名空间：** `skl::mics::utils`

| 符号                                       | 类型                 | 描述                                                             |
| ------------------------------------------ | -------------------- | ---------------------------------------------------------------- |
| `compute_fn_hash<RetHash, ArgHashes...>()` | `constexpr hash64_t` | 将返回类型哈希以及一系列参数类型哈希折叠为一个稳定的函数签名哈希 |

该机制是用于将函数签名折叠为哈希值的唯一权威来源，且刻意排除了调用约定编码。MICS `skl::mics::ct::fn_traits` 会使用此机制；ABIX 则在 `SKL/ABIX/Util/AbiHash.h` 中保留了完全相同的副本，用于跨 DLL 的签名层处理，并通过 golden 测试进行保护。

```cpp
constexpr auto h = utils::compute_fn_hash<utils::type_hash_v<int>, utils::type_hash_v<int>>();
```

### 1.9 STL 互操作模块分区

`skl.mics.utils` 提供了两个可选的模块分区：

| 模块分区                   | 内容                                                                                              |
| -------------------------- | ------------------------------------------------------------------------------------------------- |
| `:interop.std.string_view` | `from_std(std::string_view)`, `to_std(string_view)`                                               |
| `:interop.std.vector`      | `to_std(const vector<T>&)`, `make_vector(const std::vector<T>&)`, `make_vector(std::vector<T>&&)` |

STL 的边界位于这些模块分区中，而非核心容器内部，因此 freestanding 构建或 `-fno-exceptions` 构建方式无需引入 `<vector>`，即可直接使用 `vector<T>`。

## 2. 编译期反射 (`skl.mics.comptime`)

### 2.1 `:config` — 核心类型定义

**命名空间：** `skl::mics::ct`

| 符号                                | 类型       | 描述                                               |
| ----------------------------------- | ---------- | -------------------------------------------------- |
| `template_depth`                    | `uint8_t`  | 模板递归深度计数器的别名                           |
| `template_constants`                | `uint8_t`  | 模板常量值的别名                                   |
| `type_list<Args...>`                | struct     | 异构类型列表，`count = sizeof...(Args)`            |
| `empty_list`                        | type alias | `type_list<>`                                      |
| `is_type_list_of<T>`                | trait      | 若 `T` 为 `type_list<...>`，则 `::value` 为 `true` |
| `is_type_list_of_v<T>`              | `bool`     | 变量模板形式                                       |
| `is_virtual_base_of<Base, Derived>` | trait      | 用于检测虚拟基类之间的关系                         |
| `MAX_TEMPLATE_DEPTH`                | 内部宏     | `:config` 中的编译定义，不导出给 importer          |
| `MAX_TEMPLATE_CONSTANTS`            | 内部宏     | `:config` 中的编译定义，不导出给 importer          |

`is_virtual_base_of` 在可用时使用 `__builtin_is_virtual_base_of`；否则退而采用受 `requires` 约束的转换检查。

### 2.2 `:traits.string` — 非类型模板字符串

**命名空间：** `skl::mics::ct` `template_string<N>` 用于将字符串字面量存储为非类型模板参数。`N` 包含结尾空字符，且必须不超过 32（因此内容最多 31 个字符）。

| 符号                      | 描述                                                  |
| ------------------------- | ----------------------------------------------------- |
| `template_string<N>`      | 非类型模板字符串；由 `const char (&)[N]` 构建         |
| `template_string::data()` | `consteval const char*`                               |
| `template_string::size()` | `consteval uint8_t`、`N - 1`                          |
| `NameAccessor<Name>()`    | 用于 `template_string` 参数的 `consteval const char*` |

```cpp
template<skl::mics::ct::template_string Name>
struct my_trait {
    static constexpr auto name = Name;
};

using traits = my_trait<"hello">;
static_assert(traits::name.size() == 5);
```

### 2.3 `:fp.base` / `:fp` — 类型列表函数式编程

**命名空间：** `skl::mics::ct::fp` 基于 `type_list<...>` 构建的编译期函数式编程层。`:fp.base` 中包含了相应的实现结构体（`base_*`）；而 `:fp` 则负责导出面向用户的别名。

#### 元素访问

| 操作           | 签名                     | 描述                         |
| -------------- | ------------------------ | ---------------------------- |
| `nth<List, N>` | `using = type`           | 第 N 个元素（从 0 开始计数） |
| `head<List>`   | `using = type`           | 第一个元素                   |
| `tail<List>`   | `using = type`           | 最后一个元素                 |
| `other<List>`  | `using = type_list<...>` | 除第一个元素外的所有元素     |

`nth` 通过 `std::tuple_element_t` 和受约束的偏特化实现；索引超出范围时会导致编译期错误。

#### 修改

| 操作                   | 签名                           | 描述                                  |
| ---------------------- | ------------------------------ | ------------------------------------- |
| `push_front<List, T>`  | `using = base_push_front<...>` | 在开头插入 `T`；使用时追加 `::type`   |
| `push_back<List, T>`   | `using = base_push_back<...>`  | 在末尾追加 `T`；使用时追加 `::type`   |
| `pop_front<List>`      | `using = base_pop_front<...>`  | 删除第一个元素；使用时追加 `::type`   |
| `pop_back<List>`       | `using = base_pop_back<...>`   | 删除最后一个元素；使用时追加 `::type` |
| `concat<Lists...>`     | `using = base_concat<...>`     | 连接多个列表；使用时追加 `::type`     |
| `remove<List, Target>` | `using = type_list<...>`       | 删除所有 `Target` 出现                |

#### 查询与统计信息

| 操作                       | 签名                           | 描述                                      |
| -------------------------- | ------------------------------ | ----------------------------------------- |
| `size<List>`               | `constexpr template_constants` | 元素数量                                  |
| `count<List, F>`           | `constexpr template_constants` | 统计满足 `F<T>::value` 条件的元素数量     |
| `find_index<List, Target>` | `constexpr signed`             | `Target` 的索引；若未找到则会导致编译错误 |

`count` 使用折叠表达式；`find_index` 在 `constexpr` 函数中对整个参数包只扫描一次，而不是对每个元素递归展开一层 `type_list`。

#### 高阶操作

| 操作类型                    | 签名                     | 描述                                     |
| --------------------------- | ------------------------ | ---------------------------------------- |
| `map<List, F, T>`           | `using = type_list<...>` | 用 `T` 替换 `F<T>::value` 所在位置的元素 |
| `transform<F, List>`        | `using = type_list<...>` | 对每个元素应用 `F<T>::type`              |
| `flat_map<F, List>`         | `using = type_list<...>` | 应用 `F<T>::type` 并进行展平处理         |
| `filter<List, F>`           | `using = type_list<...>` | 保留 `F<T>::value` 所在位置的元素        |
| `filter_args<List, F, Arg>` | `using = type_list<...>` | 使用额外参数进行过滤                     |
| `fold<List, Init, Func>`    | `using = type`           | 使用 `Func<Acc, T>::type` 进行左折叠操作 |
| `unique<List>`              | `using = type_list<...>` | 移除重复的类型                           |

`unique` 使用递归实现。它能删除重复项，但存在重复项时不会保留源代码中的顺序；请勿依赖处理后列表的顺序。

```cpp
using List = skl::mics::ct::type_list<int, char, double, int>;
using Filtered = skl::mics::ct::fp::filter<List, std::is_integral>;
using Unique = skl::mics::ct::fp::unique<Filtered>;
constexpr auto n = skl::mics::ct::fp::size<Unique>;
```

### 2.4 `:traits.variable` — 变量/字段萃取

**命名空间：** `skl::mics::ct`

| 符号                           | 描述                                                                 |
| ------------------------------ | -------------------------------------------------------------------- |
| `var_type<T>`                  | 基础类型：`type = T`、`var_ptr = T*`                                 |
| `var_type<T Class::*>`         | 成员指针：`m_var_ptr = T Class::*`、`class_t = Class`、`type = T`    |
| `__base_var_traits<T, Name>`   | `name`、`is_const()`、`is_volatile()`、`is_const_v`、`is_volatile_v` |
| `var_traits<T, Name>`          | 自由/静态变量：`is_member = false`                                   |
| `var_traits<T Class::*, Name>` | 成员变量：可使用 `is_member = false`、`m_var_ptr` 以及 `class_t`     |

第二个模板参数是直接的 `template_string`，而非宏。

```cpp
using traits = skl::mics::ct::var_traits<int, "value">;
static_assert(traits::name.size() == 5);
```

### 2.5 `:traits.function` — 函数/方法萃取

**命名空间：** `skl::mics::ct`

| 符号                                       | 描述                                                                                              |
| ------------------------------------------ | ------------------------------------------------------------------------------------------------- |
| `function_type<T>`                         | 概念：`T` 表示函数类型、函数指针或成员函数指针                                                    |
| `fn_type<Signature, Class = void>`         | 提取 `ret_t`、`class_t`、`args_t`（以 `std::tuple` 的形式）、`is_variadic`                        |
| `__base_fn_traits<Signature, Class, Name>` | `name`、`is_member`、`is_static`、`params_count`、`hash`、`is_variadic`                           |
| `fn_traits<Signature, Class, Name>`        | 包含 `fn_ptr`/`m_fn_ptr`、`modifie`、`signature_hash`、`qualified_hash`、`is_variadic` 的完整萃取 |

`fn_type`、`__base_fn_traits` 以及 `fn_traits` 这些主模板均包含一个 `static_assert(function_type<T>, ...)`。对于不受支持的 `T`，系统会输出易于理解的约束错误信息，而不会报类型不完整的错误。由于这些限定符无法通过概念进行抽象，因此 24 种 cv/ref/noexcept 特化版本仍需通过宏来生成。**`hash` 和 `qualified_hash`：** `hash`（同时也以 `signature_hash` 的形式呈现）是根据返回类型及命名参数类型计算得出的、具有 ABI 风格的签名哈希值；对于 C 语言风格的可变参数，还会额外添加 `variadic` 标记；该哈希值刻意排除了调用约定信息。而 `qualified_hash` 则会将 `modifie`（包括 cv/ref/noexcept/variadic 等属性）以及那些所属类已有 `type_tag` 特化的成员函数的类哈希值结合在一起。当需要唯一的函数类型标识时，请使用 `qualified_hash`；当需要 ABI 签名标识时，则请使用 `hash`。**可变参数函数：** 对于 `Ret(Args..., ...)`，`params_count` 等同于 `sizeof...(Args)`（仅限命名参数），而 `is_variadic` 则等同于 `true`；同时，`SREFL_VARIADIC` 位会在 `modifie` 中被置位。`Ret(...)` 在处理时被视为带有 `params_count == 0` 的可变参数函数。**剩余限制：** 调用约定（`__stdcall`、`__fastcall` 等）未被编码；而 `virtual`、`constexpr`、`consteval`、`inline`、`static`、`explicit`、`override` 以及 `final` 这类非类型说明符并不属于 `decltype(&T::fn)` 的范畴，因此这些萃取无法恢复这些信息。对于这类需求，应使用注册元数据或 C++26 反射机制来解决。**`fn_qualify` 位掩码常量：**

| 常量             | 值     | 含义                        |
| ---------------- | ------ | --------------------------- |
| `SREFL_NOTHING`  | `0x00` | 无任何限定条件              |
| `SREFL_NOEXCEPT` | `0x01` | `noexcept`                  |
| `SREFL_CONST`    | `0x02` | `const`                     |
| `SREFL_VOLATILE` | `0x04` | `volatile`                  |
| `SREFL_CV`       | `0x06` | `const volatile`            |
| `SREFL_LVALUE`   | `0x08` | `&`（带 lvalue-ref 限定）   |
| `SREFL_RVALUE`   | `0x10` | `&&`（带 rvalue-ref 限定）  |
| `SREFL_VARIADIC` | `0x20` | C 风格的 `...` 可变参数形式 |

```cpp
struct MyClass {
    int method(int value) const &;
};

using Traits = skl::mics::ct::fn_traits<decltype(&MyClass::method), MyClass, "method">;
static_assert(Traits::is_member);
static_assert(Traits::params_count == 1);
static_assert((Traits::modifie & skl::mics::ct::fn_qualify::SREFL_CONST) != 0);
```

### 2.6 `:traits.enumerate` — 枚举萃取

**命名空间：** `skl::mics::ct`

| 符号                | 描述                                                   |
| ------------------- | ------------------------------------------------------ |
| `enumeration<E>`    | 概念：`std::is_enum_v<E>`                              |
| `is_scoped_enum<E>` | `::value` 对于 `enum class` 为 `true`                  |
| `is_normal_enum<E>` | 对于普通的 `enum`，`::value` 即为 `true`               |
| `enum_type<E>`      | `type = E`、`underlying_t = std::underlying_type_t<E>` |
| `enum_traits<E>`    | `Entry`、`is_scoped`                                   |

`enum_type` 和 `enum_traits` 受 `enumeration` 约束；为非枚举类型命名会触发约束失败。`enum_traits<E>::Entry` 为普通的 `{ E value; utils::string_view name; }` 结构体。MICS 不拥有全局枚举值表；如需使用，可自行创建一个 `utils::array<Entry, N>`（或其他连续的存储容器）。

```cpp
enum class Color : std::uint8_t { red, green };

using traits = skl::mics::ct::enum_traits<Color>;
static_assert(traits::is_scoped);
static_assert(std::is_same_v<traits::underlying_t, std::uint8_t>);
```

### 2.7 `:refl.base` — 统一字段萃取

**命名空间：** `skl::mics::ct`

| 符号                                        | 描述                                                                                 |
| ------------------------------------------- | ------------------------------------------------------------------------------------ |
| `Kind`                                      | `enum`: `FreeOrStatic_Var`, `FreeOrStatic_Fn`, `NonStaticMem_Var`, `NonStaticMem_Fn` |
| `is_Kind<T>()`                              | `consteval Kind` — 用于对指针类型进行分类                                            |
| `__base_field_traits<T, Kind, Class, Name>` | 所有字段类型的统一基础                                                               |

`__base_field_traits` 成员（所有特化版本的并集）：

- `is_member()`、`is_function()`、`is_variable()`、`is_static()`
- `is_const()`、`is_volatile()`、`is_lvalue()`、`is_rvalue()`、`is_noexcept()`、`is_variadic()`
- `params_count()`（仅限函数）
- `_ptr` — 实际的指针值对于 `FreeOrStatic_*`，`is_static()` 的含义为“非非静态实例成员”；自由实体与静态成员实体均会返回 `true`，二者仅能在注册阶段进行区分。

### 2.8 `:refl` — 公共反射 API

**命名空间：** `skl::mics::ct`

| 符号                                         | 描述                                                     |
| -------------------------------------------- | -------------------------------------------------------- |
| `NOT<F, Args...>`                            | `constexpr bool` — 取反 `F<Args...>::value`              |
| `reflectable_type<T>`                        | 概念：`T` 为类或枚举类型                                 |
| `TypeInfo<T>`                                | 受限制的前向声明；具体实现由用户提供                     |
| `is_type_list<T>` / `is_type_list_v<T>`      | trait：`::value` 为 `true`，用于 `type_list`             |
| `cv_combinations<T>` / `ref_combinations<T>` | 生成具有 cv-qualified / ref-qualified 变体的 `type_list` |
| `field_traits<T, Class, Name>`               | 面向用户的字段萃取（继承自 `__base_field_traits`）       |
| `type_info<T>()`                             | `consteval` — 返回 `TypeInfo<T>{}`                       |

在此包中，`TypeInfo<T>` 仅作为前向声明存在。只有当程序提供了对应的 `TypeInfo<T>` 定义或具体实现时，才能使用 `type_info<T>()`。运行时动态描述符属于 `skl.mics.runtime` (`skl::mics::rt::TypeInfo`) 中的独立类型；二者存在刻意设计上的差异，不可混用。

```cpp
using traits = skl::mics::ct::field_traits<decltype(&Person::name), Person, "name">;
static_assert(traits::from_TempName().size() == 4);
```

---

## 3. `mcpp` 上的注册与反射入口点

宏注册层（`SKL_RFS_*` / `SKL_RFD_*`）由 `skl.mics` umbrella 包提供，位于 `macros/MICS.h`。旧版 CMake/header 架构中的紧凑表（compact table）层（`CT/Table.h`）仍只保留在 `main` 分支。

| 路径            | 位置                                                                           |
| --------------- | ------------------------------------------------------------------------------ |
| 仅编译期萃取    | `skl.mics.comptime` (`var_traits`, `fn_traits`, `enum_traits`, `field_traits`) |
| 运行时注册表    | `skl.mics.runtime` (`TypeStorage`, `Registry`, `TypeInfo`)                     |
| 自动 C++26 注册 | `skl.mics.runtime` + `macros/MICS.h`                                           |

运行时注册流程的相关说明见 [`dynamic_api.md`](dynamic_api.md)。该流程会使用明确的 `FieldAccessor`/`FnInfo` 表以及 `Registry::register_entry` 或 `Registry::register_type`。

### 可选的 C++26 `std::meta` 后端

该可选后端实现位于 `packages/comptime/modules/StdReflect.cppm` 和 `packages/runtime/modules/AutoReflect.cppm` 中。仅当 `SKL_MICS_USE_STD_REFLECTION` 被定义时才启用：这个开关只看“是否定义”，任何定义（包括 `=0`）都会启用，不定义才会关闭。使用具备反射功能的 C++26 编译器（GCC 16 为 `-std=c++26 -freflection`）并通过 `-DSKL_MICS_USE_STD_REFLECTION` 编译相关包。由于默认的 `mcpp` 软件包标准为 C++23，因此在未定义该宏并明确更改工具链及相关参数的情况下，该后端保持关闭状态。公共 API (`skl::mics::ct`)：

| API                                                                                  | 描述                                                                   |
| ------------------------------------------------------------------------------------ | ---------------------------------------------------------------------- |
| `field_count<T>()` / `field_at<T, I>()` / `find_field<T>(name)`                      | 按声明顺序排列的非静态数据成员的描述符表                               |
| `for_each_field<T>(f)`                                                               | 访问可寻址的、有名称的非静态数据成员；回调函数会获取该成员的指针与名称 |
| `for_each_method<T>(f)`                                                              | 访问公共的、非模板且非特化的方法；回调函数会获取该方法的指针与名称     |
| `enumerator_count<E>()` / `enumerator_at<E, I>()` / `find_enumerator<E>(name)`       | 枚举量的描述符表                                                       |
| `for_each_enumerator<E>(f)`                                                          | 访问枚举量；回调函数会获取该枚举量的值与名称                           |
| `base_count<T>()` / `base_at<T, I>()` / `find_base<T>(name)` / `for_each_base<T>(f)` | 直接的基类描述符                                                       |
| `SKL_RFD_AUTO(T)` / `SKL_RFD_ENUM_AUTO(E)`                                           | 对字段、基类、方法及枚举量进行自动的动态注册                           |

当前限制：

- 仅会反射直接的公共成员；继承的、无名称的以及静态的数据成员不会被包含在内。命名位域存在于 `field_table` 中，但会被 `for_each_field` 跳过。
- `for_each_method` 会跳过可变参数、已删除、纯虚函数、特殊函数以及模板方法。
- `SKL_RFD_AUTO` 会注册非模板、非可变参数的公共方法；重载方法会作为独立的条目列出。由于 `find_method` 只返回第一个匹配项，因此在需要处理重载情况时，应循环调用 `methods`，或使用 `find_method_by_return_type` / `find_method_by_arity`。
- 方法调用器要求每个命名参数对应一个 `void*`；默认参数不会被自动填充。
- 禁止在同一个二进制文件中同时使用宏后端与 `std::meta` 后端。
- 通过注解自定义显示名称的功能，需待编译器支持稳定后才会实现。编译期性能及目标文件大小的相关数据可见 [`std_reflection_benchmark.md`](std_reflection_benchmark.md) 与 [`std_reflection_stress_comparison.md`](std_reflection_stress_comparison.md)；默认情况下，后端仍处于 **未定义（关闭）** 状态。

---

## 4. 工具链

`clangd` 和 `clice` 需要一个工作区级别的 `compile_commands.json`。请使用以下命令发布根目录副本：

```bash
MCPP_COMPILE_COMMANDS=compile_commands.json mcpp build --workspace --configure-only
```

该文件会被生成并忽略在 Git 的版本控制之外。在更改工具链、包 manifest 或工作区结构后，请重新运行此命令。
