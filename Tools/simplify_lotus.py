"""Run with Blender in background mode to create a presentation-size lotus OBJ."""
import bpy
import bmesh
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = root / "Objects" / "lotus.obj"
target = root / "Objects" / "lotus_lowpoly.obj"

bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
bpy.ops.wm.obj_import(
    filepath=str(source),
    forward_axis="NEGATIVE_Z",
    up_axis="Y",
    use_split_objects=False,
    use_split_groups=False,
)
meshes = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]
if not meshes:
    raise RuntimeError("The lotus OBJ contained no mesh objects")

for obj in bpy.context.selected_objects:
    obj.select_set(False)
for obj in meshes:
    obj.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
if len(meshes) > 1:
    bpy.ops.object.join()
mesh = bpy.context.view_layer.objects.active

original_faces = len(mesh.data.polygons)
ratio = min(1.0, 100000.0 / original_faces)
modifier = mesh.modifiers.new(name="Presentation decimation", type="DECIMATE")
modifier.ratio = ratio
bpy.ops.object.modifier_apply(modifier=modifier.name)
bm = bmesh.new()
bm.from_mesh(mesh.data)
bmesh.ops.triangulate(bm, faces=list(bm.faces))
bm.faces.ensure_lookup_table()
bad_faces = [face for face in bm.faces if face.calc_area() <= 1e-12]
bmesh.ops.delete(bm, geom=bad_faces, context="FACES")
bm.to_mesh(mesh.data)
bm.free()
mesh.data.update()
print(f"Removed {len(bad_faces)} zero-area triangles")
print(f"Lotus faces: {original_faces} -> {len(mesh.data.polygons)}")

bpy.ops.wm.obj_export(
    filepath=str(target),
    forward_axis="NEGATIVE_Z",
    up_axis="Y",
    export_selected_objects=True,
    export_materials=False,
    export_uv=False,
    export_normals=True,
    export_triangulated_mesh=True,
)
print(f"Wrote {target}")

# The project's strict OBJ loader rejects faces collapsed by export rounding.
import clean_degenerate_obj
