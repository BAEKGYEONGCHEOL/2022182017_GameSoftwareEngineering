"""Build and render four grounded Void emergence assets in Blender."""

import math
import random
from pathlib import Path

import bpy
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[1]


def material(name, rgb, emission=0):
    result = bpy.data.materials.new(name)
    result.diffuse_color = (*rgb, 1)
    result.use_nodes = True
    shader = result.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*rgb, 1)
    shader.inputs["Emission Color"].default_value = (*rgb, 1)
    shader.inputs["Emission Strength"].default_value = emission
    return result


class Surface:
    def __init__(self, seed):
        self.vertices, self.faces, self.slots = [], [], []
        self.random = random.Random(seed)

    def panel(self, points, slot):
        start = len(self.vertices)
        self.vertices.extend(points)
        self.faces.extend(((start, start + 1, start + 2),
                           (start, start + 2, start + 3)))
        self.slots.extend((slot, slot))

    def mouth(self, x, y, rx, ry, height, opening=3, phase=0):
        count = 20
        rings = []
        for scale, z in ((.20, -.40), (.84, -.26), (1, 0), (1.34, 0)):
            rings.append([
                (x + rx * scale * math.cos(a), y + ry * scale * math.sin(a),
                 z + (self.random.uniform(0, .09) if z == 0 else 0))
                for a in (phase + i * math.tau / count for i in range(count))
            ])
        for i in range(count):
            j = (i + 1) % count
            for layer in range(3):
                a, b = rings[layer:layer + 2]
                slot = (3 if i % 4 == 0 else 2) if layer < 2 else i % 2
                self.panel((a[i], b[i], b[j], a[j]), slot)
            if opening <= i < count - opening:
                a, b = rings[2][i], rings[2][j]
                amount = height * self.random.uniform(.63, 1.18)
                ridge = ((a[0]+x)*.5, (a[1]+y)*.5, amount)
                tip = ((b[0]+x)*.5, (b[1]+y)*.5, amount*.54)
                self.panel((a, ridge, tip, b), 1 if i % 3 else 0)
                self.panel((ridge, (ridge[0], ridge[1], .04),
                            (tip[0], tip[1], .03), tip), 2)

    def fissure(self, angle, length, width):
        forward = Vector((math.cos(angle), math.sin(angle), 0))
        side = Vector((-forward.y, forward.x, 0))
        rows = []
        for i in range(8):
            t = i / 7
            center = forward * (t * length) + side * (.18 * math.sin(t * 7))
            spread = width * (1 - .76 * t)
            rows.append([tuple(center + side * (spread * v) + Vector((0, 0, z)))
                         for v, z in ((-1.4, 0), (-.65, .18), (-.16, -.36),
                                      (.14, -.35), (.64, .12), (1.4, 0))])
        for a, b in zip(rows, rows[1:]):
            for i, slot in enumerate((0, 1, 3, 2, 0)):
                self.panel((a[i], a[i+1], b[i+1], b[i]), slot)

    def object(self, name, materials):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.vertices, [], self.faces)
        mesh.update()
        for mat in materials:
            mesh.materials.append(mat)
        for face, slot in zip(mesh.polygons, self.slots):
            face.material_index = slot
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        obj.asset_mark()
        obj["blocks_movement"] = False
        obj["projectile_damage_sources"] = "player,npc"
        obj["ground_plane_z"] = 0.0
        return obj

    def destroyed(self):
        wreck = Surface(0)
        wreck.vertices = [
            (x, y, z * (.31 if i % 7 < 4 else .58) if z > .18 else z)
            for i, (x, y, z) in enumerate(self.vertices)
        ]
        wreck.faces = self.faces.copy()
        wreck.slots = [
            2 if slot == 3 else 3 if slot == 1 and i % 5 == 0 else slot
            for i, slot in enumerate(self.slots)
        ]
        # Keep the original entrance footprint and local origin for model swaps.
        assert [(x, y) for x, y, _ in wreck.vertices] == [
            (x, y) for x, y, _ in self.vertices]
        return wreck


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    materials = [
        material("Basalt", (.105, .09, .13)),
        material("Void chitin", (.20, .103, .27)),
        material("Subsurface membrane", (.092, .018, .15)),
        material("Violet veins", (.41, .035, .66), .85),
    ]
    wreck_materials = [
        material("Scorched basalt", (.061, .054, .057)),
        material("Burnt chitin", (.113, .082, .093)),
        material("Dead membrane", (.049, .033, .045)),
        material("Exposed ash fracture", (.29, .245, .22)),
    ]
    ring, branch, cave, pair = (Surface(i) for i in range(4))
    ring.mouth(0, 0, 1.65, 1.53, .48, 1)
    for angle in (-math.pi/2, math.pi/6, 5*math.pi/6):
        branch.fissure(angle, 2.32, .71)
    cave.mouth(0, 0, 1.64, 1.22, 1.45, 5, -math.pi/2)
    pair.fissure(0, 1.65, .38)
    pair.mouth(-.92, -.22, 1.13, .94, .68, 4, -math.pi/2)
    pair.mouth(1.33, .48, .82, .71, .54, 4, -math.pi/2)

    names = ("Ring", "Branch", "Cave", "Twin")
    for index, (surface, name) in enumerate(zip((ring, branch, cave, pair), names)):
        x = (index - 1.5) * 6.4
        intact = surface.object("VOID_Emergence_" + name, materials)
        intact.location = (x, 3.1, 0)
        wreck = surface.destroyed().object(intact.name + "_Destroyed", wreck_materials)
        wreck.location = (x, -3.1, 0)
        wreck["destroyed"] = True
        del wreck["projectile_damage_sources"]

    scene = bpy.context.scene
    scene.world = bpy.data.worlds.new("Charcoal studio")
    scene.world.color = (.065, .065, .065)
    bpy.ops.object.camera_add(location=(1, -13, 16))
    camera = bpy.context.object
    camera.rotation_euler = (-camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 26
    scene.camera = camera
    for position, power, color in (((-4, -5, 8), 1400, (.78, .80, 1)),
                                    ((5, 5, 7), 1000, (.67, .46, 1))):
        bpy.ops.object.light_add(type="AREA", location=position)
        light = bpy.context.object
        light.rotation_euler = (-light.location).to_track_quat("-Z", "Y").to_euler()
        light.data.energy = power
        light.data.color = color
        light.data.size = 8
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x, scene.render.resolution_y = 2000, 860
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = str(ROOT / "Previews" / "Void_Emergence.png")
    assert len([obj for obj in scene.objects if obj.type == "MESH" and obj.asset_data]) == 8
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / "Libraries" / "Void_Emergence.blend"))
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
