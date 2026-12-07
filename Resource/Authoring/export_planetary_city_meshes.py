"""Export Noctis building variants from the opened Blender asset library."""

from pathlib import Path

import bpy


def main():
    root = Path(__file__).resolve().parents[2]
    destination = root / "SimpleGame" / "Data" / "PlanetaryCityMeshes.txt"
    collections = [
        collection for collection in bpy.data.collections
        if collection.name.startswith("CITY_")
        and collection.name.endswith(("_Lit", "_Unpowered"))
    ]
    if len(collections) != 10:
        raise RuntimeError(f"Expected ten Noctis building variants, found {len(collections)}")

    lines = ["# Grounded Blender meshes for Noctis"]
    for collection in sorted(collections, key=lambda item: item.name):
        lines.append(f"mesh {collection.name}")
        for source in sorted(collection.objects, key=lambda item: item.name):
            if source.type != "MESH":
                continue
            mesh = source.data
            mesh.calc_loop_triangles()
            for triangle in mesh.loop_triangles:
                material = mesh.materials[triangle.material_index]
                color = material.diffuse_color[:3]
                points = [source.matrix_world @ mesh.vertices[i].co for i in triangle.vertices]
                values = " ".join(f"{value:.5f}" for point in points for value in point)
                rgb = " ".join(f"{value:.4f}" for value in color)
                lines.append(f"tri {values} {rgb}")
    destination.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Exported {len(collections)} buildings to {destination}")


if __name__ == "__main__":
    main()
