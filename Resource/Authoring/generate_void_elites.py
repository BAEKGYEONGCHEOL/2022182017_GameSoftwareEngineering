"""Build the original ranged and heavy Void characters and their attack rigs."""
import math

import bpy

import generate_blender_pack as kit


def walk_action(rig, name, heavy):
    duration = 36 if heavy else 24
    frames = {}
    for step in range(9):
        phase = math.tau * (step % 8) / 8
        sway = math.sin(phase)
        frames[1 + round(step * duration / 8)] = pose = {
            'body': {'rot': (2 * math.sin(2 * phase), 3 * sway, 0)},
            'head': {'rot': (-2 * math.sin(2 * phase), -2 * sway, 0)},
            'tail': {'rot': (0, 0, 9 * sway)},
        }
        for side, sign in (('L', 1), ('R', -1)):
            pose[f'upper.{side}'] = {'rot': (sign * 12 * sway, 0, 0)}
            pose[f'fore.{side}'] = {'rot': (-7 + sign * 6 * sway, 0, 0)}
            for row in range(2 if heavy else 1):
                stride = sign * (-1 if row else 1) * sway
                pose[f'leg_{row}.{side}'] = {'rot': ((18 if heavy else 27) * stride, 0, 0)}
                pose[f'shin_{row}.{side}'] = {'rot': (22 * max(0, stride), 0, 0)}
    return kit.action(rig, name + '_Walk_Loop', frames, loop=True)


def build(name, heavy):
    collection = kit.coll(name)
    z = 1.42 if heavy else 1.86
    width = .87 if heavy else .48
    bones = [
        ('body', (0, 0, .68), (0, 0, z), None),
        ('head', (0, -.25, z), (0, -.88, z + .21), 'body'),
        ('spit_socket', (0, -.90, z + .15), (0, -1.12, z + .15), 'head'),
        ('tail', (0, .35, .72), (0, 1.45, .21), 'body'),
    ]
    limbs = []
    for side, sign in (('L', 1), ('R', -1)):
        shoulder = (sign * width, -.33, z)
        elbow = (sign * (width + .31), -.66, z - .39)
        wrist = (sign * (width + .40), -1.04, z - .35)
        tip = (sign * (width + .54), -2.00 if heavy else -1.45, z - .17)
        upper, fore, hook = [part + '.' + side for part in ('upper', 'fore', 'hook')]
        bones.extend(((upper, shoulder, elbow, 'body'), (fore, elbow, wrist, upper),
                      (hook, wrist, tip, fore)))
        limbs.append((upper, fore, hook, shoulder, elbow, wrist, tip, sign))
        for row, y in enumerate((.48, -.19) if heavy else (.27,)):
            hip = (sign * width * .79, y, z * .72)
            knee = (sign * (width + .35), y + .27, .57)
            foot = (sign * (width + .48), y - .12, .13)
            leg = f'leg_{row}.{side}'
            shin = f'shin_{row}.{side}'
            bones.extend(((leg, hip, knee, 'body'), (shin, knee, foot, leg)))
    rig = kit.make_armature(name + '_Rig', bones, collection)
    rig.data.bones['spit_socket'].use_deform = False

    def shell(label, point, size, bone, material='void'):
        obj = kit.sphere(name + '_' + label, point, size, kit.M[material], collection,
                         segments=10, rings=5)
        kit.bind_rigid(obj, rig, bone)

    def segment(label, a, b, r1, r2, bone, material='flesh'):
        obj = kit.taper_between(name + '_' + label, a, b, r1, r2,
                                kit.M[material], collection)
        kit.bind_rigid(obj, rig, bone)

    shell('Torso', (0, .13, z - .31), (width, .83 if heavy else .42, .66), 'body', 'flesh')
    for i in range(5):
        shell(f'Armor_{i}', (0, .63 - i*.22, z + .22 - abs(2-i)*.07),
              (width*(1.13-i*.08), .27, .30), 'body')
    shell('Head', (0, -.61, z + .12), (.40 if heavy else .27, .43, .27), 'head')
    for sign in (-1, 1):
        shell(f'Eye_{sign}', (sign*.20, -.88, z+.19), (.045, .065, .048), 'head', 'cyan')
    segment('Tail', (0,.35,.72), (0,1.45,.21), .32, .10, 'tail', 'void')
    for upper, fore, hook, shoulder, elbow, wrist, tip, sign in limbs:
        shell(upper, shoulder, (.30,.31,.30), upper)
        segment(upper, shoulder, elbow, .25 if heavy else .16, .15, upper)
        segment(fore, elbow, wrist, .16, .12, fore, 'void')
        bend = (tip[0] + sign*.31, tip[1]+.33, tip[2]-.09)
        inward = (tip[0] - sign*.24, tip[1]+.14, tip[2]+.09)
        segment(hook + '_Base', wrist, bend, .21 if heavy else .10, .16, hook, 'bone')
        segment(hook + '_Edge', bend, tip, .16, .08, hook, 'bone')
        segment(hook + '_Tip', tip, inward, .08, .006, hook, 'bone')
    for bone, a, b, _ in bones:
        if bone.startswith(('leg_', 'shin_')):
            segment(bone, a, b, .28 if heavy else .16, .17 if heavy else .09, bone, 'void')
            if bone.startswith('shin_'):
                shell(bone + '_Foot', b, (.24 if heavy else .14, .28, .13), bone, 'void')

    strike = 15 if heavy else 11
    poses = {}
    for frame, amount in ((1, 0), (7, -.55), (strike, 1), (strike+5, .36), (30, 0)):
        pose = {'body': {'rot': (16*amount, 0, 10*amount if heavy else 0)},
                'head': {'rot': (-12*amount, 0, 0)}}
        for upper, fore, hook, *_, sign in limbs:
            pose[upper] = {'rot': (-22*amount, 0, sign*(69 if heavy else 43)*amount)}
            pose[fore] = {'rot': (29*amount, 0, sign*22*amount)}
            pose[hook] = {'rot': (0, 0, sign*25*amount)}
        poses[frame] = pose
    clip = kit.action(rig, name + ('_HookSweep' if heavy else '_Spit'), poses)
    clip.pose_markers.new('MeleeImpact' if heavy else 'ProjectileRelease').frame = strike
    rig.animation_data.action = walk_action(rig, name, heavy)
    return rig


