# C++26 `std::meta` 后端微基准测试

<p align="center">
  <a href="std_reflection_benchmark.md">English</a> · 中文
</p>

状态：于 2026-12-05 在基于 Linux x86-64 的系统上，使用 GCC 16.2.1 进行测试。

> **分支说明：** 这些测试数据是在 `main` 分支上获取的，该分支采用了特定的头文件/CMake 结构以及 `SKL_RFS_*` 注册宏。而 `mcpp` 分支虽然仍保留可选的 `std::meta` 后端，但已不再包含宏注册后端及 `tools/` 基准测试工具集。这些数值作为后端选型决策的历史依据保留下来；如需重现这些数据，请从 `main` 分支中获取代码。

此为自动生成的微基准测试结果，并非应用程序在构建时的实际性能指标。它用于比较针对相同结构体，宏后端与可选的 `std::meta` 后端在基础代码生成方面的开销差异。

## 方法

`tools/bench_std_reflection.py` 会生成 `N` 个结构体，每个结构体包含 `M` 个 `int` 字段，并对它们执行两次编译：

- **宏后端：** 每个字段使用 `SKL_RFS_CLASS` + `SKL_RFS_PROPERTY`，以 `-std=c++17` 编译；
- **std 后端：** 每种类型使用 `SRefl::field_count<T>()`，以 `-std=c++26 -freflection -DSKL_MICS_USE_STD_REFLECTION` 编译。

该脚本会记录实际的编译耗时以及生成的二进制对象大小。每种编译方式都会被执行 `--repeat` 次，最终报告其中位数值。

```bash
# On a main-branch checkout:
python3 tools/bench_std_reflection.py --types 64 --fields 8 --repeat 5
```

## 测试结果

| 工作负载             | 宏（C++17） | std::meta（C++26） | 时间倍数 | 对象大小（宏） | 对象大小（std） |
| -------------------- | ----------- | ------------------ | -------- | -------------- | --------------- |
| 64 个类型 × 8 个整数 | 134.47 ms   | 315.82 ms          | 2.35×    | 1280 B         | 1280 B          |
| 32 个类型 × 8 个整数 | 112.55 ms   | 257.86 ms          | 2.29×    | 1280 B         | 1280 B          |

## 解释

- std 后端去除了针对每个成员的注册源代码，但在本微型基准测试中，其**编译成本更高**（约为 2.3 倍）。
- 对于该工作负载，对象大小保持一致；生成的访问器与表结构也相当小巧。
- 运行时的查找机制没有变化：动态反射仍然使用相同的 MICS `Registry` 和 `TypeInfo` 路径；后端仅改变了表的生成方式。
- 这并非公平的应用层对比：两种变体使用了不同的语言标准，且 std 变体还包含了 `<meta>` 实现。在研究前端阶段时需加入 `-ftime-report`。

## 决策

默认情况下保持 `SKL_MICS_USE_STD_REFLECTION` **未定义**。这个开关只看“是否定义”：任何定义都会启用后端，因此不要用 `-DSKL_MICS_USE_STD_REFLECTION=0` 表示关闭。在以下情况出现后，再重新评估其默认设置：

1. GCC 的反射实现趋于稳定，且编译时间得到改善。
2. 应用层测试表明，移除注册相关的冗余代码所带来的收益大于前端处理带来的开销。
3. 注解迭代及其他 Phase 3 功能能够在目标编译器上正常使用。

## `mcpp` 的当前状态

- 默认的包标准为 C++23，因此相关后端已被编译排除。
- 若需进行测试，需使用 `-DSKL_MICS_USE_STD_REFLECTION` 以及支持反射功能的 C++26 编译器（GCC 16：`-std=c++26 -freflection`）来构建受影响的包。
- 可选的后端代码位于 `packages/comptime/modules/StdReflect.cppm` 和 `packages/runtime/modules/AutoReflect.cppm` 中。
- `SKL_RFS_*` 宏后端由 `packages/mics/include/SKL/MICS/MICS.h` 提供；基准测试工具 `tools/bench_std_reflection.py` 仍只保留在 `main` 分支。

关于规模更大的生成型压力测试负载，可参阅 [`std_reflection_stress_comparison.md`](std_reflection_stress_comparison.md)。在该测试中，由于宏版本需要重复执行每个字段的注册与验证操作，标准后端的构建速度更快，生成的二进制文件体积也更小。
