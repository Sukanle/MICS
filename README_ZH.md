# MICS

MICS 是 C++23 反射库。`mcpp` 分支按 mcpp workspace 组织；`main` 分支保留原来的 CMake/头文件结构。

## Packages

| Package             | Module              | 内容                                                           |
| ------------------- | ------------------- | -------------------------------------------------------------- |
| `macros`            | header-only         | MICS 注册宏，以 `MICS.h` 暴露                                  |
| `packages/comptime` | `skl.mics.comptime` | 编译期 traits、字段/函数/枚举反射、`template_string`           |
| `packages/hlmd`     | header-only         | HLMD 宏工具，以 `SKL/HLMD/HLMD.h` 暴露                         |
| `packages/mics`     | `skl.mics`          | umbrella：re-export 三个模块，并依赖 `mics.macros`             |
| `packages/runtime`  | `skl.mics.runtime`  | `Any`、registry、类型哈希、type/field/function/enum 元数据     |
| `packages/utils`    | `skl.mics.utils`    | hash、string view、span、array、allocator、vector、std interop |

`packages/mics` 是 `mics.all` umbrella 包：`import skl.mics;` 会 re-export utils、comptime 和 runtime。宏注册 API 是独立的 header-only `mics.macros` 包，以 `<MICS.h>` 暴露；`mics.all` 依赖它。

## 构建与测试

```bash
mcpp build
mcpp test
```

单个 package：

```bash
mcpp test --package comptime
mcpp test --package macros
mcpp test --package mics
mcpp test --package runtime
mcpp test --package utils
```

打包库：

```bash
mcpp pack --package comptime
mcpp pack --package hlmd
mcpp pack --package macros
mcpp pack --package mics
mcpp pack --package runtime
mcpp pack --package utils
```

### 编译数据库

`clangd` / `clice` 需要 workspace 根目录下的 `compile_commands.json`。mcpp 默认把每个配置的数据库放在 `target/` 下，可以用下面的命令在根目录发布一份副本：

```bash
MCPP_COMPILE_COMMANDS=compile_commands.json mcpp build --workspace --configure-only
```

该文件是生成物，已被 Git 忽略。更换工具链、修改 package manifest 或 workspace 结构后重新执行即可。

## 文档

- [基准测试](docs/benchmark_zh.md)
- [动态 API](docs/dynamic_api_zh.md)
- [静态工具 API](docs/static_utils_api_zh.md)

## 目录

```text
mcpp.toml                 workspace
macros/                   mics.macros，header-only MICS.h
packages/
  comptime/               skl.mics.comptime
  hlmd/                   header-only HLMD 包
  mics/                   skl.mics umbrella
  runtime/                skl.mics.runtime
  utils/                  skl.mics.utils
HLMD/                     header-only 反射元数据 submodule
scripts/                  仓库脚本
```

迁移前的 CMake 构建、头文件和 Catch2 测试保留在 `main` 分支。`mcpp` 分支只包含 workspace 和各个 package。
