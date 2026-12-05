#!/usr/bin/env python3
"""Generate a C++26 std::meta variant of the reflection stress project.

The macro variant is produced by generate_stress_project.py.  This script
generates the same class bodies, but validates them through
SRefl::for_each_field / SRefl::for_each_method instead of the named
SKL_RFS_* Registry members.

It deliberately uses a separate output directory: the generated main is not
source-compatible with the named Registry::_field API.
"""

from __future__ import annotations

import argparse
import shutil
from pathlib import Path

from generate_stress_project import class_base, class_name, checksum_name, field_name


def generate_header(count: int, fields_per_class: int, inheritance_chain: int) -> str:
    lines: list[str] = []
    lines.append("#pragma once")
    lines.append('#include "SKL/MICS/MICS.h"')
    lines.append("#include <stdint.h>")
    lines.append("")

    for i in range(1, count + 1):
        cls = class_name(i)
        base = class_base(i, inheritance_chain)
        class_decl = f"class {cls}" if base is None else f"class {cls} : public {base}"
        lines.append(f"{class_decl} {{")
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
    lines: list[str] = []
    lines.append('#include "generated_classes.hpp"')
    lines.append("#include <chrono>")
    lines.append("#include <cstddef>")
    lines.append("#include <cstdint>")
    lines.append("#include <stdio.h>")
    lines.append("#include <string_view>")
    lines.append("#include <type_traits>")
    lines.append("")
    lines.append("struct TimingSummary {")
    lines.append("    int64_t total_ns = 0;")
    lines.append("    int64_t metadata_check_ns = 0;")
    lines.append("    int64_t value_check_ns = 0;")
    lines.append("    int64_t rows = 0;")
    lines.append("};")
    lines.append("")
    lines.append("template<typename Obj, typename MemberType>")
    lines.append("size_t offset_of_reflected(const Obj& obj, MemberType Obj::* ptr) {")
    lines.append("    const auto* base = reinterpret_cast<const unsigned char*>(&obj);")
    lines.append("    const auto* mem = reinterpret_cast<const unsigned char*>(&(obj.*ptr));")
    lines.append("    return static_cast<size_t>(mem - base);")
    lines.append("}")
    lines.append("")

    for i in range(1, count + 1):
        cls = class_name(i)
        checksum = checksum_name()
        checksum_expected = sum(i * 1000 + f_idx for f_idx in range(fields_per_class))
        lines.append(f"int validate_{i:04d}(TimingSummary& summary) {{")
        lines.append(f"    using cls = {cls};")
        lines.append("    cls obj;")
        lines.append("    int errors = 0;")
        lines.append("    const std::size_t expected_offsets[] = {")
        for f_idx in range(fields_per_class):
            lines.append(f"        offset_of_reflected(obj, &cls::{field_name(f_idx)}),")
        lines.append("    };")
        lines.append("    static constexpr const char* expected_names[] = {")
        for f_idx in range(fields_per_class):
            lines.append(f'        "{field_name(f_idx)}",')
        lines.append("    };")
        lines.append("    std::size_t index = 0;")
        lines.append(f"    SRefl::for_each_field<cls>([&](auto member, std::string_view name) {{")
        lines.append(f"        if (index >= {fields_per_class}) {{ ++errors; return; }}")
        lines.append("        const auto begin = std::chrono::steady_clock::now();")
        lines.append("        const auto meta_begin = begin;")
        lines.append("        if (name != expected_names[index]) ++errors;")
        lines.append("        const auto meta_end = std::chrono::steady_clock::now();")
        lines.append("        const auto value_begin = meta_end;")
        lines.append("        const int32_t actual = obj.*member;")
        lines.append("        const size_t actual_offset = offset_of_reflected(obj, member);")
        lines.append(f"        if (actual != {i * 1000} + static_cast<int32_t>(index)) ++errors;")
        lines.append("        if (actual_offset != expected_offsets[index]) ++errors;")
        lines.append("        const auto value_end = std::chrono::steady_clock::now();")
        lines.append("        const int64_t meta_ns =")
        lines.append("            std::chrono::duration_cast<std::chrono::nanoseconds>(meta_end - meta_begin).count();")
        lines.append("        const int64_t value_ns =")
        lines.append(
            "            std::chrono::duration_cast<std::chrono::nanoseconds>(value_end - value_begin).count();"
        )
        lines.append("        const int64_t total_ns =")
        lines.append("            std::chrono::duration_cast<std::chrono::nanoseconds>(value_end - begin).count();")
        lines.append("        summary.metadata_check_ns += meta_ns;")
        lines.append("        summary.value_check_ns += value_ns;")
        lines.append("        summary.total_ns += total_ns;")
        lines.append("        ++summary.rows;")
        lines.append("        ++index;")
        lines.append("    });")
        lines.append(f"    if (index != {fields_per_class}) ++errors;")
        lines.append("")
        lines.append("    bool saw_checksum = false;")
        lines.append(f"    SRefl::for_each_method<cls>([&](auto method, std::string_view name) {{")
        lines.append(f'        if (name != "{checksum}") return;')
        lines.append("        if constexpr (std::is_member_function_pointer_v<std::remove_cv_t<decltype(method)>>) {")
        lines.append("            const auto begin = std::chrono::steady_clock::now();")
        lines.append("            const auto meta_begin = begin;")
        lines.append("            const auto meta_end = meta_begin;")
        lines.append("            const auto value_begin = meta_end;")
        lines.append("            const int64_t actual = (obj.*method)();")
        lines.append("            if (actual != static_cast<int64_t>(")
        lines.append(f"                    {checksum_expected}LL)) ++errors;")
        lines.append("            const auto value_end = std::chrono::steady_clock::now();")
        lines.append("            const int64_t meta_ns =")
        lines.append(
            "                std::chrono::duration_cast<std::chrono::nanoseconds>(meta_end - meta_begin).count();"
        )
        lines.append("            const int64_t value_ns =")
        lines.append(
            "                std::chrono::duration_cast<std::chrono::nanoseconds>(value_end - value_begin).count();"
        )
        lines.append("            const int64_t total_ns =")
        lines.append("                std::chrono::duration_cast<std::chrono::nanoseconds>(value_end - begin).count();")
        lines.append("            summary.metadata_check_ns += meta_ns;")
        lines.append("            summary.value_check_ns += value_ns;")
        lines.append("            summary.total_ns += total_ns;")
        lines.append("            ++summary.rows;")
        lines.append("            saw_checksum = true;")
        lines.append("        }")
        lines.append("    });")
        lines.append("    if (!saw_checksum) ++errors;")
        lines.append("    return errors;")
        lines.append("}")
        lines.append("")

    lines.append("int main() {")
    lines.append("    TimingSummary summary{};")
    lines.append("    int total_errors = 0;")
    for i in range(1, count + 1):
        lines.append(f"    total_errors += validate_{i:04d}(summary);")
    lines.append("    const int64_t total_ns = summary.total_ns;")
    lines.append("    const int64_t metadata_ns = summary.metadata_check_ns;")
    lines.append("    const int64_t value_ns = summary.value_check_ns;")
    lines.append("    const int64_t overhead_ns = total_ns - metadata_ns - value_ns;")
    lines.append("    const long long per_row_avg_ns =")
    lines.append("        summary.rows == 0 ? 0 : static_cast<long long>(total_ns / summary.rows);")
    lines.append(f'    printf("Validated classes: {count}\\n");')
    lines.append('    printf("Metadata errors: %d\\n", total_errors);')
    lines.append('    printf("Runtime validation total ns: %lld\\n", static_cast<long long>(total_ns));')
    lines.append('    printf("Runtime metadata check ns: %lld\\n", static_cast<long long>(metadata_ns));')
    lines.append('    printf("Runtime value check ns: %lld\\n", static_cast<long long>(value_ns));')
    lines.append('    printf("Runtime overhead ns: %lld\\n", static_cast<long long>(overhead_ns));')
    lines.append('    printf("Per class avg ns: %lld\\n", per_row_avg_ns);')
    lines.append('    printf("Runtime metadata enabled: 0\\n");')
    lines.append('    printf("Runtime metadata report: disabled\\n");')
    lines.append("    if (total_errors == 0) {")
    lines.append('        printf("Verification passed\\n");')
    lines.append("    } else {")
    lines.append('        printf("Verification failed\\n");')
    lines.append("    }")
    lines.append("    return total_errors == 0 ? 0 : 1;")
    lines.append("}")
    return "\n".join(lines) + "\n"