def build_venom_quill():
    collection = kit.coll('VOID_Quillcaster_Projectile')
    collection.hide_render = True
    collection.hide_viewport = True
    # Local origin is the launch anchor; the tip points along socket forward (-Y).
    venom = kit.mat('MAT_Void_Venom', (.58, .052, .91), .13, .34, (.42, .024, .83))
    parts = [
        kit.taper_between('Quill_Shaft', (0, .32, 0), (0, -.22, 0),
                          .026, .072, kit.M['void'], collection),
        kit.taper_between('Quill_VenomBand', (0, -.18, 0), (0, -.30, 0),
                          .074, .057, venom, collection),
        kit.taper_between('Quill_Tip', (0, -.29, 0), (0, -.69, 0),
                          .059, .003, kit.M['bone'], collection),
    ]
    for i in range(3):
        angle = math.tau * i / 3
        x, z = math.cos(angle), math.sin(angle)
        parts.append(kit.taper_between(
            f'Quill_Barb_{i}', (.035*x, -.09, .035*z), (.086*x, .14, .086*z),
            .027, .002, kit.M['void'], collection, vertices=4))
    collection.hide_viewport = False
    quill = kit.join_objects('VOID_Quillcaster_VenomQuill', parts, collection)
    bpy.context.scene.cursor.location = (0, 0, 0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    quill.asset_mark()
    quill.asset_data.description = 'Quillcaster projectile. Launch pivot at origin, forward -Y.'
    quill['launch_bone'] = 'spit_socket'
    quill['release_marker'] = 'ProjectileRelease'
    collection.hide_viewport = True
    return quill


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    kit.materials()
    ranged = build('VOID_Quillcaster', False)
    heavy = build('VOID_Shellbreaker', True)
    build_venom_quill()
    ranged.location.x = -2.8
    heavy.location.x = 2.8
    heavy.scale = (2.0, 2.0, 2.0)
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, 37
    scene.render.fps = 30
    scene.unit_settings.system = 'METRIC'
    for rig in (ranged, heavy):
        assert rig.animation_data.action['loop']
        assert bpy.data.objects[rig.name].type == 'ARMATURE'
    assert bpy.data.actions['VOID_Quillcaster_Spit'].pose_markers
    assert bpy.data.actions['VOID_Shellbreaker_HookSweep'].pose_markers
    scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(
        filepath=str(kit.ROOT + '/Libraries/Void_EliteCreatures.blend'), compress=True)


if __name__ == '__main__':
    main()
