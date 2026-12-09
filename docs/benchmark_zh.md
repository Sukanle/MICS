# 基准测试

<p align="center">
  <a href="benchmark.md">English</a> · 中文
</p>

MICS 采用两种不同的测量方式：

- **编译时压力测试** — 生成数千个类，以此测量 `mcpp build` 的执行耗时以及最终生成的二进制文件大小。
- **运行时遍历测试** — 测量针对命名静态 API、紧凑表 API 以及可选的 C++26 `std::meta` 后端的字段/方法遍历效率。

所生成的工作负载是人为设计的。它属于前端及代码生成方面的压力测试，而非真正的应用程序基准测试。

## 先决条件

- 使用 GCC 16 工具链的 `mcpp`（默认的 `gcc@16.2.0` 也可使用）。
- MICS workspace 可构建：

  ```bash
  cd MICS
  mcpp test
  ```

- C++26 `std::meta` 变体需要具备反射功能的编译器（如 GCC 16 的 `-std=c++26 -freflection`）。默认的 C++23 构建方式无法生成后端代码。

基准测试工具位于 `tools/` 中，它们会生成独立的 mcpp 项目。每个生成的项目都会通过相对路径依赖本地的 `mics.all` umbrella 包，因此请在 MICS 仓库的基础上生成该包（或指定仓库下的输出路径）。

## 快速入门：5000 类的宏压力测试

```bash
cd MICS

python3 tools/generate_stress_project.py \
  --count 5000 \
  --fields-per-class 100 \
  --inheritance-chain 10 \
  --output stress_project_test

cd stress_project_test
python3 run_stress.py --print-summary
```

生成的工程结构如下：

```text
stress_project_test/
├── mcpp.toml
├── main.cpp
├── generated_classes.hpp
├── run_stress.py
└── reports/
```

`mcpp.toml` 是一个普通的 mcpp 工程 manifest：

```toml
[package]
namespace = "mics"
name = "stress"
version = "0.0.0"
standard = "c++23"

[dependencies]
mics.all = { path = "../packages/mics" }

[build]
sources = ["main.cpp"]
include_dirs = [".."]

[targets.reflect_stress]
kind = "bin"
main = "main.cpp"
```

`run_stress.py` 的运行流程为：

```bash
mcpp build --release
```

随后会在 `target/<triple>/<hash>/bin/reflect_stress` 所指定的位置找到二进制文件，将其运行并输出结果至：

```text
reports/stress_<timestamp>.csv
reports/stress_<timestamp>.txt
reports/build_trend.svg
```

常用选项：

```bash
python3 run_stress.py --print-summary
python3 run_stress.py --print-raw-output
python3 run_stress.py --dump-runtime-metadata
```

## 变体

### 宏注册

```bash
python3 tools/generate_stress_project.py --count 5000 --output stress_project_test
```

默认值：5000 个类 × 100 个字段，继承链深度为 10。这是最初的压测规模。

### 紧凑表

```bash
python3 tools/generate_compact_stress_project.py --count 1000 --output stress_project_compact
```

默认值：1000 个类 × 100 个字段。每个类都会通过 `SKL_RFS_TABLE_*` / `SKL_RFS_METHOD_TABLE_*` 生成一个结构统一的 `{name, member pointer}` 表格，从而避免为每个字段创建独立的 `field_traits` 对象。

### C++26 `std::meta`

```bash
python3 tools/generate_std_stress_project.py --count 1000 --output stress_project_std
```

默认值：1000 个类 × 100 个字段。生成的项目会设置 `standard = "c++26"`，启用 `std-reflection` feature，并包含一个 `build.mcpp`：

```cpp
import mcpp;

int main() {
    mcpp::cxxflag("-std=c++26");
    mcpp::cxxflag("-freflection");
    mcpp::cxxflag("-DSKL_MICS_USE_STD_REFLECTION");
    return 0;
}
```

`mics.all` 会将该 feature 转发给 `mics.comptime` 和 `mics.runtime`；在该 feature 启用时，这两个包都会定义 `SKL_MICS_USE_STD_REFLECTION`。因此，生成的项目便能够使用 C++26 后端。

