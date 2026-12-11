from __future__ import annotations

import os
from pathlib import Path


def _rel(target: Path, start: Path) -> str:
    return Path(os.path.relpath(target, start)).as_posix()


def render_mcpp_toml(
    name: str,
    output_dir: Path,
    mics_dir: Path,
    *,
    standard: str = "c++23",
    features: tuple[str, ...] = (),
) -> str:
    """Render an mcpp manifest for a generated stress project."""
    umbrella = mics_dir / "packages" / "mics"
    dependency = f'skl.mics = {{ path = "{_rel(umbrella, output_dir)}"'
    if features:
        dependency += ", features = [" + ", ".join(f'"{feature}"' for feature in features) + "]"
    dependency += " }"
    lines = [
        "[package]",
        'namespace = "mics"',
        f'name = "{name}"',
        'version = "0.0.0"',
        'description = "MICS generated reflection stress project"',
        'license = "Apache-2.0"',
        f'standard = "{standard}"',
        "",
        "[dependencies]",
        dependency,
        "",
        "[build]",
        'sources = ["main.cpp"]',
        f'include_dirs = ["{_rel(mics_dir, output_dir)}"]',
        "",
        "[targets.reflect_stress]",
        'kind = "bin"',
        'main = "main.cpp"',
    ]
    return "\n".join(lines) + "\n"


def render_build_mcpp() -> str:
    """C++26 reflection flags for the std::meta stress variant."""
    return """import mcpp;

int main() {
    mcpp::cxxflag("-std=c++26");
    mcpp::cxxflag("-freflection");
    mcpp::cxxflag("-DSKL_MICS_USE_STD_REFLECTION");
    return 0;
}
"""
