# MICS

MICS is a C++23 reflection library. On the `mcpp` branch it is organized as an mcpp workspace; the `main` branch keeps the original CMake/header layout.

## Packages

| Package             | Module             | Contents                                                               |
| ------------------- | ------------------ | ---------------------------------------------------------------------- |
| `packages/comptime` | `skl.mics.ct`      | compile-time traits, field/function/enum reflection, `template_string` |
| `packages/hlmd`     | header-only        | HLMD macro helpers, exposed as `SKL/HLMD/HLMD.h`                       |
| `packages/runtime`  | `skl.mics.runtime` | `Any`, registry, type hashing, type/field/function/enum metadata       |
| `packages/utils`    | `skl.mics.utils`   | hash, string view, span, array, allocator, vector, std interop         |

`packages/hlmd` is an independent header-only package vendoring the `HLMD` submodule header; `comptime` depends on `mics.hlmd`.

## Build and test

```bash
mcpp build
mcpp test
```

A single package:

```bash
mcpp test --package comptime
mcpp test --package runtime
mcpp test --package utils
```

Package a library:

```bash
mcpp pack --package comptime
mcpp pack --package hlmd
mcpp pack --package runtime
mcpp pack --package utils
```

### Compilation database

`clangd` and `clice` need a workspace-level `compile_commands.json`. mcpp keeps the per-configuration database under `target/`; publish a root copy with:

```bash
MCPP_COMPILE_COMMANDS=compile_commands.json mcpp build --workspace --configure-only
```

The file is generated and ignored by Git. Re-run the command after changing the toolchain, a package manifest, or the workspace layout.

## Layout

```text
mcpp.toml                 workspace
packages/
  comptime/               skl.mics.ct
  hlmd/                   header-only HLMD package
  runtime/                skl.mics.runtime
  utils/                  skl.mics.utils
HLMD/                     header-only reflection metadata submodule
scripts/                  repository scripts
```

The pre-mcpp CMake build, headers and Catch2 tests are kept on the `main` branch. The `mcpp` branch contains only the workspace and its packages.
