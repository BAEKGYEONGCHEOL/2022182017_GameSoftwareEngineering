"""Export the existing Void_Emergence.blend meshes using Blender."""

from pathlib import Path

import bpy


root = Path(__file__).resolve().parents[2]
destination = root / "SimpleGame" / "Data" / "VoidEmergenceMeshes.txt"
lines = ["# Authored Void_Emergence.blend meshes"]
for variant in ("Ring", "Branch", "Cave", "Twin",
                "Ring_Destroyed", "Branch_Destroyed", "Cave_Destroyed", "Twin_Destroyed"):
    source = bpy.data.objects[f"VOID_Emergence_{variant}"]
    mesh = source.data
    mesh.calc_loop_triangles()
    if not mesh.loop_triangles:
        raise RuntimeError(f"Empty emergence mesh: {source.name}")
    lines.append(f"mesh {source.name}")
    for triangle in mesh.loop_triangles:
        color = mesh.materials[triangle.material_index].diffuse_color[:3]
        points = [source.matrix_world.to_3x3() @ mesh.vertices[i].co for i in triangle.vertices]
        xyz = " ".join(f"{v:.5f}" for point in points for v in point)
        rgb = " ".join(f"{v:.4f}" for v in color)
        lines.append(f"tri {xyz} {rgb}")
destination.write_text("\n".join(lines) + "\n", encoding="utf-8")
