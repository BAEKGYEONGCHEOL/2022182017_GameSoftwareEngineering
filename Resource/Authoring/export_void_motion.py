"""Bake quadruped running poses and the authored venom quill for runtime."""
from pathlib import Path
import bpy
from mathutils import Matrix

root = Path(__file__).resolve().parents[2]
lines = ["# Void quadruped run and venom quill"]
bpy.context.scene.collection.children.link(bpy.data.collections["CHAR_Void_Quadruped_Modular"])
rig = next(obj for obj in bpy.context.scene.objects if obj.type == "ARMATURE")
action = bpy.data.actions["VOID_Run_Loop"]
rig.animation_data.action = action
rig.animation_data.action_slot = action.slots[0]
rig.data.pose_position = "POSE"
parts = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"
         and obj.name.startswith("VOID_") and not obj.hide_render]

def export(name, objects, inverse):
    lines.append("mesh " + name)
    depsgraph = bpy.context.evaluated_depsgraph_get()
    for obj in objects:
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        try:
            mesh.calc_loop_triangles()
            matrix = inverse @ evaluated.matrix_world
            for tri in mesh.loop_triangles:
                coords = (value for index in tri.vertices for value in matrix @ mesh.vertices[index].co)
                color = mesh.materials[tri.material_index].diffuse_color[:3]
                lines.append("tri " + " ".join(f"{value:.5f}" for value in (*coords, *color)))
        finally:
            evaluated.to_mesh_clear()

for index in range(12):
    bpy.context.scene.frame_set(index + 1)
    export(f"void_run_{index}", parts, rig.matrix_world.inverted())

with bpy.data.libraries.load(str(root / "Resource/Libraries/Void_EliteCreatures.blend")) as (_, target):
    target.objects = ["VOID_Quillcaster_VenomQuill"]
quill = target.objects[0]
bpy.context.scene.collection.objects.link(quill)
bpy.context.view_layer.update()
# The baked quill tip lies on local +Z. Convert it to runtime forward (-Y).
quill_to_runtime = Matrix(((1, 0, 0, 0), (0, 0, -1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))
export("void_venom_quill", [quill], quill_to_runtime @ quill.matrix_world.inverted())
(root / "SimpleGame/Data/VoidMotionMeshes.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
