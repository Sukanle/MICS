# MICS

MICS 是 C++23 反射库。`mcpp` 分支按 mcpp workspace 组织；`main` 分支保留原来的 CMake/头文件结构。

## Packages

| Package             | Module             | 内容                                                           |
| ------------------- | ------------------ | -------------------------------------------------------------- |
| `packages/comptime` | `skl.mics.ct`      | 编译期 traits、字段/函数/枚举反射、`template_string`           |
| `packages/runtime`  | `skl.mics.runtime` | `Any`、registry、类型哈希、type/field/function/enum 元数据     |
| `packages/utils`    | `skl.mics.utils`   | hash、string view、span、array、allocator、vector、std interop |

`HLMD` 仍是 header-only submodule，由各 package 使用。

## 构建与测试

```bash
mcpp build
mcpp test
```

单个 package：

```bash
mcpp test --package comptime
mcpp test --package runtime
mcpp test --package utils
```

打包库：

```bash
mcpp pack --package comptime
mcpp pack --package runtime
mcpp pack --package utils
```

## 目录

```text
mcpp.toml                 workspace
packages/
  comptime/               skl.mics.ct
  runtime/                skl.mics.runtime
  utils/                  skl.mics.utils
HLMD/                     header-only 反射元数据 submodule
scripts/                  仓库脚本
```

迁移前的 CMake 构建、头文件和 Catch2 测试保留在 `main` 分支。`mcpp` 分支只包含 workspace 和各个 package。
