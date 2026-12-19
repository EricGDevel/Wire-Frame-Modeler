#!/usr/bin/env python3
"""Regenerates cube.obj, sphere.obj, and monkey.obj in models/ using headless Blender.

All models are exported triangulated with normals and UV coordinates (vt),
without external .mtl references.

Usage:
    blender --background --python scripts/gen_models.py
    flatpak run org.blender.Blender --background --python "$PWD/scripts/gen_models.py"
"""

import os
import bpy

repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out_dir = os.path.join(repo_root, "models")
os.makedirs(out_dir, exist_ok=True)

export_common = dict(
    export_selected_objects=True,
    export_triangulated_mesh=True,
    export_normals=True,
    export_uv=True,
    export_materials=False,
    forward_axis="NEGATIVE_Z",
    up_axis="Y",
)


def prepare_mesh(obj):
    """Triangulate the mesh in place and enable smooth shading."""
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.quads_convert_to_tris()
    bpy.ops.object.mode_set(mode="OBJECT")
    if getattr(obj.data, "has_custom_normals", False):
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    bpy.ops.object.shade_smooth()


# 1. Unit Cube ([-1, 1]^3, triangulated, smooth normals, clean UVs)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.mesh.primitive_cube_add(size=2.0, calc_uvs=True)
prepare_mesh(bpy.context.active_object)
bpy.ops.wm.obj_export(filepath=os.path.join(out_dir, "cube.obj"), **export_common)

# 2. Smooth UV Sphere (radius=1.0, 24x12 segments, triangulated, smooth normals, clean UVs)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=1.0, calc_uvs=True)
prepare_mesh(bpy.context.active_object)
bpy.ops.wm.obj_export(filepath=os.path.join(out_dir, "sphere.obj"), **export_common)

# 3. Smooth Suzanne (monkey, size=2.0, 1 level Catmull-Clark subsurf, triangulated, smooth normals, clean UVs)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.mesh.primitive_monkey_add(size=2.0, calc_uvs=True)
obj = bpy.context.active_object
sub = obj.modifiers.new(name="Subsurf", type="SUBSURF")
sub.levels = 1
sub.render_levels = 1
bpy.ops.object.modifier_apply(modifier=sub.name)
prepare_mesh(obj)
bpy.ops.wm.obj_export(filepath=os.path.join(out_dir, "monkey.obj"), **export_common)

print(f"Generated cube.obj, sphere.obj, and monkey.obj in {out_dir}")