def generate_cmake(mics_dir: Path) -> str:
    include_dir = (mics_dir / "include").as_posix()
    hlmd_include_dir = (mics_dir / "HLMD").as_posix()
    return f"""cmake_minimum_required(VERSION 3.20)
project(ReflectionGarbageStressStd LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(reflect_stress main.cpp)
target_compile_definitions(reflect_stress PRIVATE SKL_MICS_USE_STD_REFLECTION=1)
target_compile_options(reflect_stress PRIVATE -freflection)
target_include_directories(reflect_stress PRIVATE
    "${{CMAKE_CURRENT_SOURCE_DIR}}"
    "{include_dir}"
    "{hlmd_include_dir}"
)
"""


def generate_readme(count: int, fields_per_class: int, inheritance_chain: int) -> str:
    return f"""# C++26 std::meta Reflection Stress Project

Generated by `tools/generate_std_stress_project.py`.

## Parameters
- Classes: {count}
- Fields per class: {fields_per_class}
- Inheritance chain depth: {inheritance_chain}

## Running
```bash
python run_stress.py
```

The generated main validates the same classes as the macro stress project, but
uses `SRefl::for_each_field` and `SRefl::for_each_method` instead of
`TypeInfo<T>::Registry::_field`.

Requires GCC 16+ with `-std=c++26 -freflection`; `MICS_STD_REFLECTION=ON` is
baked into the generated CMake target.
"""


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, default=1000)
    parser.add_argument("--fields-per-class", type=int, default=100)
    parser.add_argument("--inheritance-chain", type=int, default=10)
    parser.add_argument("--output", type=Path, default=Path("stress_project_std"))
    args = parser.parse_args()

    if args.count <= 0 or args.fields_per_class <= 0 or args.inheritance_chain <= 0:
        parser.error("class count, fields per class and inheritance chain must be positive")

    output_dir = args.output
    output_dir.mkdir(parents=True, exist_ok=True)

    mics_dir = Path(__file__).resolve().parent.parent
    (output_dir / "generated_classes.hpp").write_text(
        generate_header(args.count, args.fields_per_class, args.inheritance_chain), encoding="utf-8"
    )
    (output_dir / "main.cpp").write_text(generate_main_cpp(args.count, args.fields_per_class), encoding="utf-8")
    (output_dir / "CMakeLists.txt").write_text(generate_cmake(mics_dir), encoding="utf-8")
    shutil.copy(Path(__file__).resolve().parent / "run_stress.py", output_dir / "run_stress.py")
    (output_dir / "README.md").write_text(
        generate_readme(args.count, args.fields_per_class, args.inheritance_chain), encoding="utf-8"
    )

    print(f"[OK] Generated std reflection stress project at: {output_dir.resolve()}")
    print(f"[OK] Class count: {args.count}")


if __name__ == "__main__":
    main()
