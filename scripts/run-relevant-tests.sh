#!/usr/bin/env bash
# Builds the project and runs only the unit test targets relevant to the changed files.
# Intended for use as a pre-commit hook (filenames passed as arguments).

set -euo pipefail

run_all=false
declare -A targets=()

add_target() {
    targets["$1"]=1
}

for file in "$@"; do
    # Normalize leading ./ if present
    file="${file#./}"
    case "$file" in
        Makefile|src/math/math.h|tests/test_common.h)
            run_all=true
            ;;
        src/scene/model.h|src/scene/model.c)
            add_target test-model
            add_target test-renderer
            add_target test-ui
            ;;
        src/scene/primitives.h)
            add_target test-primitives
            add_target test-pipeline
            ;;
        src/scene/scene.h|src/scene/scene.c)
            add_target test-ui
            add_target test-renderer
            ;;
        src/ui/interface.h|src/ui/interface.c)
            add_target test-ui
            ;;
        src/renderer/renderer.h|src/renderer/renderer.c)
            add_target test-renderer
            add_target test-ui
            ;;
        src/renderer/wireframe.h|src/renderer/wireframe.c)
            add_target test-pipeline
            add_target test-liang_barsky
            ;;
        src/renderer/zbuffer.h|src/renderer/zbuffer.c)
            add_target test-zbuffer
            add_target test-shading
            ;;
        src/renderer/shading.h|src/renderer/shading.c)
            add_target test-shading
            add_target test-zbuffer
            ;;
        src/renderer/effects.h|src/renderer/effects.c)
            add_target test-zbuffer
            ;;
        models/*.obj)
            add_target test-obj
            ;;
        tests/*/*.c)
            test_name="$(basename "$file" .c)"
            add_target "test-${test_name}"
            ;;
        src/main.c|src/renderer/renderer-gl.h|src/renderer/renderer-gl.c)
            # Build-only: verified by `make` below
            ;;
        *)
            # Unknown C/header file: remind to map it and safely run all tests
            echo "Note: '$file' is not mapped in scripts/run-relevant-tests.sh — consider updating the script."
            run_all=true
            ;;
    esac
done

# Always ensure the main executable builds cleanly
make

if [[ "$run_all" == true ]]; then
    echo "Running all unit tests (core file changed)..."
    make test
    exit 0
fi

# Drop individual targets that are already covered by a broader suite target
if [[ -n "${targets[test-renderer]:-}" ]]; then
    unset 'targets[test-pipeline]' 'targets[test-liang_barsky]' 'targets[test-shading]' 'targets[test-zbuffer]'
fi
if [[ -n "${targets[test-model]:-}" ]]; then
    unset 'targets[test-obj]' 'targets[test-primitives]'
fi
if [[ -n "${targets[test-math]:-}" ]]; then
    unset 'targets[test-mat2]' 'targets[test-mat3]' 'targets[test-mat4]' 'targets[test-vec3]'
fi
if [[ -n "${targets[test-ui]:-}" ]]; then
    unset 'targets[test-scene_and_ui]'
fi

if [[ ${#targets[@]} -eq 0 ]]; then
    echo "Build succeeded; no unit tests directly impacted by changed files."
    exit 0
fi

# Sort targets deterministically for clean output
mapfile -t sorted_targets < <(printf '%s\n' "${!targets[@]}" | sort)
echo "Running relevant test targets: ${sorted_targets[*]}"
for target in "${sorted_targets[@]}"; do
    make "$target"
done
