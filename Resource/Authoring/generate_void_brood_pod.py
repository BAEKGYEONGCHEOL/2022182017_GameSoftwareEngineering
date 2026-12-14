"""Create reusable closed and opened Void brood pods and a comparison render."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import generate_blender_pack as kit

POD_SCALE = 2.0


def build(name, opened, materials):
    group = kit.coll(name)
    shell, edge, membrane, glow, brood = materials
    base = kit.sphere(name + '_Heel', (0, 0, .32), (.67, .57, .32),
                      shell, group, segments=12, rings=5)
    parts = [base]
    # Three interlocking lobes surround the same ground-centered brood chamber.
    for i in range(3):
        angle = i * math.tau / 3
        layers = ( (.64, .24, .42), (1.18, .38, .72), (1.72, .22, .50),
                   (2.06, .05, .07) ) if opened else (
                   (.58, .26, .42), (.91, .75, 1.26), (.68, .63, 2.16),
                   (.17, .12, 3.12))
        verts = []
        for radius, width, z in layers:
            for j in range(5):
                t = j / 2 - 1
                x, y = radius - .18*t*t, width*t
                verts.append((x*math.cos(angle)-y*math.sin(angle),
                              x*math.sin(angle)+y*math.cos(angle), z))
        faces = [(a, a+1, a+6, a+5) for row in range(3)
                 for a in range(row*5, row*5+4)]
        mesh = bpy.data.meshes.new(name + '_Armor')
        mesh.from_pydata(verts, [], faces)
        mesh.update()
        obj = bpy.data.objects.new(mesh.name, mesh)
        group.objects.link(obj)
        mesh.materials.append(shell)
        mesh.materials.append(edge)
        for face in mesh.polygons:
            face.material_index = int(face.index % 4 in (0, 3))
        thickness = obj.modifiers.new('Carapace thickness', 'SOLIDIFY')
        thickness.thickness = .075
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=thickness.name)
        parts.append(obj)

    if not opened:
        parts.append(kit.sphere('Brood membrane', (0,0,1.45), (.77,.77,1.22),
                                 membrane,group,segments=16,rings=8))
        # Small curled silhouettes show cargo through the membrane.
        for i in range(3):
            angle = i*math.tau/3 + .4
            x,y = .38*math.cos(angle), .38*math.sin(angle)
            z = 1.02 + .35*i
            parts.append(kit.sphere('Curled brood', (x,y,z), (.23,.29,.32), brood,group))
            for side in (-1,1):
                parts.append(kit.taper_between('Folded brood claw',
                    (x+side*.16,y,z+.08),(x+side*.22,y-.19,z-.24),.07,.008,brood,group))
    else:
        parts.append(kit.sphere('Ruptured membrane', (0,0,.43), (.59,.48,.15),
                                 membrane,group,segments=12,rings=5))
    for i in range(3):
        a = i*math.tau/3 + math.pi/3
        parts.append(kit.taper_between('Venom seam',
            (.52*math.cos(a),.52*math.sin(a),.52),
            (.82*math.cos(a),.82*math.sin(a), .24 if opened else 1.67),
            .045,.019,glow,group))
    obj = kit.join_objects(name, parts, group)
    bpy.context.scene.cursor.location = (0,0,0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    for vertex in obj.data.vertices:
        vertex.co *= POD_SCALE
    obj.data.update()
    obj.asset_mark()
    obj.asset_data.description = 'Void Queen brood pod, with a ground-contact origin.'
    obj['drop_axis'] = '-Z'
    obj['state'] = 'opened' if opened else 'sealed'
    return obj


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    root = Path(kit.ROOT)
    shell = kit.mat('Obsidian chitin', (.14,.045,.21), .28,.4)
    edge = kit.mat('Bruised ridges', (.32,.11,.28), .16,.42)
    membrane = kit.mat('Violet membrane', (.40,.10,.57), .05,.24)
    shader = membrane.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Alpha'].default_value = .34
    membrane.surface_render_method = 'DITHERED'
    glow = kit.mat('Venom seam', (.61,.08,.92), .04,.33, (.53,.06,.86))
    brood = kit.mat('Curled Void brood', (.075,.026,.13), .15,.42)
    materials = shell, edge, membrane, glow, brood
    sealed = build('VOID_BroodPod_Sealed', False, materials)
    opened = build('VOID_BroodPod_Opened', True, materials)
    for obj in (sealed, opened):
        assert abs(min(v.co.z for v in obj.data.vertices)) < .0001
    sealed.location.x, opened.location.x = -2.35 * POD_SCALE, 2.35 * POD_SCALE
    scene = bpy.context.scene
    bpy.ops.object.camera_add(location=Vector((3,-11,7)) * POD_SCALE)
    camera = bpy.context.object
    camera.rotation_euler = (Vector((0,0,1.35))*POD_SCALE-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.type = 'ORTHO'
    camera.data.ortho_scale = 9.6 * POD_SCALE
    scene.camera = camera
    for location, color in (((-4,-5,7),(.79,.78,1)), ((4,3,6),(1,.47,.78))):
        bpy.ops.object.light_add(type='AREA',location=Vector(location) * POD_SCALE)
        light = bpy.context.object
        light.rotation_euler = (-light.location).to_track_quat('-Z','Y').to_euler()
        light.data.energy = 1100 * POD_SCALE ** 2
        light.data.size = 6 * POD_SCALE
        light.data.color = color
    scene.world = bpy.data.worlds.new('Brood pod studio')
    scene.world.use_nodes = True
    scene.world.node_tree.nodes['Background'].inputs[0].default_value = (.055,.045,.075,1)
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x, scene.render.resolution_y = 1440, 900
    scene.render.resolution_percentage = 100
    scene.render.filepath = str(root/'Previews'/'Void_BroodPod.png')
    bpy.ops.wm.save_as_mainfile(filepath=str(root/'Libraries'/'Void_BroodPod.blend'),compress=True)
    bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    main()
