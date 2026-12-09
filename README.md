# MICS

MICS is a C++23 reflection library. On the `mcpp` branch it is organized as an mcpp workspace; the `main` branch keeps the original CMake/header layout.

## Packages

| Package             | Module              | Contents                                                               |
| ------------------- | ------------------- | ---------------------------------------------------------------------- |
| `macros`            | header-only         | MICS registration macros, exposed as `MICS.h`                          |
| `packages/comptime` | `skl.mics.comptime` | compile-time traits, field/function/enum reflection, `template_string` |
| `packages/hlmd`     | header-only         | HLMD macro helpers, exposed as `SKL/HLMD/HLMD.h`                       |
| `packages/mics`     | `skl.mics`          | umbrella: re-exports the three modules and depends on `mics.macros`    |
| `packages/runtime`  | `skl.mics.runtime`  | `Any`, registry, type hashing, type/field/function/enum metadata       |
| `packages/utils`    | `skl.mics.utils`    | hash, string view, span, array, allocator, vector, std interop         |

`packages/mics` is the `mics.all` umbrella package: `import skl.mics;` re-exports utils, comptime and runtime. The macro registration API is the separate header-only `mics.macros` package, exposed as `<MICS.h>`; `mics.all` depends on it.

## Build and test

```bash
mcpp build
mcpp test
```

A single package:

```bash
mcpp test --package comptime
mcpp test --package macros
mcpp test --package mics
mcpp test --package runtime
mcpp test --package utils
```

Package a library:

```bash
mcpp pack --package comptime
mcpp pack --package hlmd
mcpp pack --package macros
mcpp pack --package mics
mcpp pack --package runtime
mcpp pack --package utils
```

### Compilation database

`clangd` and `clice` need a workspace-level `compile_commands.json`. mcpp keeps the per-configuration database under `target/`; publish a root copy with:

```bash
MCPP_COMPILE_COMMANDS=compile_commands.json mcpp build --workspace --configure-only
```

The file is generated and ignored by Git. Re-run the command after changing the toolchain, a package manifest, or the workspace layout.

## Documentation

- [Benchmarks](docs/benchmark.md)
- [Dynamic API](docs/dynamic_api.md)
- [Static utilities API](docs/static_utils_api.md)

## Layout

```text
mcpp.toml                 workspace
macros/                   mics.macros, header-only MICS.h
packages/
  comptime/               skl.mics.comptime
  hlmd/                   header-only HLMD package
  mics/                   skl.mics umbrella
  runtime/                skl.mics.runtime
  utils/                  skl.mics.utils
HLMD/                     header-only reflection metadata submodule
scripts/                  repository scripts
```

The pre-mcpp CMake build, headers and Catch2 tests are kept on the `main` branch. The `mcpp` branch contains only the workspace and its packages.
