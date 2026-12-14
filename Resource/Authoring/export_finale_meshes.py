"""Bake the authored Queen poses, brood pods and Purifier mesh for the campaign."""
from pathlib import Path
import bpy

root = Path(__file__).resolve().parents[2]
scene = bpy.context.scene
collection = bpy.data.collections["VOID_Queen"]
if collection.name not in scene.collection.children:
    scene.collection.children.link(collection)
rig = next(obj for obj in collection.all_objects if obj.type == "ARMATURE")
parts = [obj for obj in collection.all_objects if obj.type == "MESH" and not obj.hide_render]
lines = ["# Queen poses and Purifier"]

def clip_above_ground(vertices):
    clipped = []
    for start, end in zip(vertices, vertices[1:] + vertices[:1]):
        if start.z >= 0:
            clipped.append(start)
        if (start.z >= 0) != (end.z >= 0):
            clipped.append(start.lerp(end, start.z / (start.z - end.z)))
    return clipped

def emit(name, objects, inverse, clip_ground=False):
    lines.append("mesh " + name)
    depsgraph = bpy.context.evaluated_depsgraph_get()
    for obj in objects:
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        try:
            mesh.calc_loop_triangles()
            transform = inverse @ evaluated.matrix_world
            for tri in mesh.loop_triangles:
                vertices = [transform @ mesh.vertices[i].co for i in tri.vertices]
                if clip_ground:
                    vertices = clip_above_ground(vertices)
                color = mesh.materials[tri.material_index].diffuse_color[:3]
                for i in range(1, len(vertices) - 1):
                    xyz = [axis for vertex in (vertices[0], vertices[i], vertices[i + 1]) for axis in vertex]
                    lines.append("tri " + " ".join(f"{v:.5f}" for v in (*xyz, *color)))
        finally:
            evaluated.to_mesh_clear()

for label, action_name, frames in (
    ("Walk", "VOID_Queen_Walk_Loop", range(1, 33, 2)),
    ("Attack", "VOID_Queen_QuillVolley", range(1, 34, 2)),
    ("Burrow", "VOID_Queen_Burrow", range(1, 29, 2)),
    ("Emerge", "VOID_Queen_Emerge", range(1, 34, 2)),
):
    action = bpy.data.actions[action_name]
    rig.animation_data.action = action
    rig.animation_data.action_slot = action.slots[0]
    for index, frame in enumerate(frames):
        scene.frame_set(frame)
        emit(f"VOID_Queen_{label}_{index}", parts, rig.matrix_world.inverted(), label in ("Burrow", "Emerge"))

with bpy.data.libraries.load(str(root / "Resource/Libraries/Void_BroodPod.blend")) as (_, target):
    target.objects = ["VOID_BroodPod_Sealed", "VOID_BroodPod_Opened"]
for pod in target.objects:
    scene.collection.objects.link(pod)
    bpy.context.view_layer.update()
    emit(pod.name, [pod], pod.matrix_world.inverted())

with bpy.data.libraries.load(str(root / "Resource/Libraries/Purifier.blend")) as (_, target):
    target.objects = ["CITY_Purifier"]
purifier = target.objects[0]
scene.collection.objects.link(purifier)
bpy.context.view_layer.update()
emit("CITY_Purifier", [purifier], purifier.matrix_world.inverted())
(root / "SimpleGame/Data/FinaleMeshes.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
