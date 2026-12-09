#!/usr/bin/env python3
"""Micro-benchmark the macro and C++26 std::meta backends through mcpp.

The old header-only harness is replaced by the generated mcpp projects in
``compare_stress_backends.py``. ``--types``/``--fields`` map to its
``--count``/``--fields-per-class``; ``--repeat`` and ``--compiler`` are kept
for command-line compatibility (mcpp selects the toolchain).
"""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--types", type=int, default=64)
    parser.add_argument("--fields", type=int, default=8)
    parser.add_argument("--repeat", type=int, default=1, help="accepted for compatibility")
    parser.add_argument("--compiler", default="", help="accepted for compatibility; mcpp picks the toolchain")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    command = [
        sys.executable,
        str(Path(__file__).resolve().parent / "compare_stress_backends.py"),
        "--count",
        str(args.types),
        "--fields-per-class",
        str(args.fields),
    ]
    if args.json:
        command.append("--json")
    return subprocess.run(command).returncode


if __name__ == "__main__":
    raise SystemExit(main())
