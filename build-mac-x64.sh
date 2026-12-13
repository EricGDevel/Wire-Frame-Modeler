#!/bin/bash
set -e

if ! command -v make >/dev/null 2>&1; then
    echo "Error: 'make' is not installed." >&2
    echo "Please install Xcode Command Line Tools by running: xcode-select --install" >&2
    exit 1
fi

SRC_ROOT="$(cd "$(dirname "$0")" && pwd)"
pushd "$SRC_ROOT" 1>/dev/null

echo "Building CG Skeleton (macOS x64)"
make PLATFORM=mac-x64 "$@"

popd 1>/dev/null
