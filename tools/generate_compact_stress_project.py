#!/usr/bin/env python3
"""Generate a compact-table variant of the reflection stress project.

This is a macro/codegen optimization experiment, not the named
TypeInfo<T>::Registry::_field API.  Each class gets a flat table of
{name, member pointer} entries (and one {name, method pointer} entry for the
checksum), so the validation harness does not instantiate a distinct
field_traits type per field.
"""

from __future__ import annotations

import argparse
import shutil
from pathlib import Path

from generate_stress_project import class_base, class_name, checksum_name, field_name


def generate_header(count: int, fields_per_class: int, inheritance_chain: int) -> str:
    lines = ["#pragma once", "#include <stdint.h>", ""]
    for i in range(1, count + 1):
        cls = class_name(i)
        base = class_base(i, inheritance_chain)
        decl = f"class {cls}" if base is None else f"class {cls} : public {base}"
        lines.append(f"{decl} {{")
        lines.append("public:")
        for f_idx in range(fields_per_class):
            lines.append(f"    int32_t {field_name(f_idx)} = {i * 1000 + f_idx};")
        sum_expr = " + ".join(field_name(f_idx) for f_idx in range(fields_per_class))
        lines.append(f"    [[nodiscard]] int64_t {checksum_name()}() const noexcept {{")
        lines.append(f"        return static_cast<int64_t>({sum_expr});")
        lines.append("    }")
        lines.append("};")
        lines.append("")
    return "\n".join(lines) + "\n"


def generate_main_cpp(count: int, fields_per_class: int) -> str:
    lines = [
        '#include "generated_classes.hpp"',
        "#include <chrono>",
        "#include <cstddef>",
        "#include <cstdint>",
        "#include <cstdio>",
        "#include <string_view>",
        "",
        "template<typename T, typename M>",
        "struct compact_field {",
        "    const char* name;",
        "    M T::* ptr;",
        "};",
        "",
        "template<typename T, typename R>",
        "struct compact_method {",
        "    const char* name;",
        "    R (T::*ptr)() const noexcept;",
        "};",
        "",
    ]
    for i in range(1, count + 1):
        cls = class_name(i)
        lines.append(f"static constexpr compact_field<{cls}, int32_t> fields_{i:04d}[] = {{")
        for f_idx in range(fields_per_class):
            lines.append(f'    {{"{field_name(f_idx)}", &{cls}::{field_name(f_idx)}}},')
        lines.append("};")
        lines.append(f"static constexpr compact_method<{cls}, int64_t> methods_{i:04d}[] = {{")
        lines.append(f'    {{"{checksum_name()}", &{cls}::{checksum_name()}}},')
        lines.append("};")
        lines.append("")

    lines += [
        "template<typename T, typename M, std::size_t N>",
        "int validate_fields(T& obj, const compact_field<T, M> (&fields)[N], int base) {",
        "    int errors = 0;",
        "    for (std::size_t i = 0; i < N; ++i) {",
        "        if (obj.*(fields[i].ptr) != base + static_cast<int>(i)) ++errors;",
        "    }",
        "    return errors;",
        "}",
        "",
        "template<typename T, std::size_t N>",
        "int validate_checksum(T& obj, const compact_method<T, int64_t> (&methods)[N], int64_t expected) {",
        "    int errors = 0;",
        "    bool saw = false;",
        "    for (std::size_t i = 0; i < N; ++i) {",
        '        if (std::string_view(methods[i].name) != "checksum") continue;',
        "        saw = true;",
        "        if ((obj.*(methods[i].ptr))() != expected) ++errors;",
        "    }",
        "    if (!saw) ++errors;",
        "    return errors;",
        "}",
        "",
        "int main() {",
        "    int errors = 0;",
        "    int64_t total_ns = 0;",
        "    int64_t rows = 0;",
        "    const auto begin_all = std::chrono::steady_clock::now();",
    ]
    for i in range(1, count + 1):
        cls = class_name(i)
        expected = sum(i * 1000 + f for f in range(fields_per_class))
        lines.append(f"    {{")
        lines.append(f"        {cls} obj;")
        lines.append(f"        errors += validate_fields(obj, fields_{i:04d}, {i * 1000});")
        lines.append(f"        errors += validate_checksum(obj, methods_{i:04d}, {expected}LL);")
        lines.append(f"        rows += {fields_per_class + 1};")
        lines.append("    }")
    lines += [
        "    const auto end_all = std::chrono::steady_clock::now();",
        "    total_ns =",
        "        std::chrono::duration_cast<std::chrono::nanoseconds>(end_all - begin_all).count();",
        f'    printf("Validated classes: {count}\\n");',
        '    printf("Metadata errors: %d\\n", errors);',
        '    printf("Runtime validation total ns: %lld\\n", static_cast<long long>(total_ns));',
        '    printf("Runtime metadata check ns: 0\\n");',
        '    printf("Runtime value check ns: %lld\\n", static_cast<long long>(total_ns));',
        '    printf("Runtime overhead ns: 0\\n");',
        '    printf("Per class avg ns: %lld\\n", static_cast<long long>(rows ? total_ns / rows : 0));',
        '    printf("Runtime metadata enabled: 0\\n");',
        '    printf("Runtime metadata report: disabled\\n");',
        "    if (errors == 0) {",
        '        printf("Verification passed\\n");',
        "    } else {",
        '        printf("Verification failed\\n");',
        "    }",
        "    return errors == 0 ? 0 : 1;",
        "}",
    ]
    return "\n".join(lines) + "\n"


def generate_cmake() -> str:
    return """cmake_minimum_required(VERSION 3.20)
project(ReflectionGarbageStressCompact LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(reflect_stress main.cpp)
"""


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, default=1000)
    parser.add_argument("--fields-per-class", type=int, default=100)
    parser.add_argument("--inheritance-chain", type=int, default=10)
    parser.add_argument("--output", type=Path, default=Path("stress_project_compact"))
    args = parser.parse_args()

    if args.count <= 0 or args.fields_per_class <= 0 or args.inheritance_chain <= 0:
        parser.error("class count, fields per class and inheritance chain must be positive")

    output = args.output
    output.mkdir(parents=True, exist_ok=True)
    (output / "generated_classes.hpp").write_text(
        generate_header(args.count, args.fields_per_class, args.inheritance_chain), encoding="utf-8"
    )
    (output / "main.cpp").write_text(generate_main_cpp(args.count, args.fields_per_class), encoding="utf-8")
    (output / "CMakeLists.txt").write_text(generate_cmake(), encoding="utf-8")
    shutil.copy(Path(__file__).resolve().parent / "run_stress.py", output / "run_stress.py")
    (output / "README.md").write_text(
        f"""# Compact Macro Stress Project

Generated by `tools/generate_compact_stress_project.py`.

Classes: {args.count}, fields per class: {args.fields_per_class}, inheritance
chain: {args.inheritance_chain}. The generated tables contain
{{name, member pointer}} entries instead of per-field `field_traits` objects.
This is a codegen/macro-style optimization prototype, not the named
`Registry::_field` API.
""",
        encoding="utf-8",
    )
    print(f"[OK] Generated compact stress project at: {output.resolve()}")


if __name__ == "__main__":
    main()
