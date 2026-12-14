"""Author the Void Queen and its nine-shot volley in Blender."""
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
    kit.materials()
    collection = kit.coll('VOID_Queen')
    scale = 3.0
    bones = []
    legs = []
    sockets = []

    def point(p):
        x, y, z = p
        return (x * scale, y * scale, z * scale * 1.22)

    def bone(name, head, tail, parent=None):
        bones.append((name, point(head), point(tail), parent))

    bone('body', (0, 0, 0), (0, 0, 1.55))
    bone('crown', (0, -.42, 1.55), (0, -1, 1.65), 'body')
    for side, sign in (('L', 1), ('R', -1)):
        bone('mantle.'+side, (sign*.64,.27,1.66), (sign*1.56,.71,2.28), 'body')
        bone('sickle.'+side, (sign*1.56,.71,2.28), (sign*2.22,.49,2.67), 'mantle.'+side)
        for i, y in enumerate((-.75, .05, .85)):
            name = f'leg_{i}.{side}'
            hip = (sign*.62, y, 1.35)
            knee = (sign*1.22, y+.18, .87)
            foot = (sign*1.42, y-.22, .10)
            bone(name, hip, knee, 'body')
            bone(name+'_shin', knee, foot, name)
            bone(name+'_target', foot, (foot[0],foot[1]+.2,foot[2]))
            legs.append((name, hip, knee, foot, sign*(-1)**i))
    for group, degrees in (('left', -30), ('center', 0), ('right', 30)):
        angle = math.radians(degrees)
        direction = Vector((math.sin(angle), -math.cos(angle), 0))
        for i in range(3):
            origin = Vector((math.sin(angle)*.92, -.69, 1.35+i*.23))
            tip = origin + direction*.68
            name = f'quill_{group}_{i+1}'
            bone(name, tip, tip + direction*.2, 'crown')
            sockets.append((name, origin, tip, degrees))

    rig = kit.make_armature('VOID_Queen_Rig', bones, collection)
    for name, *_ in legs:
        rig.data.bones[name+'_target'].use_deform = False
        ik = rig.pose.bones[name+'_shin'].constraints.new('IK')
        ik.name = 'Walk foot placement'
        ik.target = rig
        ik.subtarget = name+'_target'
        ik.chain_count = 2
        ik.use_stretch = False
        ik.influence = 0
    venom = kit.mat('MAT_Queen_Venom', (.46,.025,.70), .1, .35, (.43,.02,.72))
    edge = kit.mat('MAT_Queen_ClawEdge', (.39,.24,.34), .25,.30)
    shell_dark = kit.mat('MAT_Queen_ClawShell', (.10,.048,.14), .22,.42)

    def shell(name, center, dimensions, parent, mat):
        obj = kit.sphere(name, point(center), point(dimensions), mat, collection,
                         segments=12, rings=6)
        kit.bind_rigid(obj, rig, parent)

    def stalk(name, start, end, radius, tip_radius, parent, mat):
        obj = kit.taper_between(name, point(start), point(end), radius*scale,
                                tip_radius*scale, mat, collection, vertices=8)
        kit.bind_rigid(obj, rig, parent)

    def claw(side, sign):
        # Broad, faceted blade with a swept rear shoulder and a hooked forward tip.
        outline = [(1.47,.77,2.24), (1.93,1.15,2.46), (2.69,.92,2.90),
                   (2.57,.22,3.05), (2.20,-.49,2.69), (2.21,-.05,2.51),
                   (1.84,.31,2.32)]
        upper = [point((sign*x,y,z)) for x,y,z in outline]
        lower = [point((sign*x,y,z-.12)) for x,y,z in outline]
        n = len(outline)
        ridge = point((sign*2.15,.53,2.77))
        faces = [(i,(i+1)%n,2*n) for i in range(n)]
        faces += [tuple(reversed(range(n,2*n)))]
        faces += [(i,n+i,n+(i+1)%n,(i+1)%n) for i in range(n)]
        if sign == 1:
            faces = [tuple(reversed(face)) for face in faces]
        mesh = bpy.data.meshes.new('Queen_Sickle.'+side)
        mesh.from_pydata(upper+lower+[ridge], [], faces)
        mesh.update()
        obj = bpy.data.objects.new(mesh.name,mesh)
        collection.objects.link(obj)
        mesh.materials.append(shell_dark)
        mesh.materials.append(edge)
        for polygon in mesh.polygons:
            polygon.material_index = int(polygon.index >= n+1 or polygon.index in (2,3))
        kit.bind_rigid(obj,rig,'sickle.'+side)
        stalk('Queen_MantleArm.'+side, (sign*.64,.27,1.66),
              (sign*1.56,.71,2.28), .26,.16,'mantle.'+side,shell_dark)
        shell('Queen_MantleJoint.'+side,(sign*1.56,.71,2.28),(.23,.22,.19),
              'mantle.'+side,edge)
        for i, (x,y,z) in enumerate(outline[2:5]):
            stalk(f'Queen_ClawRidge_{side}_{i}',(sign*1.90,.62,2.55),
                  (sign*x,y,z),.055,.009,'sickle.'+side,edge)

    shell('Queen_Abdomen', (0,.42,1.22), (.72,1.03,.61), 'body', kit.M['flesh'])
    shell('Queen_Carapace', (0,.34,1.65), (.88,.97,.52), 'body', kit.M['void'])
    shell('Queen_Crown', (0,-.69,1.79), (.54,.46,.48), 'crown', kit.M['armor'])
    for side, sign in (('L', 1), ('R', -1)):
        claw(side, sign)
        for i in range(4):
            y = .10 + i*.27
            shell(f'Queen_AbdomenPlate_{side}_{i}',(sign*.59,y,1.39),
                  (.21,.25,.25),'body',shell_dark)
            stalk(f'Queen_Vein_{side}_{i}',(sign*.72,y-.11,1.30),
                  (sign*.73,y+.06,1.42),.025,.012,'body',venom)
    for sign in (-1, 1):
        for i in range(4):
            y = -.30+i*.38
            stalk(f'Queen_Crest_{sign}_{i}', (sign*.49,y,1.78),
                  (sign*(1.02-i*.07),y+.35,2.28-i*.10), .25,.025,'body',kit.M['void'])
        shell(f'Queen_Eye_{sign}', (sign*.30,-1.04,1.88), (.11,.09,.08), 'crown', venom)
    for name, hip, knee, foot, _ in legs:
        stalk(name, hip,knee,.22,.16,name,kit.M['void'])
        stalk(name+'_shin', knee,foot,.17,.08,name+'_shin',kit.M['armor'])
        shell(name+'_foot', foot, (.20,.23,.10), name+'_shin', kit.M['void'])
        shell(name+'_knee_armor', knee, (.22,.19,.20),name+'_shin',shell_dark)
        stalk(name+'_heel_spine',knee,(knee[0],knee[1]+.29,knee[2]+.26),
              .10,.008,name+'_shin',edge)
    for name, origin, tip, degrees in sockets:
        rig.data.bones[name].use_deform = False
        rig.pose.bones[name]['yaw_degrees'] = degrees
        stalk(name+'_launcher', origin,tip,.12,.083,'crown',kit.M['void'])
        stalk(name+'_vent', tip,tip+(tip-origin).normalized()*.04,.075,.065,'crown',venom)

    walk = {}
    for i in range(17):
        cycle = (i % 16) / 16
        phase = math.sin(math.tau*cycle)
        pose = {'body': {'loc': (0, -.16 + .08*math.cos(2*math.tau*cycle), 0),
                         'rot': (0, 2*phase, 0)}}
        for side, sign in (('L', 1), ('R', -1)):
            pose['mantle.'+side] = {'rot': (4*phase,0,sign*5*phase)}
            pose['sickle.'+side] = {'rot': (-4*phase,0,0)}
        for name, _, _, _, stride in legs:
            step = (cycle + (.5 if stride < 0 else 0)) % 1
            if step < .60:
                travel = -.62 + 1.24*step/.60
                lift = 0
            else:
                swing = (step-.60)/.40
                travel = .62*math.cos(math.pi*swing)
                lift = .59*math.sin(math.pi*swing)
            pose[name+'_target'] = {'loc': (0, travel, lift)}
        walk[1+2*i] = pose
    walk_clip = kit.action(rig, 'VOID_Queen_Walk_Loop', walk, loop=True)
    rig.animation_data.action = walk_clip
    for name, *_ in legs:
        ik = rig.pose.bones[name+'_shin'].constraints['Walk foot placement']
        ik.influence = 1
        ik.keyframe_insert('influence', frame=1)
        ik.keyframe_insert('influence', frame=33)
    rig.animation_data.action = None
    for name, *_ in legs:
        rig.pose.bones[name+'_shin'].constraints['Walk foot placement'].influence = 0
    attack = kit.action(rig, 'VOID_Queen_QuillVolley', {
        frame: {'crown': {'rot': (pitch, 0, 0)},
                'body': {'rot': (lean, 0, 0), 'loc': (0, drop, 0)},
                'mantle.L': {'rot': (-pitch, 0, spread)},
                'mantle.R': {'rot': (-pitch, 0, -spread)},
                'sickle.L': {'rot': (pitch*.5, 0, 0)},
                'sickle.R': {'rot': (pitch*.5, 0, 0)}}
        for frame, pitch, lean, spread, drop in (
            (1, 0, 0, 0, 0), (4, -8, -3, 13, -.22),
            (8, -24, -8, 32, -.46), (10, -20, -7, 36, -.46),
            (13, 0, 0, 21, -.16), (16, 14, 5, -7, -.24),
            (22, 5, 2, -3, -.12), (33, 0, 0, 0, 0))
    })
    rig.animation_data.action = attack
    for name, *_ in legs:
        target = rig.pose.bones[name+'_target']
        target.location = (0, 0, 0)
        target.keyframe_insert('location', frame=1)
        target.keyframe_insert('location', frame=33)
        ik = rig.pose.bones[name+'_shin'].constraints['Walk foot placement']
        ik.influence = 1
        ik.keyframe_insert('influence', frame=1)
        ik.keyframe_insert('influence', frame=33)
    attack.pose_markers.new('QuillCharge').frame = 8
    attack.pose_markers.new('ProjectileRelease').frame = 13
    def ground_transition_pose(drop, pitch, fold):
        pose = {'body': {'loc': (0, drop, 0), 'rot': (pitch, 0, 0)},
                'crown': {'rot': (pitch*.6, 0, 0)}}
        for side, sign in (('L', 1), ('R', -1)):
            pose['mantle.'+side] = {'rot': (38*fold, 0, -sign*44*fold)}
            pose['sickle.'+side] = {'rot': (-28*fold, 0, sign*20*fold)}
        for name, *_ in legs:
            pose[name] = {'rot': (26*fold, 0, 0)}
            pose[name+'_shin'] = {'rot': (43*fold, 0, 0)}
        return pose

    burrow_frames = {
        frame: ground_transition_pose(drop, pitch, fold)
        for frame, drop, pitch, fold in (
            (1, 0, 0, 0), (7, -.45, 12, .30), (13, -1.2, 23, .75),
            (20, -4.2, 15, 1), (28, -15, 0, 1))
    }
    burrow = kit.action(rig, 'VOID_Queen_Burrow', burrow_frames)
    burrow.pose_markers.new('FullyBurrowed').frame = 28
    rig.animation_data.action = burrow
    for name, *_ in legs:
        ik = rig.pose.bones[name+'_shin'].constraints['Walk foot placement']
        for frame, influence in ((1, 1), (7, 1), (13, 0), (28, 0)):
            ik.influence = influence
            ik.keyframe_insert('influence', frame=frame)
    emerge = kit.action(rig, 'VOID_Queen_Emerge', {
        1: burrow_frames[28],
        6: ground_transition_pose(-10, -8, 1),
        12: ground_transition_pose(-3.5, -18, .85),
        17: ground_transition_pose(.52, -12, .22),
        23: ground_transition_pose(-.46, 8, .16),
        33: ground_transition_pose(0, 0, 0),
    })
    emerge.pose_markers.new('SurfaceBreach').frame = 12
    emerge.pose_markers.new('FeetPlanted').frame = 23
    rig.animation_data.action = emerge
    for name, *_ in legs:
        target = rig.pose.bones[name+'_target']
        target.location = (0, 0, 0)
        target.keyframe_insert('location', frame=1)
        ik = rig.pose.bones[name+'_shin'].constraints['Walk foot placement']
        for frame, influence in ((1, 0), (17, 0), (23, 1), (33, 1)):
            ik.influence = influence
            ik.keyframe_insert('influence', frame=frame)
    rig['projectile_asset'] = 'VOID_Quillcaster_VenomQuill'
    rig['shots_per_volley'] = len(sockets)
    rig.animation_data.action = walk_clip
    scene = bpy.context.scene
    scene.frame_end = 33
    scene.render.fps = 30
    scene.frame_set(15)
    bpy.ops.object.camera_add(location=(11,-18,13))
    camera = bpy.context.object
    camera.rotation_euler = (Vector((0,0,5.4))-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.type = 'ORTHO'
    camera.data.ortho_scale = 26
    scene.camera = camera
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.color_type = 'MATERIAL'
    scene.display.shading.show_cavity = True
    scene.render.resolution_x, scene.render.resolution_y = 1400, 1100
    scene.render.resolution_percentage = 100
    root = Path(kit.ROOT)
    scene.render.filepath = str(root/'Previews'/'Void_Queen.png')
    bpy.ops.wm.save_as_mainfile(filepath=str(root/'Libraries'/'Void_Queen.blend'), compress=True)
    rig.animation_data.action = attack
    scene.frame_set(8)
    scene.render.filepath = str(root/'Previews'/'Void_Queen_QuillCharge.png')
    bpy.ops.render.render(write_still=True)
    rig.animation_data.action = emerge
    scene.frame_set(17)
    scene.render.filepath = str(root/'Previews'/'Void_Queen_Emerge.png')
    bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    main()
