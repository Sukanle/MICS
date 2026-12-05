#!/usr/bin/env python3
"""Generate a compact-table variant of the reflection stress project.

This variant uses the MICS SKL_RFS_TABLE_* / SKL_RFS_METHOD_TABLE_* macros:
each class gets a flat homogeneous table of {name, member pointer} entries, so
the validation harness does not materialize a distinct field_traits type or a
named Registry::_field object per field.
"""

from __future__ import annotations

import argparse
import shutil
from pathlib import Path

from generate_stress_project import class_base, class_name, checksum_name, field_name


def generate_header(count: int, fields_per_class: int, inheritance_chain: int) -> str:
    lines = ["#pragma once", '#include "SKL/MICS/MICS.h"', "#include <stdint.h>", ""]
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
    ]
    for i in range(1, count + 1):
        cls = class_name(i)
        lines.append(f"SKL_RFS_TABLE_BEGIN(fields_{i:04d})")
        for f_idx in range(fields_per_class):
            lines.append(f"SKL_RFS_TABLE_FIELD({cls}, {field_name(f_idx)})")
        lines.append("SKL_RFS_TABLE_END()")
        lines.append("")
        lines.append(f"SKL_RFS_METHOD_TABLE_BEGIN(methods_{i:04d})")
        lines.append(f"SKL_RFS_METHOD({cls}, {checksum_name()})")
        lines.append("SKL_RFS_METHOD_TABLE_END()")
        lines.append("")

    lines += [
        "int main() {",
        "    int errors = 0;",
        "    int64_t rows = 0;",
        "    const auto begin = std::chrono::steady_clock::now();",
    ]
    for i in range(1, count + 1):
        expected = sum(i * 1000 + f for f in range(fields_per_class))
        lines.append("    {")
        lines.append(f"        {class_name(i)} obj;")
        lines.append("        static constexpr const char* expected_names[] = {")
        for f_idx in range(fields_per_class):
            lines.append(f'            "{field_name(f_idx)}",')
        lines.append("        };")
        lines.append("        std::size_t index = 0;")
        lines.append(f"        SRefl::for_each_table_field(fields_{i:04d}, [&](const auto& field) {{")
        lines.append(f"            if (index >= {fields_per_class}) {{ ++errors; return; }}")
        lines.append("            if (std::string_view(field.name) != expected_names[index]) ++errors;")
        lines.append(f"            if (obj.*(field.ptr) != {i * 1000} + static_cast<int32_t>(index)) ++errors;")
        lines.append("            ++index;")
        lines.append("            ++rows;")
        lines.append("        });")
        lines.append(f"        if (index != {fields_per_class}) ++errors;")
        lines.append("        bool saw_checksum = false;")
        lines.append(f"        SRefl::for_each_table_method(methods_{i:04d}, [&](const auto& method) {{")
        lines.append(f'            if (std::string_view(method.name) != "{checksum_name()}") return;')
        lines.append("            saw_checksum = true;")
        lines.append(f"            if ((obj.*(method.ptr))() != static_cast<int64_t>({expected}LL)) ++errors;")
        lines.append("            ++rows;")
        lines.append("        });")
        lines.append("        if (!saw_checksum) ++errors;")
        lines.append("    }")
    lines += [
        "    const auto end = std::chrono::steady_clock::now();",
        "    const int64_t total_ns =",
        "        std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count();",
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


def generate_cmake(mics_dir: Path) -> str:
    include_dir = (mics_dir / "include").as_posix()
    hlmd_include_dir = (mics_dir / "HLMD").as_posix()
    return f"""cmake_minimum_required(VERSION 3.20)
project(ReflectionGarbageStressCompact LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(reflect_stress main.cpp)
target_include_directories(reflect_stress PRIVATE
    "${{CMAKE_CURRENT_SOURCE_DIR}}"
    "{include_dir}"
    "{hlmd_include_dir}"
)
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
    mics_dir = Path(__file__).resolve().parent.parent
    (output / "generated_classes.hpp").write_text(
        generate_header(args.count, args.fields_per_class, args.inheritance_chain), encoding="utf-8"
    )
    (output / "main.cpp").write_text(generate_main_cpp(args.count, args.fields_per_class), encoding="utf-8")
    (output / "CMakeLists.txt").write_text(generate_cmake(mics_dir), encoding="utf-8")
    shutil.copy(Path(__file__).resolve().parent / "run_stress.py", output / "run_stress.py")
    (output / "README.md").write_text(
        f"""# Compact Macro Stress Project

Generated by `tools/generate_compact_stress_project.py`.

Classes: {args.count}, fields per class: {args.fields_per_class}, inheritance
chain: {args.inheritance_chain}. The generated tables use
`SKL_RFS_TABLE_*` / `SKL_RFS_METHOD_TABLE_*` and contain
{{name, member pointer}} entries instead of per-field `field_traits` objects.
""",
        encoding="utf-8",
    )
    print(f"[OK] Generated compact stress project at: {output.resolve()}")


if __name__ == "__main__":
    main()
