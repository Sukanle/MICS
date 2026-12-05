#!/ usr / bin / env python3
"""Micro-benchmark the macro and C++26 std::meta reflection backends.

The benchmark generates the same N structs with M int fields twice:

* macro backend: SKL_RFS_CLASS + SKL_RFS_PROPERTY per field, compiled as C++17
* std backend:   SRefl::field_table<T> / field_count<T>, compiled as C++26
                 with -freflection and SKL_MICS_USE_STD_REFLECTION=1

It measures wall-clock compilation time and object size.  This is a
front-end/boilerplate micro-benchmark, not a claim about application build
times: the two variants use different language standards and the std backend
also carries the <meta> implementation.

Usage:
    python3 tools/bench_std_reflection.py
    python3 tools/bench_std_reflection.py --types 64 --fields 8 --repeat 5
    python3 tools/bench_std_reflection.py --compiler g++-16 --json
"""

from __future__ import annotations

import argparse
import json
import os
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
INCLUDE_DIR = REPO_ROOT / "include"
HLMD_DIR = REPO_ROOT / "HLMD"


def make_structs(types: int, fields: int) -> tuple[str, str]:
    declarations = []
    registrations = []
    assertions = []
    for t in range(types):
        name = f"BenchType{t}"
        members = "\n".join(f"    int f{i};" for i in range(fields))
        declarations.append(f"struct {name} {{\n{members}\n}};")
        registrations.append(f"SKL_RFS_CLASS({name})")
        registrations.extend(f"SKL_RFS_PROPERTY(f{i})" for i in range(fields))
        registrations.append("SKL_RFS_CLASS();")
        assertions.append(f'static_assert(SRefl::field_count<{name}>() == {fields}, "{name}");')
    return "\n".join(declarations), "\n".join(registrations), "\n".join(assertions)


def source_macro(types: int, fields: int) -> str:
    declarations, registrations, _ = make_structs(types, fields)
    return f'#include "SKL/MICS/MICS.h"\n\n{declarations}\n\n{registrations}\n\nint main() {{ return 0; }}\n'


def source_std(types: int, fields: int) -> str:
    declarations, _, assertions = make_structs(types, fields)
    return f'#include "SKL/MICS/MICS.h"\n\n{declarations}\n\n{assertions}\n\nint main() {{ return 0; }}\n'


def compile_once(compiler: str, source: Path, output: Path, std: str, reflection: bool) -> float:
    command = [
        compiler,
        f"-std={std}",
        "-O2",
        "-I",
        str(INCLUDE_DIR),
        "-I",
        str(HLMD_DIR),
    ]
    if reflection:
        command.extend(["-DSKL_MICS_USE_STD_REFLECTION=1", "-freflection"])
    command.extend(["-c", str(source), "-o", str(output)])
    start = time.perf_counter()
    result = subprocess.run(command, capture_output=True, text=True)
    elapsed = time.perf_counter() - start
    if result.returncode != 0:
        sys.stderr.write(result.stderr)
        raise SystemExit(f"compile failed: {' '.join(command)}")
    return elapsed


def measure(compiler: str, source_text: str, std: str, reflection: bool, repeat: int) -> tuple[float, int]:
    with tempfile.TemporaryDirectory(prefix="mics-bench-") as temp:
        temp_path = Path(temp)
        source = temp_path / "bench.cpp"
        output = temp_path / "bench.o"
        source.write_text(source_text)
        times = [compile_once(compiler, source, output, std, reflection) for _ in range(repeat)]
        return statistics.median(times), output.stat().st_size


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--types", type=int, default=64)
    parser.add_argument("--fields", type=int, default=8)
    parser.add_argument("--repeat", type=int, default=5)
    parser.add_argument("--compiler", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    if args.types < 1 or args.fields < 1 or args.repeat < 1:
        parser.error("--types, --fields and --repeat must be positive")

    macro_ms, macro_size = measure(args.compiler, source_macro(args.types, args.fields), "c++17", False, args.repeat)
    std_ms, std_size = measure(args.compiler, source_std(args.types, args.fields), "c++26", True, args.repeat)

    result = {
        "compiler": args.compiler,
        "types": args.types,
        "fields": args.fields,
        "repeat": args.repeat,
        "macro_ms": round(macro_ms * 1000.0, 2),
        "std_ms": round(std_ms * 1000.0, 2),
        "macro_object_bytes": macro_size,
        "std_object_bytes": std_size,
        "time_ratio": round(std_ms / macro_ms, 3) if macro_ms else None,
        "size_ratio": round(std_size / macro_size, 3) if macro_size else None,
    }

    if args.json:
        print(json.dumps(result, indent=2))
    else:
        print(f"compiler: {result['compiler']}")
        print(f"workload: {args.types} types x {args.fields} int fields, median of {args.repeat}")
        print(f"macro (C++17): {result['macro_ms']:.2f} ms, object {macro_size} bytes")
        print(f"std   (C++26): {result['std_ms']:.2f} ms, object {std_size} bytes")
        print(f"ratio: time {result['time_ratio']}, size {result['size_ratio']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