所有变体的运行方式均相同：

```bash
cd stress_project_std
python3 run_stress.py --print-summary
```

## 后端对比

```bash
python3 tools/compare_stress_backends.py \
  --count 1000 \
  --fields-per-class 100 \
  --inheritance-chain 10 \
  --include-compact
```

该对比功能会在 `/tmp/mics-stress-compare`（可通过 `--workspace` 进行配置）下生成独立的项目，使用 `mcpp` 构建每个项目，随后输出对比结果：

```text
backend    build_ms   binary_B   runtime_ns    meta_ns   value_ns
macro       ...
std         ...
compact     ...
```

如需机器可读的输出格式，请使用 `--json`。

`bench_std_reflection.py` 是针对此对比功能设计的兼容性封装层：

```bash
python3 tools/bench_std_reflection.py --types 64 --fields 8 --json
```

## 规模扩展基准

```bash
python3 tools/run_scaling_benchmark.py \
  --counts 1000,2000,4000,8000,10000 \
  --fields-per-class 100
```

该流程会针对不同的类数量生成对应的宏项目，运行压力测试二进制文件，并输出如下内容：

```text
stress_project_test/reports/scaling_summary_<timestamp>.csv
stress_project_test/reports/scaling_summary_<timestamp>.txt
```

报告会将观察到的构建时间增长情况归类为 `near-linear`、`super-linear` 或 `possible-exponential`。

## 指标

每次运行生成的 CSV 文件包含以下内容：

| 键值                          | 含义                             |
| ----------------------------- | -------------------------------- |
| `build_ns`                    | `mcpp build --release` 耗时      |
| `run_ns`                      | 运行生成的二进制文件所需的时间   |
| `binary_size_bytes`           | 编译后二进制文件的大小           |
| `verification`                | 所有类均通过验证时的 `passed` 值 |
| `validated_classes`           | 已经过检查的生成类数量           |
| `metadata_errors`             | 元数据不匹配情况                 |
| `runtime_validation_total_ns` | 总遍历时间                       |
| `runtime_metadata_check_ns`   | 检查名称/偏移量所花费的时间      |
| `runtime_value_check_ns`      | 读取字段值所花费的时间           |
| `per_class_avg_ns`            | 每个类的平均遍历时间             |

为了便于调试，还会记录 `binary_path` 和 `run_exit` 这两项数据。

## 公平的对比

`mcpp` 会维护一个共享的构建缓存。因此，对于新生成的项目，首次构建时会包含所有依赖项的构建过程，而后续的构建则为增量式构建。若要进行“冷启动”对比：

- 可在每次生成不同变体之前删除该项目的 `target/`，或
- 为每个变体使用独立的 `MCPP_HOME`。

所有变体之间的编译器、编译选项以及测试负载 必须保持一致。宏版本和紧凑版本使用 C++23；而 `std::meta` 版本则使用 C++26 并采用 `<meta>` 实现方式，因此在未考虑这一差异的情况下，其编译时间无法直接进行比较。

## 故障排除

- **找不到 `mics.all` 依赖项** —— 请从 MICS 检出目录生成项目，或使用相对路径仍能指向 `packages/mics` 的输出目录。
- **std 变体无法定位 `for_each_field`** —— 请确认项目已请求 `features = ["std-reflection"]`，且编译器支持 C++26 的反射功能。
- **生成的 main 函数无法编译** —— MICS 模块使用了 `std.compat`；而生成的 main 文件则使用 `import std.compat`，且不包含 C/C++ 标准头文件。请勿向这些文件中添加文本 `#include <chrono>` / `<cstdio>`。
- **无报告输出** —— 当构建或验证失败时，`run_stress.py` 会以非零状态退出；请使用 `--print-raw-output` 运行它以获取完整日志。

## 历史测量数据

较早的 `main` 分支的编号及压力测试对比数据记录在以下文档中：

- [`std_reflection_benchmark.md`](std_reflection_benchmark.md)
- [`std_reflection_stress_comparison.md`](std_reflection_stress_comparison.md)

这些数据仅作为历史凭证保留；如需获取当前数值，请使用上述的 mcpp 工具进行测试。
