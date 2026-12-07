"""Build the six orbital destination meshes used by the campaign."""

import math
from pathlib import Path

import bpy


PALETTES = {
    "noctis": ((.035, .16, .23), (.18, .33, .12), (.37, .43, .30)),
    "erebus": ((.14, .16, .19), (.31, .32, .34), (.48, .23, .10)),
    "asterion": ((.065, .051, .10), (.22, .08, .31), (.55, .19, .64)),
    "vesper": ((.04, .21, .42), (.19, .36, .20), (.60, .69, .71)),
    "helios": ((.32, .14, .061), (.67, .34, .12), (.81, .54, .24)),
    "galactic_center": ((.09, .10, .12), (.30, .27, .24), (.18, .54, .56)),
}


def build_planets(collection):
    for index, (name, palette) in enumerate(PALETTES.items()):
        bpy.ops.mesh.primitive_ico_sphere_add(
            subdivisions=4, radius=1, location=(59 + index * 3.0, -8, 1))
        planet = bpy.context.object
        planet.name = "PLANET_" + name
        for owner in list(planet.users_collection):
            owner.objects.unlink(planet)
        collection.objects.link(planet)
        for slot, color in enumerate(palette):
            material = bpy.data.materials.new(f"{planet.name}_{slot}")
            material.diffuse_color = (*color, 1)
            planet.data.materials.append(material)
        for face in planet.data.polygons:
            x, y, z = face.center
            terrain = (math.sin(5*x + 3*z + index) + math.cos(7*y - 4*z)
                       + .5*math.sin(17*(x+y-z)))
            accent = abs(math.sin(13*x + 9*y + 4*math.sin(5*z)))
            face.material_index = (2 if terrain > .3 and accent < .15
                                   else 1 if terrain > .08 else 0)
        planet.asset_mark()


def replace_legacy_orbits():
    scene = bpy.context.scene
    for name in ("REPL_Ships", "REPL_Station"):
        collection = bpy.data.collections.get(name)
        if collection:
            for obj in list(collection.objects):
                if not (obj.name.startswith("REPL_PlayerShip_") or obj.name.endswith("_55.0")):
                    bpy.data.objects.remove(obj, do_unlink=True)
            if not collection.objects:
                bpy.data.collections.remove(collection)
    parent = bpy.data.collections["REPL_SpaceTravel"]
    planets = bpy.data.collections.new("Campaign_Planets")
    parent.children.link(planets)
    build_planets(planets)
    bpy.context.preferences.filepaths.save_version = 0
    if Path(bpy.data.filepath).name == "SpaceTravel_Replacements.blend":
        bpy.data.libraries.write(bpy.data.filepath, {parent}, fake_user=True, compress=True)
    else:
        bpy.ops.wm.save_as_mainfile(filepath=bpy.data.filepath, compress=True)


if __name__ == "__main__":
    replace_legacy_orbits()
