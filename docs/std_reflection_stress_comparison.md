# C++26 `std::meta` vs Macro Stress Project

Status: measured on 2026-12-05 with GCC 16.2.1, Ninja, Release, Linux x86-64.

This compares the generated stress workload from `tools/generate_stress_project.py` with the std::meta variant from `tools/generate_std_stress_project.py`. Both projects contain the same class bodies, fields and checksum method.

## Difference in generated validation

- **Macro project:** `Info::Registry::_field` and `Info::Registry::_checksum` are referenced per member; the generated main has one validation call per field.
- **std project:** each class uses `SRefl::for_each_field` and `SRefl::for_each_method`; the generated main contains one loop per class.

This is the idiomatic use of each backend, not a pure compiler-internal comparison. The macro variant also compiles as C++20; the std variant requires C++26 + `-freflection`.

## Reproduce

```bash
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

Keep `MICS_STD_REFLECTION` **OFF by default** until GCC reflection is more stable and the annotation limitation is resolved. For reflection-heavy projects, the stress comparison is a strong argument for enabling the backend once the toolchain is ready.
