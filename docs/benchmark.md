# Benchmarks

MICS uses two different measurements:

- **Compile-time stress** — generate thousands of classes and measure how long `mcpp build` takes, and how large the resulting binary is.
- **Runtime traversal** — measure field/method traversal for the named static API, the compact table API and the optional C++26 `std::meta` backend.

The generated workload is deliberately artificial. It is a front-end and code-generation stress test, not an application benchmark.

## Prerequisites

- `mcpp` with a GCC 16 toolchain (the default `gcc@16.2.0` is fine).
- The MICS workspace builds:

  ```bash
  cd MICS
  mcpp test
  ```

- The C++26 `std::meta` variant needs a compiler with reflection support (GCC 16: `-std=c++26 -freflection`). The default C++23 build does not build the backend.

The benchmark tools live in `tools/` and generate independent mcpp projects. Each generated project depends on the local `mics.all` umbrella package through a relative path, so generate it from the MICS checkout (or pass an output path under the checkout).

## Quick start: 5000-class macro stress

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

The generated project is:

```text
stress_project_test/
├── mcpp.toml
├── main.cpp
├── generated_classes.hpp
├── run_stress.py
└── reports/
```

`mcpp.toml` is an ordinary mcpp project manifest:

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

`run_stress.py` runs:

```bash
mcpp build --release
```

then locates the binary under `target/<triple>/<hash>/bin/reflect_stress`, runs it, and writes:

```text
reports/stress_<timestamp>.csv
reports/stress_<timestamp>.txt
reports/build_trend.svg
```

Useful options:

```bash
python3 run_stress.py --print-summary
python3 run_stress.py --print-raw-output
python3 run_stress.py --dump-runtime-metadata
```

## Variants

### Macro registration

```bash
python3 tools/generate_stress_project.py --count 5000 --output stress_project_test
```

Default: 5000 classes × 100 fields, inheritance chain 10. This is the original stress scale.

### Compact table

```bash
python3 tools/generate_compact_stress_project.py --count 1000 --output stress_project_compact
```

Default: 1000 classes × 100 fields. Each class gets a homogeneous `{name, member pointer}` table through `SKL_RFS_TABLE_*` / `SKL_RFS_METHOD_TABLE_*`, avoiding per-field `field_traits` objects.

### C++26 `std::meta`

```bash
python3 tools/generate_std_stress_project.py --count 1000 --output stress_project_std
```

Default: 1000 classes × 100 fields. The generated project sets `standard = "c++26"`, requests the `std-reflection` feature, and ships a `build.mcpp`:

```cpp
import mcpp;

int main() {
    mcpp::cxxflag("-std=c++26");
    mcpp::cxxflag("-freflection");
    mcpp::cxxflag("-DSKL_MICS_USE_STD_REFLECTION");
    return 0;
}
```

`mics.all` forwards the feature to `mics.comptime` and `mics.runtime`; both packages define `SKL_MICS_USE_STD_REFLECTION` when it is enabled. The C++26 backend is therefore available to the generated project.

Run any variant the same way:

```bash
cd stress_project_std
python3 run_stress.py --print-summary
```

## Comparing backends

```bash
python3 tools/compare_stress_backends.py \
  --count 1000 \
  --fields-per-class 100 \
  --inheritance-chain 10 \
  --include-compact
```

The comparison generates separate projects under `/tmp/mics-stress-compare` (configurable with `--workspace`), builds each one with `mcpp`, and reports:

```text
backend    build_ms   binary_B   runtime_ns    meta_ns   value_ns
macro       ...
std         ...
compact     ...
```

Use `--json` for machine-readable output.

`bench_std_reflection.py` is a compatibility wrapper around this comparison:

```bash
python3 tools/bench_std_reflection.py --types 64 --fields 8 --json
```

## Scaling benchmark

```bash
python3 tools/run_scaling_benchmark.py \
  --counts 1000,2000,4000,8000,10000 \
  --fields-per-class 100
```

This generates the macro project for each class count, runs the stress binary, and writes:

```text
stress_project_test/reports/scaling_summary_<timestamp>.csv
stress_project_test/reports/scaling_summary_<timestamp>.txt
```

The report classifies the observed build-time growth as `near-linear`, `super-linear` or `possible-exponential`.

## Metrics

The per-run CSV contains:

| Key                           | Meaning                                       |
| ----------------------------- | --------------------------------------------- |
| `build_ns`                    | `mcpp build --release` wall time              |
| `run_ns`                      | Time to execute the generated binary          |
| `binary_size_bytes`           | Size of the built binary                      |
| `verification`                | `passed` when all classes validated           |
| `validated_classes`           | Number of generated classes that were checked |
| `metadata_errors`             | Metadata mismatches                           |
| `runtime_validation_total_ns` | Total traversal time                          |
| `runtime_metadata_check_ns`   | Time spent checking names/offsets             |
| `runtime_value_check_ns`      | Time spent reading field values               |
| `per_class_avg_ns`            | Average traversal time per class              |

`binary_path` and `run_exit` are also recorded for debugging.

## Fair comparisons

`mcpp` keeps a shared build cache. The first build of a generated project can therefore include dependency builds, while later runs are incremental. For a cold comparison:

- remove the generated project's `target/` before each variant, or
- use a separate `MCPP_HOME` for each variant.

The compiler, flags and workload must be the same across variants. The macro and compact variants use C++23; the `std::meta` variant uses C++26 and carries the `<meta>` implementation, so its compile time is not directly comparable without that caveat.

## Troubleshooting

- **`mics.all` dependency not found** — generate the project from the MICS checkout, or use an output directory whose relative path still reaches `packages/mics`.
- **std variant cannot find `for_each_field`** — check that the project requests `features = ["std-reflection"]` and that the compiler supports C++26 reflection.
- **Generated main does not compile** — MICS modules bring in `std.compat`; generated main files use `import std.compat` and do not include C/C++ standard headers. Do not add textual `<chrono>` / `<cstdio>` includes to them.
- **No reports** — `run_stress.py` exits non-zero when build or verification fails; run it with `--print-raw-output` for the full log.

## Historical measurements

The older `main`-branch numbers and the stress comparison are documented in:

- [`std_reflection_benchmark.md`](std_reflection_benchmark.md)
- [`std_reflection_stress_comparison.md`](std_reflection_stress_comparison.md)

They are kept as historical evidence; reproduce current numbers with the mcpp tools above.
