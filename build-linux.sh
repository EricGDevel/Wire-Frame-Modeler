#!/bin/bash
set -e

if ! command -v make >/dev/null 2>&1; then
    echo "Error: 'make' is not installed." >&2
    echo "Please install GNU Make and try again (e.g., 'sudo apt install make', 'sudo dnf install make', or 'sudo pacman -S make')." >&2
    exit 1
fi

SRC_ROOT="$(cd "$(dirname "$0")" && pwd)"
pushd "$SRC_ROOT" 1>/dev/null

echo "Building CG Skeleton (Linux)"
make PLATFORM=linux "$@"

popd 1>/dev/null
