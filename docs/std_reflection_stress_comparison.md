# C++26 `std::meta` vs Macro Stress Project

Status: measured on 2026-12-05 with GCC 16.2.1, Ninja, Release, Linux x86-64.

> **Branch note:** these measurements and the generated projects were produced on the `main` branch. The `mcpp` branch keeps the optional `std::meta` backend but no longer carries the `SKL_RFS_*` macro registration backend, `CT/Table.h`, the compact-table prototype or the `tools/` stress generators. Reproduce the numbers from a `main` checkout.

This compares the generated stress workload from `tools/generate_stress_project.py` with the std::meta variant from `tools/generate_std_stress_project.py`. Both projects contain the same class bodies, fields and checksum method.

## Difference in generated validation

- **Macro project:** `Info::Registry::_field` and `Info::Registry::_checksum` are referenced per member; the generated main has one validation call per field.
- **std project:** each class uses `SRefl::for_each_field` and `SRefl::for_each_method`; the generated main contains one loop per class.

This is the idiomatic use of each backend, not a pure compiler-internal comparison. The macro variant also compiles as C++20; the std variant requires C++26 + `-freflection`.

## Reproduce

```bash
# On a main-branch checkout:
python3 tools/compare_stress_backends.py --count 100 --fields-per-class 20 --inheritance-chain 10
```

## Result

### 100 classes × 20 fields, inheritance chain 10

| Backend     | Build (ms) | Binary (bytes) | Runtime validation (ns) | Metadata check (ns) | Value check (ns) |
| ----------- | ---------: | -------------: | ----------------------: | ------------------: | ---------------: |
| Macro C++20 |  15,224.03 |      1,576,752 |                 106,593 |              66,342 |           40,251 |
| std C++26   |   3,023.19 |        271,848 |                  82,405 |              45,256 |           37,149 |
| std / macro |     0.199× |         0.172× |                  0.773× |              0.682× |           0.923× |

### 50 classes × 10 fields, inheritance chain 10

| Backend     | Build (ms) | Binary (bytes) | Runtime validation (ns) | Metadata check (ns) | Value check (ns) |
| ----------- | ---------: | -------------: | ----------------------: | ------------------: | ---------------: |
| Macro C++20 |   4,770.05 |        508,744 |                  20,806 |               9,429 |           11,377 |
| std C++26   |   1,569.15 |        111,336 |                  21,448 |              11,171 |           10,277 |
| std / macro |     0.329× |         0.219× |                  1.031× |              1.185× |           0.903× |

## Interpretation

- On this reflection-heavy generated workload, the std::meta backend scales better: at 100×20 it builds about **5× faster** and produces a binary about **5.8× smaller** than the macro backend.
- Runtime validation is similar; at 100×20 std is slightly faster, at 50×10 it is within a few percent.
- This does **not** contradict the small micro-benchmark (`std_reflection_benchmark.md`) where std was slower: a tiny macro-only TU has little per-field template/registration code to amortize, while the stress project repeats the macro registration and validation path thousands of times.
- The macro project's binary is much larger because the named `Registry::_field` members and per-field `field_traits` instantiations are materialized in the image; std uses compact traversal code.
- The generated main differs between variants, so the comparison measures the cost of the idiomatic backend APIs rather than only the compiler frontend.

## Decision

Leave `SKL_MICS_USE_STD_REFLECTION` **undefined by default** (the switch is define-only) until GCC reflection is more stable and the annotation limitation is resolved. For reflection-heavy projects, the stress comparison is a strong argument for enabling the backend once the toolchain is ready.

## Macro compact-table experiment

A third prototype, `tools/generate_compact_stress_project.py`, used the MICS `SKL_RFS_TABLE_*` / `SKL_RFS_METHOD_TABLE_*` macros. Each class got a flat homogeneous table:

```cpp
SKL_RFS_TABLE_BEGIN(fields_0001)
SKL_RFS_TABLE_FIELD(TrashClass0001, field_000)
SKL_RFS_TABLE_END()
```

The same 100×20 class bodies then validate through a loop over the table, with no per-field `field_traits` type or per-field validation call. Reproduce with `--include-compact`:

```bash
# On a main-branch checkout:
python3 tools/compare_stress_backends.py --count 100 --fields-per-class 20 --inheritance-chain 10 --include-compact
```

| Backend       | Build (ms) | Binary (bytes) | Runtime validation (ns) |
| ------------- | ---------: | -------------: | ----------------------: |
| Macro named   |  15,352.83 |      1,576,752 |                 103,098 |
| std C++26     |   3,195.81 |        271,848 |                  87,303 |
| Compact table |   1,751.76 |        230,568 |                  33,670 |
| compact/macro |     0.114× |         0.146× |                  0.327× |

The compact runtime is not directly comparable: it has no per-field timing instrumentation and the table is homogeneous (`int32_t` fields plus a known `checksum` signature). The build and binary columns are the useful result.

This prototype used `CT/Table.h`; the tables were homogeneous (one table per field type / method signature). It shows that the dominant cost of the named macro backend is the per-field `field_traits`/`Registry::_field` materialization and the per-field validation code, not the C++20 language itself. Neither the compact-table macros nor `CT/Table.h` exist on the `mcpp` branch.

## Status on `mcpp`

- The default package standard is C++23, so `SKL_MICS_USE_STD_REFLECTION` stays undefined (off).
- The optional backend is implemented in `packages/comptime/modules/StdReflect.cppm` and `packages/runtime/modules/AutoReflect.cppm`; enable it with a C++26 reflection toolchain and `-DSKL_MICS_USE_STD_REFLECTION`.
- The macro layer now lives in `packages/mics/include/SKL/MICS/MICS.h`; the compact-table and stress-generator code paths are historical `main`-branch material.
