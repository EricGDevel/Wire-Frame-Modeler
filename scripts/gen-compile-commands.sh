#!/usr/bin/env bash
# Regenerates compile_commands.json for all project .c modules and unit tests
# so clangd / clang-tidy have up-to-date compiler flags without needing `bear`.
# Usage: ./scripts/gen-compile-commands.sh

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"

cc_bin="$(command -v "${CC:-gcc}" || command -v cc || echo gcc)"

python3 - "$repo_root" "$cc_bin" <<'EOF'
import glob
import json
import os
import sys

root, cc = sys.argv[1], sys.argv[2]
common_flags = [
    "-Isrc",
    "-Ilib/include",
    "-std=c99",
    "-Wall",
    "-Wno-missing-braces",
    "-Wno-unused-function",
    "-O2",
]

entries = []

# Project source modules under src/
module_srcs = sorted(glob.glob("src/*.c") + glob.glob("src/*/*.c"))

for src in module_srcs:
    rel = os.path.relpath(src, "src")
    out = os.path.join("build", rel[:-2] + ".o")
    entries.append({
        "directory": root,
        "file": src,
        "output": out,
        "arguments": [cc, "-c", src, *common_flags, "-o", out],
    })

# Unit test sources
for src in sorted(glob.glob("tests/*.c") + glob.glob("tests/*/*.c")):
    out = os.path.join("build", src[:-2])
    entries.append({
        "directory": root,
        "file": src,
        "output": out,
        "arguments": [cc, "-c", src, *common_flags, "-o", out + ".o"],
    })

with open("compile_commands.json", "w", encoding="utf-8") as f:
    json.dump(entries, f, indent=2)
    f.write("\n")

print(f"Generated compile_commands.json with {len(entries)} entries.")
EOF
