"""Export planetary buildings and trees from the authored Blender libraries."""

from pathlib import Path

import bpy


def append_triangles(lines, mesh, matrix):
    mesh.calc_loop_triangles()
    for triangle in mesh.loop_triangles:
        material = mesh.materials[triangle.material_index]
        color = material.diffuse_color[:3]
        points = [matrix @ mesh.vertices[i].co for i in triangle.vertices]
        values = " ".join(f"{value:.5f}" for point in points for value in point)
        rgb = " ".join(f"{value:.4f}" for value in color)
        lines.append(f"tri {values} {rgb}")


def append_tree_triangles(lines, source):
    copy = source.copy()
    bpy.context.scene.collection.objects.link(copy)
    try:
        # Keep the authored mesh intact and limit the streamed runtime geometry.
        source.data.calc_loop_triangles()
        triangle_count = len(source.data.loop_triangles)
        budget = 220 if source.name.endswith("_Foliage") else 340
        if triangle_count <= budget:
            append_triangles(lines, source.data, source.matrix_world)
            return
        modifier = copy.modifiers.new("Runtime triangle budget", "DECIMATE")
        modifier.ratio = budget / triangle_count
        evaluated = copy.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        try:
            append_triangles(lines, mesh, source.matrix_world)
        finally:
            evaluated.to_mesh_clear()
    finally:
        bpy.data.objects.remove(copy, do_unlink=True)


def main():
    root = Path(__file__).resolve().parents[2]
    destination = root / "SimpleGame" / "Data" / "PlanetaryCityMeshes.txt"
    buildings = [
        collection for collection in bpy.data.collections
        if collection.name.startswith("CITY_")
    ]
    for building in buildings:
        objects = list(building.objects)
        if len(objects) != 1 or objects[0].type != "MESH" or objects[0].name != building.name:
            raise RuntimeError(f"Expected one named mesh object in {building.name}")
    tree_library = root / "Resource" / "Libraries" / "PlanetaryCity_Trees.blend"
    with bpy.data.libraries.load(str(tree_library)) as (source, target):
        target.collections = [name for name in source.collections if name.startswith("TREE_")]
    trees = target.collections
    if len(buildings) != 23 or len(trees) != 10 or any(tree is None for tree in trees):
        raise RuntimeError("Expected 23 building variants and 10 tree variants")
    collections = buildings + trees

    lines = ["# Grounded Blender meshes for planetary buildings and trees"]
    for collection in sorted(collections, key=lambda item: item.name):
        lines.append(f"mesh {collection.name}")
        for source in sorted(collection.objects, key=lambda item: item.name):
            if source.type != "MESH":
                continue
            if collection.name.startswith("TREE_"):
                append_tree_triangles(lines, source)
            else:
                append_triangles(lines, source.data, source.matrix_world)
    destination.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Exported {len(collections)} assets to {destination}")


if __name__ == "__main__":
    main()
