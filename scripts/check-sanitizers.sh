#!/usr/bin/env bash
# Compiles and runs unit tests with AddressSanitizer + UndefinedBehaviorSanitizer
# in an isolated build directory (build/sanitizers) so normal build artifacts stay untouched.
# Usage: ./scripts/check-sanitizers.sh [make-test-target ...] (default: test)

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    echo "Usage: $0 [make-test-target ...] (default: test)"
    echo "Example: $0 test-obj test-renderer"
    exit 0
fi

targets=("$@")
if [[ ${#targets[@]} -eq 0 ]]; then
    targets=(test)
fi

san_flags="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1:halt_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1:halt_on_error=1}"

echo "Running sanitizers (ASan + UBSan) for: ${targets[*]}"
make BUILD_DIR=build/sanitizers OPT="$san_flags" "${targets[@]}"
