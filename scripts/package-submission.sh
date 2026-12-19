#!/usr/bin/env bash
# Builds, tests, and packages a clean submission zip while verifying the course's 1 MB per-file limit.
# Usage: ./scripts/package-submission.sh [output.zip] [--skip-tests]

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"

out_zip="submission.zip"
skip_tests=false

for arg in "$@"; do
    case "$arg" in
        --skip-tests)
            skip_tests=true
            ;;
        -h|--help)
            echo "Usage: $0 [output.zip] [--skip-tests]"
            exit 0
            ;;
        *)
            out_zip="$arg"
            [[ "$out_zip" == *.zip ]] || out_zip="${out_zip}.zip"
            ;;
    esac
done

if ! command -v zip >/dev/null 2>&1; then
    echo "Error: 'zip' is not installed." >&2
    exit 1
fi

if [[ "$skip_tests" == false ]]; then
    echo "Building and running full test suite..."
    make
    make test
fi

rm -f "$out_zip"
zip -rq "$out_zip" . \
    -x ".git/*" \
       "build/*" \
       ".cache/*" \
       "00_notes/*" \
       "cg" \
       "cg.exe" \
       "compile_commands.json" \
       "lib/lib-*/*" \
       "*.zip"

# Verify no single uncompressed file in the archive exceeds 1 MB (1,048,576 bytes)
max_bytes=1048576
oversized=0
while read -r size path; do
    if [[ "$size" =~ ^[0-9]+$ ]] && (( size > max_bytes )); then
        echo "Error: '$path' is $((size / 1024)) KB (> 1 MB limit)." >&2
        oversized=1
    fi
done < <(unzip -l "$out_zip" | awk 'NR>3 && NF>=4 && $1 ~ /^[0-9]+$/ { print $1, $4 }')

if (( oversized != 0 )); then
    rm -f "$out_zip"
    exit 1
fi

echo "Created $out_zip ($(du -h "$out_zip" | cut -f1)) — all files under 1 MB."
