# C++26 `std::meta` 后端微基准

状态：2026-12-05，GCC 16.2.1，Linux x86-64。

这是一个生成式微基准，不是应用级构建时间结论。它比较宏后端与可选 `std::meta` 后端在相同结构体上的样板代码成本。

## 方法

`tools/bench_std_reflection.py` 生成 `N` 个包含 `M` 个 `int` 字段的结构体，分别编译：

- **宏后端：** 每个字段使用 `SKL_RFS_CLASS` + `SKL_RFS_PROPERTY`，`-std=c++17`
- **std 后端：** 每个类型实例化 `SRefl::field_count<T>()`，`-std=c++26` `-freflection -DSKL_MICS_USE_STD_REFLECTION=1`

脚本测量实际编译耗时和 object 大小；每个变体重复 `--repeat` 次取中位数。

```bash
python3 tools/bench_std_reflection.py --types 64 --fields 8 --repeat 5
```

## 结果

| 负载             | 宏（C++17） | std::meta（C++26） | 时间比 | Object（宏） | Object（std） |
| ---------------- | ----------- | ------------------ | ------ | ------------ | ------------- |
| 64 类型 × 8 字段 | 134.47 ms   | 315.82 ms          | 2.35×  | 1280 B       | 1280 B        |
| 32 类型 × 8 字段 | 112.55 ms   | 257.86 ms          | 2.29×  | 1280 B       | 1280 B        |

## 解读

- std 后端消除了逐成员注册源码，但在这个微基准里**编译更慢**（约 2.3×）。
- 该负载下 object 大小相同；生成的访问器和表都很小。
- 运行时查找不变：动态反射仍走同一个 MICS `Registry` / `TypeInfo` 路径，后端只改变表的生成方式。
- 这不是公平的应用级对比：两个变体使用不同语言标准，std 变体还包含 `<meta>` 实现。排查前端阶段时请加 `-ftime-report`。

## 决定

`MICS_STD_REFLECTION` **默认保持 OFF**。满足以下条件后再重新评估默认值：

1. GCC 的反射实现稳定并改善编译时间；
2. 应用级测量显示，消除注册样板带来的收益超过前端成本；
3. 注解迭代等 Phase 3 能力在目标编译器上可用。

更大规模的生成式压力负载见 [`std_reflection_stress_comparison_zh.md`](std_reflection_stress_comparison_zh.md)。在该负载上 std 后端构建更快、二进制更小，因为宏变体重复了大量逐字段注册和验证代码。
