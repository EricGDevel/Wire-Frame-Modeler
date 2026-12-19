#!/usr/bin/env bash
# Optimizes an OBJ mesh for CPU/GPU rendering using headless Blender:
# merges seam duplicates, optionally decimates, applies smooth vertex normals,
# triangulates, keeps UVs (vt), and strips unused material (.mtl) references.
#
# Usage: ./scripts/optimize-obj.sh <input.obj> [ratio=1.0] [output.obj]
#   ratio: Decimate collapse ratio in (0, 1], e.g. 0.15 keeps ~15% of faces (default: 1.0 = no decimation).
#   output.obj: Defaults to overwriting <input.obj>.

set -euo pipefail

if [[ $# -lt 1 || "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    echo "Usage: $0 <input.obj> [ratio=1.0] [output.obj]"
    echo "Example: $0 models/dragon.obj 0.12 models/dragon_opt.obj"
    exit 0
fi

input_obj="$(realpath "$1")"
ratio="${2:-1.0}"
output_obj="${3:-$input_obj}"
output_obj="$(realpath -m "$output_obj")"

if [[ ! -f "$input_obj" ]]; then
    echo "Error: Input file '$input_obj' not found." >&2
    exit 1
fi

# Detect native Blender or Flatpak Blender
if command -v blender >/dev/null 2>&1; then
    blender_cmd=(blender)
elif command -v flatpak >/dev/null 2>&1 && flatpak info org.blender.Blender >/dev/null 2>&1; then
    blender_cmd=(flatpak run org.blender.Blender)
else
    echo "Error: Blender not found (checked 'blender' in PATH and Flatpak 'org.blender.Blender')." >&2
    exit 1
fi

before_size="$(du -h "$input_obj" | cut -f1)"
before_faces="$(grep -c '^f ' "$input_obj" || true)"

# Place temporary script inside repo build/ so Flatpak Blender can access it
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "$repo_root/build"
tmp_py="$(mktemp "$repo_root/build/optimize_obj_XXXXXX.py")"
trap 'rm -f "$tmp_py"' EXIT

cat >"$tmp_py" <<'EOF'
import bpy
import sys

argv = sys.argv[sys.argv.index("--") + 1:]
in_path, out_path, ratio = argv[0], argv[1], float(argv[2])

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.obj_import(filepath=in_path)

objs = [o for o in bpy.context.selected_objects if o.type == 'MESH']
if not objs:
    raise RuntimeError(f"No mesh objects imported from {in_path}")

bpy.context.view_layer.objects.active = objs[0]
if len(objs) > 1:
    bpy.ops.object.join()
obj = bpy.context.view_layer.objects.active

bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.remove_doubles(threshold=1e-4)
bpy.ops.mesh.quads_convert_to_tris()
bpy.ops.object.mode_set(mode='OBJECT')

if 0.0 < ratio < 1.0:
    dec = obj.modifiers.new(name="Decimate", type='DECIMATE')
    dec.decimate_type = 'COLLAPSE'
    dec.ratio = ratio
    dec.use_collapse_triangulate = True
    bpy.ops.object.modifier_apply(modifier=dec.name)

if getattr(obj.data, "has_custom_normals", False):
    bpy.ops.mesh.customdata_custom_splitnormals_clear()
bpy.ops.object.shade_smooth()

bpy.ops.wm.obj_export(
    filepath=out_path,
    export_selected_objects=True,
    export_triangulated_mesh=True,
    export_normals=True,
    export_uv=True,
    export_materials=False,
    forward_axis='NEGATIVE_Z',
    up_axis='Y',
)
EOF

"${blender_cmd[@]}" --background --python "$tmp_py" -- "$input_obj" "$output_obj" "$ratio"

after_size="$(du -h "$output_obj" | cut -f1)"
after_bytes="$(stat -c%s "$output_obj")"
after_faces="$(grep -c '^f ' "$output_obj" || true)"
after_verts="$(grep -c '^v ' "$output_obj" || true)"
after_uvs="$(grep -c '^vt ' "$output_obj" || true)"
after_norms="$(grep -c '^vn ' "$output_obj" || true)"

echo "Optimized: $output_obj"
echo "  Faces: $before_faces -> $after_faces triangles (v=$after_verts, vt=$after_uvs, vn=$after_norms)"
echo "  Size:  $before_size -> $after_size"
if (( after_bytes > 1048576 )); then
    echo "Warning: output is > 1 MB ($after_size). Try a lower ratio." >&2
fi
