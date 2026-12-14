"""Export rest, walk, and attack poses for the Asterion elites."""
from pathlib import Path

import bpy

root = Path(__file__).resolve().parents[2]
lines = ["# Asterion elite creature meshes"]
scene = bpy.context.scene
for name, walk_end, attack, strike in (
    ("VOID_Quillcaster", 25, "Spit", 11),
    ("VOID_Shellbreaker", 37, "HookSweep", 15),
):
    collection = bpy.data.collections[name]
    rig = next(obj for obj in collection.objects if obj.type == "ARMATURE")

    def export_pose(mesh_name):
        depsgraph = bpy.context.evaluated_depsgraph_get()
        inverse = rig.matrix_world.inverted()
        lines.append("mesh " + mesh_name)
        for obj in collection.objects:
            if obj.type != "MESH":
                continue
            evaluated = obj.evaluated_get(depsgraph)
            mesh = evaluated.to_mesh()
            try:
                mesh.calc_loop_triangles()
                matrix = inverse @ evaluated.matrix_world
                for triangle in mesh.loop_triangles:
                    points = [matrix @ mesh.vertices[i].co for i in triangle.vertices]
                    # Strip the showcase placement but keep the authored creature size.
                    for point in points:
                        for axis in range(3):
                            point[axis] *= rig.scale[axis]
                    color = mesh.materials[triangle.material_index].diffuse_color[:3]
                    xyz = " ".join(f"{value:.5f}" for point in points for value in point)
                    rgb = " ".join(f"{value:.4f}" for value in color)
                    lines.append(f"tri {xyz} {rgb}")
            finally:
                evaluated.to_mesh_clear()

    rig.data.pose_position = "REST"
    scene.frame_set(1)
    export_pose(name)
    rig.data.pose_position = "POSE"
    for label, action, frames in (
        ("Walk", "Walk_Loop", [1 + i * (walk_end - 1) / 12 for i in range(12)]),
        ("Attack", attack, [1, 4, 7, (7 + strike) / 2, strike, strike + 3, strike + 7, 26, 30]),
    ):
        rig.animation_data.action = bpy.data.actions[f"{name}_{action}"]
        rig.animation_data.action_slot = rig.animation_data.action.slots[0]
        for index, frame in enumerate(frames):
            scene.frame_set(int(frame), subframe=frame % 1)
            export_pose(f"{name}_{label}_{index}")
(root / "SimpleGame/Data/VoidEliteMeshes.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
