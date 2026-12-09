# C++26 `std::meta` Backend Micro-Benchmark

Status: measured on 2026-12-05 with GCC 16.2.1 on Linux x86-64.

> **Branch note:** these measurements were taken on the `main` branch, which used the header/CMake layout and the `SKL_RFS_*` registration macros. The `mcpp` branch keeps the optional `std::meta` backend but no longer carries the macro registration backend or the `tools/` benchmark harness. The numbers are kept as historical evidence for the backend decision; reproduce them from a `main` checkout.

This is a generated micro-benchmark, not an application build-time claim. It compares the boilerplate cost of the macro backend and the optional `std::meta` backend for the same structs.

## Method

`tools/bench_std_reflection.py` generates `N` structs with `M` `int` fields and compiles them twice:

- **Macro backend:** `SKL_RFS_CLASS` + `SKL_RFS_PROPERTY` per field, `-std=c++17`
- **std backend:** `SRefl::field_count<T>()` for each type, `-std=c++26 -freflection -DSKL_MICS_USE_STD_REFLECTION`

The script measures wall-clock compilation time and object size. Each variant is compiled `--repeat` times and the median is reported.

```bash
# On a main-branch checkout:
python3 tools/bench_std_reflection.py --types 64 --fields 8 --repeat 5
```

## Result

| Workload          | Macro (C++17) | std::meta (C++26) | Time ratio | Object (macro) | Object (std) |
| ----------------- | ------------- | ----------------- | ---------- | -------------- | ------------ |
| 64 types × 8 ints | 134.47 ms     | 315.82 ms         | 2.35×      | 1280 B         | 1280 B       |
| 32 types × 8 ints | 112.55 ms     | 257.86 ms         | 2.29×      | 1280 B         | 1280 B       |

## Interpretation

- The std backend removes the per-member registration source code, but in this micro-benchmark it is currently **more expensive to compile** (about 2.3×).
- Object size is identical for this workload; the generated accessors and tables are small.
- Runtime lookup is unchanged: dynamic reflection still uses the same MICS `Registry` and `TypeInfo` path; the backend only changes how the tables are produced.
- This is not a fair application-level comparison: the variants use different language standards and the std variant carries the `<meta>` implementation. Add `-ftime-report` when investigating front-end phases.

## Decision

Leave `SKL_MICS_USE_STD_REFLECTION` **undefined by default**. The switch is define-only: any definition enables the backend, so do not use `-DSKL_MICS_USE_STD_REFLECTION=0` to mean "off". Revisit the default after:

1. GCC's reflection implementation stabilizes and improves compile time.
2. Application-level measurements show that removing registration boilerplate outweighs the front-end cost.
3. Annotation iteration and other Phase 3 features are usable on the target compiler.

## Status on `mcpp`

- The default package standard is C++23, so the backend is compiled out.
- To evaluate it, build the affected packages with `-DSKL_MICS_USE_STD_REFLECTION` and a C++26 compiler with reflection support (GCC 16: `-std=c++26 -freflection`).
- The optional backend lives in `packages/comptime/modules/StdReflect.cppm` and `packages/runtime/modules/AutoReflect.cppm`.
- The `SKL_RFS_*` macro backend is shipped by `packages/mics/include/SKL/MICS/MICS.h`; the benchmark harness `tools/bench_std_reflection.py` remains `main`-branch only.

For the larger generated stress workload, see [`std_reflection_stress_comparison.md`](std_reflection_stress_comparison.md). There, the std backend builds much faster and produces a smaller binary because the macro variant repeats per-field registration and validation.
