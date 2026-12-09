#!/usr/bin/env python3
"""
Generate single-file stb-style header for Bitsmap:
  single_include/bitsmap.hpp (zero external dependencies, pure C++20)

Source of truth remains include/bitsmap/* and src/core/*.
Run from repository root:
  python tools/amalgamate.py
"""

from __future__ import annotations

import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "single_include"


def read_text(rel_path: str) -> str:
    return (ROOT / rel_path).read_text(encoding="utf-8").replace("\r\n", "\n")


def strip_pragma_once(src: str) -> str:
    return re.sub(r"^\s*#pragma\s+once\s*$", "", src, flags=re.MULTILINE)


def strip_local_includes(src: str, patterns: list[str]) -> str:
    lines = []
    for line in src.splitlines():
        stripped = line.strip()
        if any(re.match(pat, stripped) for pat in patterns):
            continue
        lines.append(line)
    return "\n".join(lines)


def make_public_section() -> str:
    header_order = [
        ("include/bitsmap/types.hpp", []),
        ("include/bitsmap/palettes.hpp", [r'^#include\s+"bitsmap/types\.hpp"$']),
        (
            "include/bitsmap/processor.hpp",
            [
                r'^#include\s+"bitsmap/types\.hpp"$',
                r'^#include\s+"bitsmap/palettes\.hpp"$',
            ],
        ),
    ]
    chunks: list[str] = []
    for rel, patterns in header_order:
        src = strip_local_includes(strip_pragma_once(read_text(rel)), patterns)
        chunks.append(f"// --- {rel} ---\n" + src.strip())
    return "\n\n".join(chunks)


def make_core_impl() -> str:
    impl_files = [
        "src/core/internal.hpp",
        "src/core/palettes.cpp",
        "src/core/grid_snap.cpp",
        "src/core/dither.cpp",
        "src/core/processor.cpp",
    ]
    local_patterns = [
        r'^#include\s+"bitsmap/[^"]+"$',
        r'^#include\s+"internal\.hpp"$',
    ]
    chunks: list[str] = []
    for rel in impl_files:
        path = ROOT / rel
        if not path.exists():
            continue
        src = strip_local_includes(strip_pragma_once(read_text(rel)), local_patterns)
        chunks.append(f"// --- {rel} ---\n" + src.strip())
    return "\n\n".join(chunks)


def build_header() -> str:
    parts = [
        "// Bitsmap v0.1.0 — Single-File Header (Zero Dependencies)",
        "// Generated automatically by tools/amalgamate.py — DO NOT EDIT DIRECTLY.",
        "//",
        "// Usage:",
        "//   In ONE .cpp file:",
        "//     #define BITSMAP_IMPLEMENTATION",
        '//     #include "bitsmap.hpp"',
        "//   In all other files:",
        '//     #include "bitsmap.hpp"',
        "//",
        "//   Zero external dependencies. Requires C++20.",
        "",
        "#ifndef BITSMAP_HPP_INCLUDED",
        "#define BITSMAP_HPP_INCLUDED",
        "",
        make_public_section(),
        "",
        "#endif // BITSMAP_HPP_INCLUDED",
        "",
        "#ifdef BITSMAP_IMPLEMENTATION",
        "#ifndef BITSMAP_IMPLEMENTATION_INCLUDED",
        "#define BITSMAP_IMPLEMENTATION_INCLUDED",
        "",
        make_core_impl(),
        "",
        "#endif // BITSMAP_IMPLEMENTATION_INCLUDED",
        "#endif // BITSMAP_IMPLEMENTATION",
        "",
    ]
    return "\n".join(parts)


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out_path = OUT_DIR / "bitsmap.hpp"
    src = build_header()
    out_path.write_text(src, encoding="utf-8", newline="\n")
    print(f"Wrote {out_path.relative_to(ROOT)} ({len(src) / 1024:.1f} KB)")


if __name__ == "__main__":
    main()
