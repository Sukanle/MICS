#!/usr/bin/env python3
"""Generate and compare the macro and C++26 std::meta stress projects.

Both variants use the same class bodies.  The macro project registers each
field/method with SKL_RFS_*; the std project validates them through
SRefl::for_each_field / SRefl::for_each_method.

The comparison reports build time, binary size and runtime validation metrics.
It is a generated-workload comparison, not an application benchmark.
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
MICS_DIR = TOOLS_DIR.parent


def newest_stress_csv(project_dir: Path) -> Path:
    files = sorted((project_dir / "reports").glob("stress_*.csv"), key=lambda p: p.stat().st_mtime)
    if not files:
        raise RuntimeError(f"no stress_*.csv in {project_dir / 'reports'}")
    return files[-1]


def read_metrics(project_dir: Path) -> dict[str, str]:
    path = newest_stress_csv(project_dir)
    with path.open("r", encoding="utf-8", newline="") as fp:
        rows = list(csv.reader(fp))
    return {row[0]: row[1] for row in rows[1:] if len(row) >= 2}


def generate_and_run(
    backend: str, generator: str, output: Path, count: int, fields: int, chain: int
) -> dict[str, object]:
    if output.exists():
        shutil.rmtree(output)
    gen = TOOLS_DIR / generator
    subprocess.run(
        [
            sys.executable,
            str(gen),
            "--count",
            str(count),
            "--fields-per-class",
            str(fields),
            "--inheritance-chain",
            str(chain),
            "--output",
            str(output),
        ],
        check=True,
        cwd=str(MICS_DIR),
        capture_output=True,
        text=True,
    )
    proc = subprocess.run(
        [sys.executable, str(output / "run_stress.py"), "--print-summary"],
        cwd=str(output),
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0:
        sys.stderr.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        raise SystemExit(f"{backend} stress run failed with exit {proc.returncode}")

    metrics = read_metrics(output)
    if metrics.get("verification") != "passed":
        raise SystemExit(f"{backend} verification failed: {metrics}")
    return {
        "backend": backend,
        "build_ms": round(int(metrics.get("build_ns", "0")) / 1_000_000.0, 2),
        "configure_ms": round(int(metrics.get("configure_ns", "0")) / 1_000_000.0, 2),
        "binary_bytes": int(metrics.get("binary_size_bytes", "-1")),
        "runtime_total_ns": int(metrics.get("runtime_validation_total_ns", "0")),
        "runtime_metadata_ns": int(metrics.get("runtime_metadata_check_ns", "0")),
        "runtime_value_ns": int(metrics.get("runtime_value_check_ns", "0")),
        "classes": int(metrics.get("validated_classes", "0")),
        "verification": metrics.get("verification", "unknown"),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, default=100)
    parser.add_argument("--fields-per-class", type=int, default=20)
    parser.add_argument("--inheritance-chain", type=int, default=10)
    parser.add_argument(
        "--workspace",
        type=Path,
        default=Path(tempfile.gettempdir()) / "mics-stress-compare",
        help="Directory for the generated projects",
    )
    parser.add_argument(
        "--include-compact",
        action="store_true",
        help="Also build the compact {name, member pointer} table prototype",
    )
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    workspace = args.workspace.resolve()
    workspace.mkdir(parents=True, exist_ok=True)

    macro = generate_and_run(
        "macro",
        "generate_stress_project.py",
        workspace / "macro",
        args.count,
        args.fields_per_class,
        args.inheritance_chain,
    )
    std = generate_and_run(
        "std",
        "generate_std_stress_project.py",
        workspace / "std",
        args.count,
        args.fields_per_class,
        args.inheritance_chain,
    )
    compact = None
    if args.include_compact:
        compact = generate_and_run(
            "compact",
            "generate_compact_stress_project.py",
            workspace / "compact",
            args.count,
            args.fields_per_class,
            args.inheritance_chain,
        )

    ratio = {
        "build": round(std["build_ms"] / macro["build_ms"], 3) if macro["build_ms"] else None,
        "binary": round(std["binary_bytes"] / macro["binary_bytes"], 3) if macro["binary_bytes"] else None,
        "runtime": round(std["runtime_total_ns"] / macro["runtime_total_ns"], 3) if macro["runtime_total_ns"] else None,
    }

    result = {
        "count": args.count,
        "fields_per_class": args.fields_per_class,
        "inheritance_chain": args.inheritance_chain,
        "macro": macro,
        "std": std,
        "std_over_macro": ratio,
    }
    if compact is not None:
        result["compact"] = compact
        result["compact_over_macro"] = {
            "build": round(compact["build_ms"] / macro["build_ms"], 3) if macro["build_ms"] else None,
            "binary": round(compact["binary_bytes"] / macro["binary_bytes"], 3) if macro["binary_bytes"] else None,
            "runtime": round(compact["runtime_total_ns"] / macro["runtime_total_ns"], 3)
            if macro["runtime_total_ns"]
            else None,
        }

    if args.json:
        print(json.dumps(result, indent=2))
        return 0

    print(f"workload: {args.count} classes x {args.fields_per_class} fields, chain {args.inheritance_chain}")
    print(f"{'backend':<8} {'build_ms':>10} {'binary_B':>10} {'runtime_ns':>12} {'meta_ns':>10} {'value_ns':>10}")
    rows = [macro, std]
    if compact is not None:
        rows.append(compact)
    for row in rows:
        print(
            f"{row['backend']:<8} {row['build_ms']:>10.2f} {row['binary_bytes']:>10} "
            f"{row['runtime_total_ns']:>12} {row['runtime_metadata_ns']:>10} {row['runtime_value_ns']:>10}"
        )
    print(f"std/macro: build {ratio['build']}x, binary {ratio['binary']}x, runtime {ratio['runtime']}x")
    if compact is not None:
        compact_ratio = result["compact_over_macro"]
        print(
            f"compact/macro: build {compact_ratio['build']}x, binary {compact_ratio['binary']}x, "
            f"runtime {compact_ratio['runtime']}x"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
