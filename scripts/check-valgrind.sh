#!/usr/bin/env bash
# Compiles unit tests with debug symbols into an isolated build directory (build/valgrind)
# and runs them under Valgrind Memcheck to catch leaks, invalid reads/writes, and uninitialized values.
#
# Usage: ./scripts/check-valgrind.sh [suite-or-test ...] (default: all tests)
#   Examples:
#     ./scripts/check-valgrind.sh
#     ./scripts/check-valgrind.sh obj zbuffer
#     ./scripts/check-valgrind.sh renderer

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    echo "Usage: $0 [suite-or-test ...] (default: all tests)"
    echo "Example: $0 obj zbuffer"
    exit 0
fi

if ! command -v valgrind >/dev/null 2>&1; then
    echo "Error: 'valgrind' is not installed." >&2
    echo "Install it first (e.g. 'sudo pacman -S valgrind' on Arch or 'sudo apt install valgrind' on Debian/Ubuntu)." >&2
    exit 1
fi

build_dir="build/valgrind"
dbg_flags="-O0 -g -fno-omit-frame-pointer"

# Discover all test sources
mapfile -t all_srcs < <(find tests -maxdepth 2 -name '*.c' | sort)
selected_bins=()

if [[ $# -eq 0 ]]; then
    for src in "${all_srcs[@]}"; do
        selected_bins+=("${build_dir}/${src%.c}")
    done
else
    for filter in "$@"; do
        filter="${filter#test-}"
        matched=false
        for src in "${all_srcs[@]}"; do
            rel="${src#tests/}"        # e.g. renderer/zbuffer.c
            stem="${rel%.c}"           # e.g. renderer/zbuffer
            suite="${rel%%/*}"         # e.g. renderer
            name="$(basename "$stem")" # e.g. zbuffer
            if [[ "$filter" == "$name" || "$filter" == "$suite" || "$filter" == "$stem" ]]; then
                selected_bins+=("${build_dir}/${src%.c}")
                matched=true
            fi
        done
        if [[ "$matched" == false ]]; then
            echo "Error: No test matching '$filter' found under tests/." >&2
            exit 1
        fi
    done
fi

# Deduplicate selected binaries
mapfile -t selected_bins < <(printf '%s\n' "${selected_bins[@]}" | sort -u)

echo "Building debug test binaries in $build_dir..."
make BUILD_DIR="$build_dir" OPT="$dbg_flags" "${selected_bins[@]}"

valgrind_args=(
    --leak-check=full
    --show-leak-kinds=all
    --errors-for-leak-kinds=definite,indirect
    --track-origins=yes
    --error-exitcode=1
)

failed=0
for bin in "${selected_bins[@]}"; do
    echo "--> Valgrind: $bin"
    if ! valgrind "${valgrind_args[@]}" "./$bin"; then
        failed=$((failed + 1))
    fi
    echo ""
done

if (( failed != 0 )); then
    echo "$failed test binary(s) failed Valgrind checks." >&2
    exit 1
fi
echo "All ${#selected_bins[@]} test binary(s) passed Valgrind cleanly."
