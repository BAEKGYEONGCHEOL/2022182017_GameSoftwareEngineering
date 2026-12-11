"""Export the two authored Asterion enemies in their rest poses."""
from pathlib import Path

import bpy

root = Path(__file__).resolve().parents[2]
lines = ["# Asterion elite creature meshes"]
for name in ("VOID_Quillcaster", "VOID_Shellbreaker"):
    collection = bpy.data.collections[name]
    rig = next(obj for obj in collection.objects if obj.type == "ARMATURE")
    rig.data.pose_position = "REST"
    bpy.context.view_layer.update()
    lines.append("mesh " + name)
    inverse = rig.matrix_world.inverted()
    for obj in collection.objects:
        if obj.type != "MESH":
            continue
        mesh = obj.data
        mesh.calc_loop_triangles()
        matrix = inverse @ obj.matrix_world
        for triangle in mesh.loop_triangles:
            points = [matrix @ mesh.vertices[i].co for i in triangle.vertices]
            color = mesh.materials[triangle.material_index].diffuse_color[:3]
            xyz = " ".join(f"{value:.5f}" for point in points for value in point)
            rgb = " ".join(f"{value:.4f}" for value in color)
            lines.append(f"tri {xyz} {rgb}")
(root / "SimpleGame/Data/VoidEliteMeshes.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
