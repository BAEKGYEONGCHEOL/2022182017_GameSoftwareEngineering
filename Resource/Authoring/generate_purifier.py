"""Build the final-defense purifier and render an isometric preview."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import generate_blender_pack as kit


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    root = Path(kit.ROOT)
    # Use the existing intact housing as the scale reference.
    with bpy.data.libraries.load(str(root / 'Libraries' / 'PlanetaryCity_Buildings.blend')) as (src, dst):
        dst.objects = ['CITY_01_TerraceHousing_Lit']
    reference = dst.objects[0]
    target = reference.dimensions * .5
    bpy.data.objects.remove(reference)
    assert min(target) > 0

    group = kit.coll('Purifier')
    alloy = kit.mat('Purifier graphite', (.09,.13,.20), .72, .34)
    trim = kit.mat('Purifier ceramic', (.30,.40,.53), .45, .32)
    blue = kit.mat('Purifier blue plasma', (.27,.57,.98), .14, .28, (.22,.50,1.0))
    white = kit.mat('Purifier core', (.72,.88,1.0), .10, .25, (.47,.74,1.0))
    base = kit.cyl('Purifier_Base', (0,0,.18), 2.55,.36, alloy,group,vertices=12)
    kit.torus('Ground circuit',(0,0,.35),2.12,.04,blue,group,major_segments=32)
    for index in range(3):
        a = index*math.tau/3 + math.pi/2
        x,y = math.cos(a),math.sin(a)
        foot, tip = (x*2.14,y*2.14,.36),(x*1.24,y*1.24,4.68)
        kit.taper_between(f'Pylon {index}',foot,tip,.37,.15,alloy,group,vertices=6)
        kit.beam_between(f'Pylon feed {index}',(x*1.89,y*1.89,.48),
                         (x*1.05,y*1.05,4.40),.048,blue,group)
        kit.cyl(f'Pylon mount {index}',(x*2.10,y*2.10,.32),.40,.52,trim,group)
    for index, (radius, tilt) in enumerate(((1.88,(.13,0,0)),(1.55,(.86,.39,0)),
                                              (1.18,(-.61,.74,0)))):
        center = (0,0,2.66)
        kit.torus(f'Gimbal {index}',center,radius,.105,alloy,group,rot=tilt,major_segments=32)
        kit.torus(f'Gimbal light {index}',center,radius-.085,.040,blue,group,
                  rot=tilt,major_segments=32)
    kit.cyl('Core emitter',(0,0,.82),.44,.95,trim,group,vertices=10)
    kit.cyl('Axial plasma',(0,0,2.62),.075,3.65,blue,group,vertices=8)
    kit.sphere('Purification core',(0,0,2.66),(.52,.52,.52),white,group,segments=16,rings=8)
    model = kit.join_objects('CITY_Purifier', [base]+[o for o in group.objects if o != base],group)
    scene = bpy.context.scene
    scene.cursor.location = (0,0,0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    model.scale = tuple(t / d for t,d in zip(target,model.dimensions))
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    model.asset_mark()
    model.asset_data.description = 'Ground-centered purification device for the final defense.'
    assert abs(min(v.co.z for v in model.data.vertices)) < 1e-5
    assert (model.dimensions-target).length < 1e-4
    print('Purifier dimensions:', tuple(model.dimensions))

    span = max(target)
    bpy.ops.object.camera_add(location=Vector((1,-1.45,1.05))*span)
    cam = bpy.context.object
    cam.rotation_euler = (Vector((0,0,target.z*.46))-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.type = 'ORTHO'
    cam.data.ortho_scale = span*1.65
    scene.camera = cam
    for position, energy in (((-1,-1,2),65),((1,1,1),45)):
        bpy.ops.object.light_add(type='AREA',location=Vector(position)*span)
        light = bpy.context.object
        light.rotation_euler = (-light.location).to_track_quat('-Z','Y').to_euler()
        light.data.energy = energy*span**2
        light.data.size = span
    scene.world = bpy.data.worlds.new('Purifier studio')
    scene.world.color = (.04,.04,.04)
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = scene.render.resolution_y = 1100
    scene.render.resolution_percentage = 100
    scene.render.filepath = str(root/'Previews'/'Purifier.png')
    bpy.ops.wm.save_as_mainfile(filepath=str(root/'Libraries'/'Purifier.blend'),compress=True)
    bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    main()
