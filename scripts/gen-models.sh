#!/usr/bin/env bash
# Regenerates cube.obj, sphere.obj, and monkey.obj in models/ using headless Blender
# (works with either native `blender` in PATH or Flatpak `org.blender.Blender`).
#
# Usage: ./scripts/gen-models.sh

set -euo pipefail

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    echo "Usage: $0"
    echo "Regenerates cube.obj, sphere.obj, and monkey.obj in models/ via headless Blender."
    exit 0
fi

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
py_script="$repo_root/scripts/gen_models.py"

if [[ ! -f "$py_script" ]]; then
    echo "Error: '$py_script' not found." >&2
    exit 1
fi

# Detect native Blender, macOS Blender.app, or Flatpak Blender (user or system installation)
if command -v blender >/dev/null 2>&1; then
    blender_cmd=(blender)
elif [[ -x "/Applications/Blender.app/Contents/MacOS/Blender" ]]; then
    blender_cmd=("/Applications/Blender.app/Contents/MacOS/Blender")
elif command -v flatpak >/dev/null 2>&1 && flatpak info org.blender.Blender >/dev/null 2>&1; then
    blender_cmd=(flatpak run org.blender.Blender)
else
    echo "Error: Blender not found (checked 'blender' in PATH, Blender.app, and Flatpak 'org.blender.Blender')." >&2
    exit 1
fi

# Pass an absolute path because Flatpak Blender resolves relative --python paths against /app/blender/
"${blender_cmd[@]}" --background --python "$py_script"

echo ""
for name in cube.obj sphere.obj monkey.obj; do
    f="$repo_root/models/$name"
    if [[ -f "$f" ]]; then
        v="$(grep -c '^v ' "$f" || true)"
        vt="$(grep -c '^vt ' "$f" || true)"
        vn="$(grep -c '^vn ' "$f" || true)"
        faces="$(grep -c '^f ' "$f" || true)"
        size="$(du -h "$f" | cut -f1)"
        echo "  models/$name: v=$v, vt=$vt, vn=$vn, f=$faces ($size)"
    fi
done
