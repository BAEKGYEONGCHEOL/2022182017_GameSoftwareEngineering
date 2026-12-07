import bpy
import math
import os
import sys
import json
from mathutils import Vector, Matrix


ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
LIB = os.path.join(ROOT, "Libraries")
PREVIEW = os.path.join(ROOT, "Previews")
DOCS = os.path.join(ROOT, "Documentation")
os.makedirs(LIB, exist_ok=True)
os.makedirs(PREVIEW, exist_ok=True)
os.makedirs(DOCS, exist_ok=True)


def clean():
    bpy.ops.object.mode_set(mode='OBJECT') if bpy.context.object and bpy.context.object.mode != 'OBJECT' else None
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    for block in (bpy.data.meshes, bpy.data.curves, bpy.data.armatures, bpy.data.materials,
                  bpy.data.cameras, bpy.data.lights, bpy.data.actions):
        for item in list(block):
            if item.users == 0:
                block.remove(item)


def mat(name, color, metallic=0.0, rough=0.55, emission=None):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.diffuse_color = (*color, 1.0)
    m.use_nodes = True
    bs = m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value = (*color, 1.0)
    bs.inputs['Metallic'].default_value = metallic
    bs.inputs['Roughness'].default_value = rough
    if emission:
        bs.inputs['Emission Color'].default_value = (*emission, 1.0)
        bs.inputs['Emission Strength'].default_value = 4.0
    return m


M = {}


def materials():
    global M
    M = {
        'skin_pale': mat('MAT_Human_Skin_Pale', (0.48, 0.38, 0.34), 0.0, 0.75),
        'skin_dark': mat('MAT_Human_Skin_Dark', (0.18, 0.12, 0.10), 0.0, 0.78),
        'cloth': mat('MAT_Cloth_Coal', (0.035, 0.045, 0.055), 0.05, 0.86),
        'armor': mat('MAT_Armor_Gunmetal', (0.075, 0.095, 0.105), 0.78, 0.33),
        'armor2': mat('MAT_Armor_Oxide', (0.18, 0.075, 0.035), 0.65, 0.48),
        'bone': mat('MAT_Void_Bone', (0.38, 0.35, 0.27), 0.05, 0.72),
        'void': mat('MAT_Void_Carapace', (0.105, 0.055, 0.14), 0.25, 0.42),
        'flesh': mat('MAT_Void_Flesh', (0.22, 0.045, 0.065), 0.0, 0.65),
        'cyan': mat('MAT_Emissive_Cyan', (0.01, 0.13, 0.17), 0.1, 0.25, (0.02, 0.65, 0.82)),
        'amber': mat('MAT_Emissive_Amber', (0.22, 0.08, 0.01), 0.1, 0.25, (1.0, 0.25, 0.015)),
        'red': mat('MAT_Emissive_Red', (0.18, 0.01, 0.015), 0.1, 0.28, (0.9, 0.015, 0.01)),
        'black': mat('MAT_Rubber_Black', (0.009, 0.012, 0.014), 0.15, 0.62),
        'steel': mat('MAT_Scratched_Steel', (0.18, 0.20, 0.21), 0.88, 0.28),
        'brass': mat('MAT_Ammunition_Brass', (0.34, 0.19, 0.055), 0.82, 0.26),
        'tracer': mat('MAT_Tracer_Orange', (0.34, 0.055, 0.008), 0.25, 0.22, (1.0, 0.08, 0.005)),
        'wall': mat('MAT_Hull_DarkMetal', (0.055, 0.065, 0.075), 0.82, 0.38),
        'trim': mat('MAT_Hull_Trim', (0.14, 0.15, 0.14), 0.72, 0.44),
        'medical': mat('MAT_Medical_Ceramic', (0.28, 0.32, 0.31), 0.3, 0.38),
        'rock': mat('MAT_Asteroid_Basalt', (0.055, 0.045, 0.04), 0.05, 0.94),
        'dust': mat('MAT_Asteroid_Dust', (0.19, 0.12, 0.075), 0.0, 1.0),
    }


def coll(name, parent=None):
    c = bpy.data.collections.new(name)
    (parent.children if parent else bpy.context.scene.collection.children).link(c)
    return c


def move_to(obj, collection):
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    collection.objects.link(obj)


def assign(obj, material):
    if material:
        obj.data.materials.append(material)
    return obj


def cube(name, loc, scale, material, collection, bevel=0.04, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(location=loc, rotation=rot)
    o = bpy.context.object
    o.name = name
    o.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        mod = o.modifiers.new('LowPolyEdge', 'BEVEL')
        mod.width = bevel
        mod.segments = 1
    assign(o, material)
    move_to(o, collection)
    return o


def cyl(name, loc, radius, depth, material, collection, rot=(0, 0, 0), vertices=8):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices, radius=radius, depth=depth, location=loc, rotation=rot)
    o = bpy.context.object
    o.name = name
    assign(o, material)
    move_to(o, collection)
    return o


def sphere(name, loc, scale, material, collection, segments=8, rings=4):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments, ring_count=rings, location=loc)
    o = bpy.context.object
    o.name = name
    o.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    assign(o, material)
    move_to(o, collection)
    return o


def torus(name, loc, major_radius, minor_radius, material, collection, rot=(0,0,0), major_segments=16, minor_segments=6):
    bpy.ops.mesh.primitive_torus_add(major_radius=major_radius, minor_radius=minor_radius,
        major_segments=major_segments, minor_segments=minor_segments, location=loc, rotation=rot)
    o=bpy.context.object
    o.name=name
    assign(o,material)
    move_to(o,collection)
    return o


def extruded_outline(name, outline, z_bottom, z_top, loc, material, collection):
    count=len(outline)
    verts=[(x,y,z_bottom) for x,y in outline]+[(x,y,z_top) for x,y in outline]
    faces=[]
    faces.append(tuple(range(count-1,-1,-1)))
    faces.append(tuple(range(count,count*2)))
    for i in range(count):
        j=(i+1)%count
        faces.append((i,j,count+j,count+i))
    mesh=bpy.data.meshes.new(name+'_Mesh')
    mesh.from_pydata(verts,[],faces); mesh.update()
    obj=bpy.data.objects.new(name,mesh); collection.objects.link(obj); obj.location=loc
    assign(obj,material)
    bevel=obj.modifiers.new('LowPolyEdge','BEVEL'); bevel.width=0.035; bevel.segments=1
    return obj


def cone(name, loc, r1, r2, depth, material, collection, rot=(0, 0, 0), vertices=7):
    bpy.ops.mesh.primitive_cone_add(vertices=vertices, radius1=r1, radius2=r2, depth=depth, location=loc, rotation=rot)
    o = bpy.context.object
    o.name = name
    assign(o, material)
    move_to(o, collection)
    return o


def beam_between(name, start, end, radius, material, collection, vertices=7):
    a, b = Vector(start), Vector(end)
    direction = b - a
    o = cyl(name, (a + b) * 0.5, radius, direction.length, material, collection, vertices=vertices)
    o.rotation_mode = 'QUATERNION'
    o.rotation_quaternion = direction.to_track_quat('Z', 'Y')
    return o


def taper_between(name, start, end, radius_start, radius_end, material, collection, vertices=6):
    a, b = Vector(start), Vector(end)
    direction = b - a
    o = cone(name, (a + b) * 0.5, radius_start, radius_end, direction.length, material, collection, vertices=vertices)
    o.rotation_mode = 'QUATERNION'
    o.rotation_quaternion = direction.to_track_quat('Z', 'Y')
    return o


def join_objects(name, objects, collection):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.hide_set(False)
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    result = objects[0]
    result.name = name
    move_to(result, collection)
    return result


def rotation_pivot(name, location, collection, axis, children=()):
    """Create an exportable empty whose origin is the mechanical rotation centre."""
    pivot = bpy.data.objects.new(name, None)
    collection.objects.link(pivot)
    pivot.location = location
    pivot.empty_display_type = 'CIRCLE'
    pivot.empty_display_size = 0.28
    pivot.rotation_mode = 'XYZ'
    bpy.context.view_layer.update()
    pivot['pivot_role'] = 'mechanical_rotation'
    pivot['rotation_axis'] = axis
    pivot['pivot_space'] = 'local'
    for obj in children:
        world = obj.matrix_world.copy()
        obj.parent = pivot
        obj.matrix_parent_inverse = Matrix.Identity(4)
        obj.matrix_basis = pivot.matrix_world.inverted() @ world
    return pivot


def add_loop_rotation(pivot, action_name, axis_index, frames=48):
    pivot.rotation_euler = (0, 0, 0)
    pivot.keyframe_insert('rotation_euler', frame=1, index=axis_index)
    pivot.rotation_euler[axis_index] = math.tau
    pivot.keyframe_insert('rotation_euler', frame=frames + 1, index=axis_index)
    action = pivot.animation_data.action
    action.name = action_name
    action.use_fake_user = True
    action['loop'] = True
    action['mechanical_rotation'] = True
    action['interpolation'] = 'LINEAR_RUNTIME_RECOMMENDED'
    return action


def make_armature(name, bones, collection, x=0):
    arm_data = bpy.data.armatures.new(name + '_Skeleton')
    arm = bpy.data.objects.new(name, arm_data)
    collection.objects.link(arm)
    arm.location.x = x
    arm.show_in_front = True
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    made = {}
    for bone_name, head, tail, parent in bones:
        b = arm.data.edit_bones.new(bone_name)
        b.head = head
        b.tail = tail
        if parent:
            b.parent = made[parent]
        made[bone_name] = b
    bpy.ops.object.mode_set(mode='POSE')
    for pb in arm.pose.bones:
        pb.rotation_mode = 'XYZ'
    bpy.ops.object.mode_set(mode='OBJECT')
    arm.select_set(False)
    return arm


def bind_rigid(obj, arm, bone):
    obj.parent = arm
    obj.parent_type = 'OBJECT'
    mod = obj.modifiers.new('SkeletalDeform', 'ARMATURE')
    mod.object = arm
    vg = obj.vertex_groups.new(name=bone)
    vg.add(range(len(obj.data.vertices)), 1.0, 'REPLACE')
    return obj


def detail_tag(obj, group):
    obj['detail_group'] = group
    obj['lod_recommendation'] = 'keep_lod0_remove_lod2'
    return obj


def hide_variant(obj):
    obj.hide_render = True
    obj.hide_set(True)
    obj['modular_variant'] = True


def action(arm, name, frames, loop=False, transition=None):
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = act
    for frame, poses in frames.items():
        for bone_name, values in poses.items():
            pb = arm.pose.bones.get(bone_name)
            if not pb:
                continue
            if 'rot' in values:
                pb.rotation_euler = [math.radians(v) for v in values['rot']]
                pb.keyframe_insert('rotation_euler', frame=frame, group=bone_name)
            if 'loc' in values:
                pb.location = values['loc']
                pb.keyframe_insert('location', frame=frame, group=bone_name)
    act['loop'] = loop
    act['fps'] = 30
    act['recommended_blend_frames'] = 5 if transition else 3
    if transition:
        act['transition'] = transition
    arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.rotation_euler = (0, 0, 0)
        pb.location = (0, 0, 0)
    return act


def humanoid_actions(arm):
    neutral = {1: {}}
    action(arm, 'HUM_Pose_Turn_Neg45', {1: {'spine': {'rot': (0, 0, 10)}, 'chest': {'rot': (0, 0, 18)}, 'head': {'rot': (0, 0, 17)}}})
    action(arm, 'HUM_Pose_Turn_Zero', neutral)
    action(arm, 'HUM_Pose_Turn_Pos45', {1: {'spine': {'rot': (0, 0, -10)}, 'chest': {'rot': (0, 0, -18)}, 'head': {'rot': (0, 0, -17)}}})
    walk = {
        1: {'upper_arm.L': {'rot': (28,0,0)}, 'upper_arm.R': {'rot': (-28,0,0)}, 'thigh.L': {'rot': (-30,0,0)}, 'thigh.R': {'rot': (30,0,0)}, 'root': {'loc': (0,0,0.02)}},
        8: {'upper_arm.L': {'rot': (0,0,0)}, 'upper_arm.R': {'rot': (0,0,0)}, 'thigh.L': {'rot': (0,0,0)}, 'thigh.R': {'rot': (0,0,0)}, 'root': {'loc': (0,0,0.0)}},
        15: {'upper_arm.L': {'rot': (-28,0,0)}, 'upper_arm.R': {'rot': (28,0,0)}, 'thigh.L': {'rot': (30,0,0)}, 'thigh.R': {'rot': (-30,0,0)}, 'root': {'loc': (0,0,0.02)}},
        22: {'upper_arm.L': {'rot': (0,0,0)}, 'upper_arm.R': {'rot': (0,0,0)}, 'thigh.L': {'rot': (0,0,0)}, 'thigh.R': {'rot': (0,0,0)}, 'root': {'loc': (0,0,0.0)}},
        29: {'upper_arm.L': {'rot': (28,0,0)}, 'upper_arm.R': {'rot': (-28,0,0)}, 'thigh.L': {'rot': (-30,0,0)}, 'thigh.R': {'rot': (30,0,0)}, 'root': {'loc': (0,0,0.02)}}}
    action(arm, 'HUM_Walk_Loop', walk, True)
    run = {
        1: {'chest': {'rot': (12,0,0)}, 'upper_arm.L': {'rot': (55,0,0)}, 'upper_arm.R': {'rot': (-55,0,0)}, 'thigh.L': {'rot': (-48,0,0)}, 'thigh.R': {'rot': (48,0,0)}, 'root': {'loc': (0,0,0.06)}},
        6: {'chest': {'rot': (12,0,0)}, 'upper_arm.L': {'rot': (0,0,0)}, 'upper_arm.R': {'rot': (0,0,0)}, 'thigh.L': {'rot': (0,0,0)}, 'thigh.R': {'rot': (0,0,0)}, 'root': {'loc': (0,0,0)}},
        11: {'chest': {'rot': (12,0,0)}, 'upper_arm.L': {'rot': (-55,0,0)}, 'upper_arm.R': {'rot': (55,0,0)}, 'thigh.L': {'rot': (48,0,0)}, 'thigh.R': {'rot': (-48,0,0)}, 'root': {'loc': (0,0,0.06)}},
        16: {'chest': {'rot': (12,0,0)}, 'upper_arm.L': {'rot': (0,0,0)}, 'upper_arm.R': {'rot': (0,0,0)}, 'thigh.L': {'rot': (0,0,0)}, 'thigh.R': {'rot': (0,0,0)}, 'root': {'loc': (0,0,0)}},
        21: {'chest': {'rot': (12,0,0)}, 'upper_arm.L': {'rot': (55,0,0)}, 'upper_arm.R': {'rot': (-55,0,0)}, 'thigh.L': {'rot': (-48,0,0)}, 'thigh.R': {'rot': (48,0,0)}, 'root': {'loc': (0,0,0.06)}}}
    action(arm, 'HUM_Run_Loop', run, True)
    action(arm, 'HUM_Turn_Left_90', {1:{}, 8:{'root':{'rot':(0,0,45)}, 'thigh.L':{'rot':(0,0,-12)}, 'thigh.R':{'rot':(0,0,12)}}, 16:{'root':{'rot':(0,0,90)}}})
    action(arm, 'HUM_Turn_Right_90', {1:{}, 8:{'root':{'rot':(0,0,-45)}, 'thigh.L':{'rot':(0,0,12)}, 'thigh.R':{'rot':(0,0,-12)}}, 16:{'root':{'rot':(0,0,-90)}}})
    action(arm, 'HUM_Attack_Melee', {1:{}, 8:{'chest':{'rot':(0,0,-25)},'upper_arm.R':{'rot':(-80,15,-25)},'lower_arm.R':{'rot':(-45,0,0)}}, 13:{'chest':{'rot':(0,0,35)},'upper_arm.R':{'rot':(70,-10,35)},'lower_arm.R':{'rot':(-15,0,0)}}, 24:{}})
    action(arm, 'HUM_Jump', {1:{'root':{'loc':(0,0,0)},'thigh.L':{'rot':(-15,0,0)},'thigh.R':{'rot':(-15,0,0)}}, 8:{'root':{'loc':(0,0,0.55)},'thigh.L':{'rot':(22,0,0)},'thigh.R':{'rot':(22,0,0)}}, 16:{'root':{'loc':(0,0,0.95)}}, 24:{'root':{'loc':(0,0,0.45)},'thigh.L':{'rot':(-25,0,0)},'thigh.R':{'rot':(-25,0,0)}}, 30:{'root':{'loc':(0,0,0)}}})
    action(arm, 'HUM_Walk_To_Run', {1:{'chest':{'rot':(0,0,0)}}, 10:{'chest':{'rot':(12,0,0)},'upper_arm.L':{'rot':(35,0,0)},'upper_arm.R':{'rot':(-35,0,0)}}, 16:{'chest':{'rot':(12,0,0)},'upper_arm.L':{'rot':(55,0,0)},'upper_arm.R':{'rot':(-55,0,0)}}}, transition='HUM_Walk_Loop -> HUM_Run_Loop')
    action(arm, 'HUM_Run_To_Walk', {1:{'chest':{'rot':(12,0,0)},'upper_arm.L':{'rot':(55,0,0)},'upper_arm.R':{'rot':(-55,0,0)}}, 10:{'chest':{'rot':(5,0,0)},'upper_arm.L':{'rot':(35,0,0)},'upper_arm.R':{'rot':(-35,0,0)}}, 16:{'chest':{'rot':(0,0,0)},'upper_arm.L':{'rot':(28,0,0)},'upper_arm.R':{'rot':(-28,0,0)}}}, transition='HUM_Run_Loop -> HUM_Walk_Loop')
    # Rifle actions are upper-body clips. The support hand closes on the foregrip while
    # the firing hand seats the stock against the shoulder. These are intended to layer
    # over locomotion after the pulse rifle has been acquired.
    rifle_pose = {
        'chest': {'rot': (4, 0, -7)},
        'upper_arm.R': {'rot': (-67, 13, -21)},
        'lower_arm.R': {'rot': (-82, 2, 8)},
        'hand.R': {'rot': (0, -8, 0)},
        'upper_arm.L': {'rot': (-51, -18, 29)},
        'lower_arm.L': {'rot': (-91, 4, -12)},
        'hand.L': {'rot': (0, 12, 0)},
        'head': {'rot': (2, 0, 5)}}
    action(arm, 'HUM_Aim_Rifle_Enter', {1: {}, 7: rifle_pose}, transition='locomotion -> HUM_Aim_Rifle_Idle')
    action(arm, 'HUM_Aim_Rifle_Idle', {
        1: rifle_pose,
        16: {**rifle_pose, 'chest': {'rot': (5, 0, -7)}, 'lower_arm.L': {'rot': (-89, 4, -12)}},
        31: rifle_pose}, True)
    action(arm, 'HUM_Aim_Rifle_Fire', {
        1: rifle_pose,
        3: {**rifle_pose, 'chest': {'rot': (2, 0, -5)}, 'upper_arm.R': {'rot': (-61, 13, -18)}, 'lower_arm.R': {'rot': (-76, 2, 8)}},
        8: rifle_pose})
    action(arm, 'HUM_Death_Fall', {
        1: {},
        7: {'root': {'rot': (0, 28, 12)}, 'chest': {'rot': (18, 0, -14)}, 'upper_arm.L': {'rot': (42, 0, -25)}, 'upper_arm.R': {'rot': (-18, 0, 31)}},
        15: {'root': {'rot': (0, 82, 18), 'loc': (0, 0, -0.42)}, 'chest': {'rot': (24, 8, -18)}, 'head': {'rot': (-14, 10, 12)}, 'upper_arm.L': {'rot': (65, -12, -38)}, 'upper_arm.R': {'rot': (-32, 10, 48)}, 'thigh.L': {'rot': (-22, 0, 14)}, 'thigh.R': {'rot': (28, 0, -18)}}})


def build_humanoid(root):
    c = coll('CHAR_Humanoid_Modular', root)
    rigc = coll('HUM_Rig', c)
    basec = coll('HUM_BaseBody', c)
    headc = coll('HUM_Heads_Faces', c)
    clothc = coll('HUM_Clothing_Armor', c)
    equipc = coll('HUM_Equipment', c)
    bones = [
        ('root',(0,0,0),(0,0,0.16),None),('pelvis',(0,0,0.82),(0,0,1.02),'root'),('spine',(0,0,1.02),(0,0,1.25),'pelvis'),('chest',(0,0,1.25),(0,0,1.48),'spine'),('neck',(0,0,1.48),(0,0,1.57),'chest'),('head',(0,0,1.57),(0,0,1.82),'neck'),
        ('upper_arm.L',(0,0,1.43),(0.34,0,1.25),'chest'),('lower_arm.L',(0.34,0,1.25),(0.58,0,1.06),'upper_arm.L'),('hand.L',(0.58,0,1.06),(0.67,0,0.99),'lower_arm.L'),
        ('upper_arm.R',(0,0,1.43),(-0.34,0,1.25),'chest'),('lower_arm.R',(-0.34,0,1.25),(-0.58,0,1.06),'upper_arm.R'),('hand.R',(-0.58,0,1.06),(-0.67,0,0.99),'lower_arm.R'),
        ('thigh.L',(0.13,0,0.88),(0.13,0,0.49),'pelvis'),('shin.L',(0.13,0,0.49),(0.13,0,0.12),'thigh.L'),('foot.L',(0.13,0,0.12),(0.13,-0.18,0.05),'shin.L'),
        ('thigh.R',(-0.13,0,0.88),(-0.13,0,0.49),'pelvis'),('shin.R',(-0.13,0,0.49),(-0.13,0,0.12),'thigh.R'),('foot.R',(-0.13,0,0.12),(-0.13,-0.18,0.05),'shin.R')]
    arm = make_armature('RIG_Humanoid_7Head', bones, rigc, x=-3.0)
    arm['height_m'] = 1.82
    arm['forward_axis'] = '-Y'
    arm['modular_standard'] = 'HUM_v1'
    pieces = [
        (cube('HUM_Body_Pelvis', (0,0,0.92),(0.22,0.13,0.13),M['cloth'],basec), 'pelvis'),
        (cube('HUM_Body_Torso', (0,0,1.29),(0.27,0.14,0.25),M['cloth'],basec), 'chest'),
        (sphere('HUM_Head_Base_A',(0,0,1.68),(0.14,0.12,0.17),M['skin_pale'],headc), 'head'),
    ]
    for side, sx in [('L',1),('R',-1)]:
        pieces += [
            (cyl(f'HUM_Body_UpperArm_{side}',(0.29*sx,0,1.29),0.075,0.38,M['skin_pale'],basec,rot=(0,math.radians(90),math.radians(32*sx))),f'upper_arm.{side}'),
            (cyl(f'HUM_Body_ForeArm_{side}',(0.50*sx,0,1.13),0.065,0.31,M['skin_pale'],basec,rot=(0,math.radians(90),math.radians(39*sx))),f'lower_arm.{side}'),
            (sphere(f'HUM_Body_Hand_{side}',(0.64*sx,-0.005,1.01),(0.07,0.055,0.09),M['skin_pale'],basec),f'hand.{side}'),
            (cyl(f'HUM_Body_Thigh_{side}',(0.13*sx,0,0.69),0.105,0.40,M['cloth'],basec),f'thigh.{side}'),
            (cyl(f'HUM_Body_Shin_{side}',(0.13*sx,0,0.30),0.085,0.38,M['cloth'],basec),f'shin.{side}'),
            (cube(f'HUM_Body_Foot_{side}',(0.13*sx,-0.08,0.08),(0.09,0.16,0.07),M['armor'],basec),f'foot.{side}')]
    for obj,bone in pieces:
        bind_rigid(obj,arm,bone)
    # Alternate modular components, aligned to the same skeleton.
    alt_head = sphere('HUM_Head_Base_B_Angular',(0,0,1.68),(0.13,0.115,0.18),M['skin_dark'],headc,segments=6,rings=4); bind_rigid(alt_head,arm,'head'); hide_variant(alt_head)
    face = cube('HUM_Face_Visor_Module',(0,-0.117,1.69),(0.105,0.018,0.045),M['cyan'],headc,0.01); bind_rigid(face,arm,'head')
    mask = cube('HUM_Face_Respirator_Module',(0,-0.148,1.61),(0.095,0.040,0.060),M['armor'],headc,0.018); bind_rigid(mask,arm,'head')
    helmet = sphere('HUM_Head_Helmet_Assault',(0,0.018,1.70),(0.175,0.150,0.205),M['armor'],headc,segments=10,rings=5); bind_rigid(helmet,arm,'head')
    helmet_band = cube('HUM_Helmet_BrowBand',(0,-0.132,1.75),(0.15,0.025,0.035),M['steel'],headc,0.012); bind_rigid(helmet_band,arm,'head')
    helmet_ridge = cube('HUM_Helmet_TopRidge',(0,0.005,1.895),(0.040,0.10,0.035),M['armor2'],headc,0.014); bind_rigid(helmet_ridge,arm,'head')
    for side,sx in [('L',1),('R',-1)]:
        pod=cyl(f'HUM_Helmet_SidePod_{side}',(0.174*sx,0.0,1.70),0.052,0.055,M['armor2'],headc,rot=(0,math.radians(90),0),vertices=8);bind_rigid(pod,arm,'head')
        lamp=sphere(f'HUM_Helmet_SideLamp_{side}',(0.203*sx,-0.020,1.735),(0.020,0.018,0.020),M['red'],headc,segments=6,rings=3);bind_rigid(lamp,arm,'head')
    chest = cube('HUM_Armor_Chest_Scavenger',(0,-0.10,1.34),(0.30,0.08,0.23),M['armor2'],clothc,0.04); bind_rigid(chest,arm,'chest')
    chest2 = cube('HUM_Armor_Chest_Military',(0,-0.11,1.34),(0.32,0.075,0.25),M['armor'],clothc,0.025); bind_rigid(chest2,arm,'chest'); hide_variant(chest2)
    backpack = cube('HUM_Equipment_LifeSupportPack',(0,0.19,1.32),(0.19,0.08,0.22),M['wall'],equipc,0.03); bind_rigid(backpack,arm,'chest')
    # Modular pulse rifle. Every component shares a prefix so the runtime exporter can
    # combine the complete weapon instead of exporting only a featureless receiver box.
    rifle_parts = [
        cube('HUM_Weapon_PulseRifle_Receiver',(-0.68,-0.10,1.00),(0.075,0.255,0.082),M['armor'],equipc,0.025),
        cube('HUM_Weapon_PulseRifle_UpperHousing',(-0.68,-0.12,1.095),(0.064,0.20,0.026),M['steel'],equipc,0.012),
        cube('HUM_Weapon_PulseRifle_Stock',(-0.68,0.245,1.015),(0.090,0.115,0.070),M['black'],equipc,0.025),
        cube('HUM_Weapon_PulseRifle_StockPad',(-0.68,0.370,1.025),(0.105,0.030,0.085),M['armor2'],equipc,0.018),
        cube('HUM_Weapon_PulseRifle_Grip',(-0.68,0.035,0.895),(0.050,0.060,0.115),M['black'],equipc,0.018,rot=(math.radians(-12),0,0)),
        cube('HUM_Weapon_PulseRifle_Magazine',(-0.68,-0.105,0.865),(0.060,0.080,0.120),M['armor2'],equipc,0.018,rot=(math.radians(8),0,0)),
        cube('HUM_Weapon_PulseRifle_Foregrip',(-0.68,-0.285,0.925),(0.045,0.045,0.085),M['black'],equipc,0.014,rot=(math.radians(-8),0,0)),
        cube('HUM_Weapon_PulseRifle_TopRail',(-0.68,-0.10,1.135),(0.038,0.245,0.012),M['steel'],equipc,0.005),
        cube('HUM_Weapon_PulseRifle_ScopeBody',(-0.68,-0.065,1.180),(0.055,0.105,0.040),M['black'],equipc,0.014),
        cyl('HUM_Weapon_PulseRifle_ScopeLens',(-0.68,-0.177,1.180),0.040,0.020,M['cyan'],equipc,rot=(math.radians(90),0,0),vertices=10),
        cyl('HUM_Weapon_PulseRifle_Barrel',(-0.68,-0.455,1.020),0.035,0.330,M['steel'],equipc,rot=(math.radians(90),0,0),vertices=10),
        cyl('HUM_Weapon_PulseRifle_Muzzle',(-0.68,-0.635,1.020),0.052,0.085,M['black'],equipc,rot=(math.radians(90),0,0),vertices=10),
        cyl('HUM_Weapon_PulseRifle_EnergyCoil_A',(-0.68,-0.310,1.045),0.058,0.025,M['cyan'],equipc,rot=(math.radians(90),0,0),vertices=10),
        cyl('HUM_Weapon_PulseRifle_EnergyCoil_B',(-0.68,-0.365,1.045),0.054,0.025,M['cyan'],equipc,rot=(math.radians(90),0,0),vertices=10),
        cube('HUM_Weapon_PulseRifle_StatusLight',(-0.757,-0.055,1.060),(0.010,0.050,0.018),M['amber'],equipc,0.004),
    ]
    for rifle_part in rifle_parts:
        bind_rigid(detail_tag(rifle_part,'HUM_WeaponDetail'),arm,'hand.R')
        hide_variant(rifle_part)
    # Layered detail pass: readable at quarter-view while retaining a low-poly silhouette.
    detail_parts=[]
    detail_parts += [(cube('HUM_Armor_ChestCenter',(0,-0.194,1.36),(0.12,0.018,0.16),M['armor'],clothc,0.012),'chest'),
                     (cube('HUM_Armor_ChestCollar',(0,-0.182,1.51),(0.22,0.025,0.035),M['steel'],clothc,0.012),'chest'),
                     (cube('HUM_Gear_Belt',(0,-0.145,1.02),(0.235,0.03,0.045),M['armor2'],equipc,0.012),'pelvis'),
                     (cube('HUM_Gear_BeltBuckle',(0,-0.181,1.02),(0.045,0.012,0.035),M['amber'],equipc,0.006),'pelvis'),
                     (cube('HUM_Face_Chin',(0,-0.123,1.59),(0.07,0.025,0.035),M['skin_pale'],headc,0.01),'head'),
                     (cone('HUM_Face_Nose',(0,-0.139,1.68),0.025,0.007,0.065,M['skin_pale'],headc,rot=(math.radians(90),0,0),vertices=5),'head')]
    for side,sx in [('L',1),('R',-1)]:
        detail_parts += [(cube(f'HUM_Armor_Shoulder_{side}',(0.25*sx,-0.025,1.43),(0.115,0.15,0.075),M['armor'],clothc,0.035,rot=(0,math.radians(8*sx),math.radians(8*sx))),f'upper_arm.{side}'),
                         (cube(f'HUM_Armor_Forearm_{side}',(0.50*sx,-0.035,1.14),(0.10,0.085,0.12),M['armor2'],clothc,0.025,rot=(0,0,math.radians(38*sx))),f'lower_arm.{side}'),
                         (cube(f'HUM_Armor_Knee_{side}',(0.13*sx,-0.085,0.49),(0.09,0.045,0.075),M['armor'],clothc,0.022),f'shin.{side}'),
                         (cube(f'HUM_Boot_Ankle_{side}',(0.13*sx,0,0.16),(0.105,0.11,0.09),M['black'],clothc,0.022),f'shin.{side}'),
                         (cube(f'HUM_Belt_Pouch_{side}',(0.18*sx,-0.155,1.00),(0.055,0.035,0.07),M['cloth'],equipc,0.015),'pelvis')]
        detail_parts += [(cube(f'HUM_Armor_ThighPlate_{side}',(0.13*sx,-0.085,0.72),(0.095,0.040,0.15),M['armor'],clothc,0.020),f'thigh.{side}'),
                         (cube(f'HUM_Armor_HipPlate_{side}',(0.23*sx,-0.030,0.94),(0.07,0.11,0.10),M['armor2'],clothc,0.020),'pelvis'),
                         (cyl(f'HUM_Suit_HosePort_{side}',(0.17*sx,-0.165,1.22),0.025,0.045,M['cyan'],equipc,rot=(math.radians(90),0,0),vertices=8),'chest')]
    for i,z in enumerate([1.11,1.17,1.23]):
        detail_parts.append((cube(f'HUM_Armor_AbdomenPlate_{i}',(0,-0.158,z),(0.16-i*0.012,0.018,0.028),M['steel'] if i==1 else M['armor'],clothc,0.008),'spine'))
    # Backpack vents and status indicators.
    for i,z in enumerate([1.20,1.30,1.40]):
        detail_parts.append((cube(f'HUM_LifeSupport_Vent_{i}',(0,0.281,z),(0.11,0.012,0.018),M['black'],equipc,0.004),'chest'))
    detail_parts.append((sphere('HUM_LifeSupport_Status',(0.13,0.281,1.47),(0.018,0.012,0.018),M['cyan'],equipc,segments=6,rings=3),'chest'))
    for obj,bone in detail_parts:
        bind_rigid(detail_tag(obj,'HUM_Lod0Detail'),arm,bone)
    for obj in c.all_objects:
        if obj.type == 'MESH': obj['socket_standard'] = 'HUM_v1'
    humanoid_actions(arm)
    return c, arm


def void_actions(arm):
    action(arm,'VOID_Pose_Turn_Neg45',{1:{'spine':{'rot':(0,0,12)},'neck':{'rot':(0,0,18)},'head':{'rot':(0,0,15)}}})
    action(arm,'VOID_Pose_Turn_Zero',{1:{}})
    action(arm,'VOID_Pose_Turn_Pos45',{1:{'spine':{'rot':(0,0,-12)},'neck':{'rot':(0,0,-18)},'head':{'rot':(0,0,-15)}}})
    walk={1:{'leg_front.L':{'rot':(25,0,0)},'leg_front.R':{'rot':(-25,0,0)},'leg_back.L':{'rot':(-22,0,0)},'leg_back.R':{'rot':(22,0,0)}},9:{'leg_front.L':{'rot':(-25,0,0)},'leg_front.R':{'rot':(25,0,0)},'leg_back.L':{'rot':(22,0,0)},'leg_back.R':{'rot':(-22,0,0)}},17:{'leg_front.L':{'rot':(25,0,0)},'leg_front.R':{'rot':(-25,0,0)},'leg_back.L':{'rot':(-22,0,0)},'leg_back.R':{'rot':(22,0,0)}}}
    action(arm,'VOID_Walk_Loop',walk,True)
    run={1:{'root':{'loc':(0,0,0.08)},'spine':{'rot':(12,0,0)},'leg_front.L':{'rot':(42,0,0)},'leg_front.R':{'rot':(-42,0,0)},'leg_back.L':{'rot':(-38,0,0)},'leg_back.R':{'rot':(38,0,0)}},6:{'root':{'loc':(0,0,0)},'leg_front.L':{'rot':(-42,0,0)},'leg_front.R':{'rot':(42,0,0)},'leg_back.L':{'rot':(38,0,0)},'leg_back.R':{'rot':(-38,0,0)}},11:{'root':{'loc':(0,0,0.08)},'spine':{'rot':(12,0,0)},'leg_front.L':{'rot':(42,0,0)},'leg_front.R':{'rot':(-42,0,0)},'leg_back.L':{'rot':(-38,0,0)},'leg_back.R':{'rot':(38,0,0)}}}
    action(arm,'VOID_Run_Loop',run,True)
    action(arm,'VOID_Turn_Left_90',{1:{},8:{'root':{'rot':(0,0,45)},'neck':{'rot':(0,0,-20)}},16:{'root':{'rot':(0,0,90)}}})
    action(arm,'VOID_Turn_Right_90',{1:{},8:{'root':{'rot':(0,0,-45)},'neck':{'rot':(0,0,20)}},16:{'root':{'rot':(0,0,-90)}}})
    action(arm,'VOID_Attack_Pounce',{1:{'spine':{'rot':(-8,0,0)}},8:{'root':{'loc':(0,-0.18,0.12)},'spine':{'rot':(25,0,0)},'blade.L':{'rot':(-60,0,20)},'blade.R':{'rot':(-60,0,-20)}},13:{'root':{'loc':(0,-0.65,0.30)},'head':{'rot':(-25,0,0)},'blade.L':{'rot':(35,0,-15)},'blade.R':{'rot':(35,0,15)}},24:{}})
    action(arm,'VOID_Attack_Claw',{1:{'root':{'loc':(0,0,0)},'spine':{'rot':(-12,0,0)},'blade.L':{'rot':(-72,-8,42)},'blade.R':{'rot':(-72,8,-42)}},5:{'root':{'loc':(0,-0.12,0.08)},'spine':{'rot':(8,0,0)},'blade.L':{'rot':(-88,-14,62)},'blade.R':{'rot':(-88,14,-62)}},9:{'root':{'loc':(0,-0.42,0.14)},'spine':{'rot':(24,0,0)},'chest':{'rot':(12,0,0)},'blade.L':{'rot':(48,12,-48)},'blade.R':{'rot':(48,-12,48)},'head':{'rot':(-18,0,0)}},14:{'root':{'loc':(0,-0.18,0.04)},'spine':{'rot':(4,0,0)},'blade.L':{'rot':(12,0,-12)},'blade.R':{'rot':(12,0,12)}},18:{}})
    action(arm,'VOID_Jump',{1:{'root':{'loc':(0,0,0)},'leg_back.L':{'rot':(-25,0,0)},'leg_back.R':{'rot':(-25,0,0)}},8:{'root':{'loc':(0,-0.22,0.45)},'leg_back.L':{'rot':(30,0,0)},'leg_back.R':{'rot':(30,0,0)}},15:{'root':{'loc':(0,-0.5,0.85)}},23:{'root':{'loc':(0,-0.75,0.35)}},30:{'root':{'loc':(0,-0.85,0)}}})
    action(arm,'VOID_Walk_To_Run',{1:{'spine':{'rot':(0,0,0)}},12:{'spine':{'rot':(12,0,0)},'root':{'loc':(0,0,0.06)}}},transition='VOID_Walk_Loop -> VOID_Run_Loop')
    action(arm,'VOID_Run_To_Walk',{1:{'spine':{'rot':(12,0,0)},'root':{'loc':(0,0,0.06)}},12:{'spine':{'rot':(0,0,0)},'root':{'loc':(0,0,0)}}},transition='VOID_Run_Loop -> VOID_Walk_Loop')
    action(arm,'VOID_Death_Collapse',{1:{},7:{'spine':{'rot':(0,24,12)},'neck':{'rot':(18,0,-16)},'leg_front.L':{'rot':(48,0,22)},'leg_back.R':{'rot':(-38,0,-18)}},16:{'root':{'loc':(0,0,-0.34),'rot':(0,68,18)},'spine':{'rot':(0,18,20)},'neck':{'rot':(34,0,-28)},'head':{'rot':(22,12,-18)},'leg_front.L':{'rot':(72,0,28)},'leg_front.R':{'rot':(-52,0,-24)},'leg_back.L':{'rot':(46,0,20)},'leg_back.R':{'rot':(-64,0,-28)}}})


def build_void(root):
    c=coll('CHAR_Void_Quadruped_Modular',root); rigc=coll('VOID_Rig',c); basec=coll('VOID_BaseBody',c); modc=coll('VOID_ModularParts',c)
    bones=[('root',(0,0,0.25),(0,0,0.45),None),('spine',(0,0,0.48),(0,-0.50,0.62),'root'),('chest',(0,-0.50,0.62),(0,-0.88,0.68),'spine'),('neck',(0,-0.88,0.68),(0,-1.12,0.66),'chest'),('head',(0,-1.12,0.66),(0,-1.42,0.59),'neck'),('tail',(0,0.15,0.48),(0,0.75,0.52),'spine'),
    ('leg_front.L',(0.23,-0.62,0.58),(0.35,-0.70,0.28),'chest'),('paw_front.L',(0.35,-0.70,0.28),(0.37,-0.91,0.06),'leg_front.L'),('leg_front.R',(-0.23,-0.62,0.58),(-0.35,-0.70,0.28),'chest'),('paw_front.R',(-0.35,-0.70,0.28),(-0.37,-0.91,0.06),'leg_front.R'),
    ('leg_back.L',(0.25,-0.02,0.48),(0.44,0.08,0.25),'spine'),('paw_back.L',(0.44,0.08,0.25),(0.42,-0.05,0.05),'leg_back.L'),('leg_back.R',(-0.25,-0.02,0.48),(-0.44,0.08,0.25),'spine'),('paw_back.R',(-0.44,0.08,0.25),(-0.42,-0.05,0.05),'leg_back.R'),
    ('blade.L',(0.22,-0.82,0.68),(0.52,-1.08,0.72),'chest'),('blade.R',(-0.22,-0.82,0.68),(-0.52,-1.08,0.72),'chest')]
    arm=make_armature('RIG_Void_Quadruped',bones,rigc,x=0.0); arm['forward_axis']='-Y'; arm['modular_standard']='VOID_v1'
    parts=[(sphere('VOID_Body_Abdomen',(0,-0.05,0.50),(0.34,0.48,0.25),M['flesh'],basec),'spine'),(sphere('VOID_Body_Thorax',(0,-0.62,0.64),(0.38,0.42,0.29),M['void'],basec),'chest'),(sphere('VOID_Head_Base',(0,-1.20,0.63),(0.28,0.34,0.22),M['void'],basec,segments=7,rings=4),'head')]
    for side,sx in [('L',1),('R',-1)]:
        parts += [(cyl(f'VOID_Leg_Front_{side}',(0.29*sx,-0.67,0.42),0.09,0.40,M['flesh'],basec,rot=(math.radians(18),math.radians(18*sx),0),vertices=6),f'leg_front.{side}'),(cone(f'VOID_Paw_Front_{side}',(0.36*sx,-0.82,0.16),0.075,0.035,0.35,M['bone'],basec,rot=(math.radians(35),0,0),vertices=5),f'paw_front.{side}'),(cyl(f'VOID_Leg_Back_{side}',(0.34*sx,0.02,0.35),0.11,0.40,M['flesh'],basec,rot=(0,math.radians(35*sx),0),vertices=6),f'leg_back.{side}'),(cone(f'VOID_Paw_Back_{side}',(0.43*sx,0.00,0.14),0.08,0.035,0.32,M['bone'],basec,rot=(math.radians(20),0,0),vertices=5),f'paw_back.{side}'),(cone(f'VOID_Blade_Fore_{side}',(0.43*sx,-1.0,0.70),0.11,0.015,0.58,M['bone'],basec,rot=(math.radians(70),math.radians(18*sx),0),vertices=5),f'blade.{side}')]
    parts.append((cone('VOID_Tail_Base',(0,0.48,0.50),0.14,0.025,0.85,M['flesh'],basec,rot=(math.radians(90),0,0),vertices=7),'tail'))
    for obj,bone in parts: bind_rigid(obj,arm,bone)
    # Oversized dorsal scythes define the assault silhouette. Three rigid segments share
    # the blade bone so the existing pounce/attack action drives the complete claw.
    for side,sx in [('L',1),('R',-1)]:
        scythe_parts=[
            sphere(f'VOID_Scythe_Shoulder_{side}',(0.27*sx,-0.58,0.76),(0.13,0.12,0.13),M['void'],modc,segments=7,rings=4),
            beam_between(f'VOID_Scythe_UpperArm_{side}',(0.27*sx,-0.58,0.76),(0.39*sx,-0.43,1.08),0.085,M['flesh'],modc,vertices=7),
            taper_between(f'VOID_Scythe_BladeRoot_{side}',(0.39*sx,-0.43,1.08),(0.49*sx,-0.72,1.27),0.105,0.060,M['bone'],modc,vertices=6),
            taper_between(f'VOID_Scythe_BladeTip_{side}',(0.49*sx,-0.72,1.27),(0.46*sx,-1.38,0.91),0.078,0.006,M['bone'],modc,vertices=6)]
        for part in scythe_parts:
            bind_rigid(detail_tag(part,'VOID_PrimaryScythe'),arm,f'blade.{side}')
    horns=[]
    for side,sx in [('L',1),('R',-1)]:
        h=cone(f'VOID_Head_Horn_{side}',(0.19*sx,-1.34,0.80),0.07,0.0,0.38,M['bone'],modc,rot=(math.radians(55),math.radians(15*sx),0),vertices=5);bind_rigid(h,arm,'head');horns.append(h)
    for i,(ex,ez) in enumerate([(-0.09,0.71),(-0.035,0.74),(0.035,0.74),(0.09,0.71)]):
        eye=sphere(f'VOID_Face_Eye_{i}',(ex,-1.455,ez),(0.026,0.022,0.026),M['red'],modc,segments=6,rings=3);bind_rigid(eye,arm,'head')
    mouth=cube('VOID_Face_Mouth',(0,-1.465,0.58),(0.12,0.018,0.038),M['black'],modc,0.012);bind_rigid(mouth,arm,'head')
    for side,sx in [('L',1),('R',-1)]:
        mand=cone(f'VOID_Face_Mandible_{side}',(0.12*sx,-1.50,0.56),0.045,0.008,0.28,M['bone'],modc,rot=(math.radians(70),math.radians(22*sx),0),vertices=5);bind_rigid(mand,arm,'head')
        for idx,(px,py,pz,bone) in enumerate([(0.37,-0.93,0.055,f'paw_front.{side}'),(0.31,-0.91,0.05,f'paw_front.{side}'),(0.43,-0.18,0.045,f'paw_back.{side}'),(0.37,-0.16,0.04,f'paw_back.{side}')]):
            claw=cone(f'VOID_Claw_{side}_{idx}',(px*sx,py,pz),0.028,0.004,0.17,M['bone'],modc,rot=(math.radians(78),0,0),vertices=4);bind_rigid(claw,arm,bone);detail_tag(claw,'VOID_Lod0Detail')
    for i,(y,z,s) in enumerate([(0.18,0.75,0.20),(-0.10,0.79,0.23),(-0.38,0.82,0.21),(-0.66,0.84,0.17)]):
        plate=cone(f'VOID_Back_DorsalPlate_{i}',(0,y,z),s,0.015,s*1.45,M['void'],modc,rot=(0,0,0),vertices=5);bind_rigid(plate,arm,'spine' if i<2 else 'chest');detail_tag(plate,'VOID_Lod0Detail')
    for side,sx in [('L',1),('R',-1)]:
        joint=sphere(f'VOID_FrontJoint_{side}',(0.29*sx,-0.68,0.38),(0.115,0.105,0.105),M['void'],modc,segments=6,rings=3);bind_rigid(joint,arm,f'leg_front.{side}')
        joint2=sphere(f'VOID_BackJoint_{side}',(0.36*sx,0.03,0.30),(0.13,0.12,0.115),M['void'],modc,segments=6,rings=3);bind_rigid(joint2,arm,f'leg_back.{side}')
    shell=cube('VOID_Back_Carapace_Heavy',(0,0.0,0.75),(0.30,0.40,0.10),M['void'],modc,0.05);bind_rigid(shell,arm,'spine');hide_variant(shell)
    tailblade=cone('VOID_Tail_TerminalBlade',(0,0.89,0.51),0.12,0.0,0.42,M['bone'],modc,rot=(math.radians(90),0,0),vertices=5);bind_rigid(tailblade,arm,'tail')
    for obj in c.all_objects:
        if obj.type=='MESH':obj['socket_standard']='VOID_v1'
    void_actions(arm)
    return c,arm


def build_ship(root):
    c=coll('ENV_Ship_ModularKit',root); walls=coll('SHIP_Walls',c); devices=coll('SHIP_Devices',c); medical=coll('SHIP_Medical',c); controls=coll('SHIP_Controls',c); floors=coll('SHIP_Floors',c)
    # 2 m grid modular wall kit.
    cube('SHIP_Wall_Solid_2m',(3.6,0,1.0),(1.0,0.10,1.0),M['wall'],walls,0.025)
    cube('SHIP_Wall_Ribbed_2m',(5.8,0,1.0),(1.0,0.10,1.0),M['wall'],walls,0.025)
    for x in [5.0,5.4,5.8,6.2,6.6]: cube(f'SHIP_Wall_Rib_{x:.1f}',(x,-0.14,1.0),(0.045,0.05,0.90),M['trim'],walls,0.015)
    cube('SHIP_Wall_Corner_Inner',(7.4,0,1.0),(0.10,1.0,1.0),M['wall'],walls,0.025)
    cube('SHIP_Door_Frame_Top',(9.0,0,1.88),(1.0,0.14,0.12),M['trim'],walls,0.025)
    cube('SHIP_Door_Frame_L',(8.12,0,0.94),(0.12,0.14,0.94),M['trim'],walls,0.025)
    cube('SHIP_Door_Frame_R',(9.88,0,0.94),(0.12,0.14,0.94),M['trim'],walls,0.025)
    # Consoles and ship devices.
    cube('SHIP_Console_Base',(3.7,-2.2,0.55),(0.82,0.46,0.55),M['wall'],controls,0.09)
    cube('SHIP_Console_Desk',(3.7,-2.48,0.83),(1.08,0.36,0.12),M['armor'],controls,0.06,rot=(math.radians(8),0,0))
    cube('SHIP_Console_Screen',(3.7,-2.62,1.25),(0.60,0.05,0.32),M['cyan'],controls,0.035,rot=(math.radians(15),0,0))
    for sx in [-1,1]:
        cube(f'SHIP_Console_Wing_{sx}',(3.7+sx*0.82,-2.39,0.76),(0.28,0.34,0.10),M['armor2'],controls,0.05,rot=(0,0,math.radians(-10*sx)))
        cube(f'SHIP_Console_SideScreen_{sx}',(3.7+sx*0.80,-2.63,1.04),(0.25,0.035,0.20),M['cyan'],controls,0.025,rot=(math.radians(18),0,math.radians(-10*sx)))
        cyl(f'SHIP_Console_Throttle_{sx}',(3.7+sx*0.72,-2.70,0.88),0.045,0.22,M['steel'],controls,rot=(math.radians(68),0,0),vertices=10)
    cube('SHIP_PilotSeat_Base',(5.1,-2.1,0.24),(0.34,0.38,0.24),M['armor'],controls,0.08)
    cube('SHIP_PilotSeat_Back',(5.1,-1.78,0.72),(0.34,0.12,0.56),M['armor'],controls,0.08,rot=(math.radians(-8),0,0))
    cyl('SHIP_Device_OxygenTank',(6.5,-2.0,0.82),0.30,1.55,M['medical'],devices,vertices=12)
    cube('SHIP_Device_PowerJunction',(7.4,-2.0,0.62),(0.42,0.25,0.62),M['wall'],devices,0.05)
    for z in [0.35,0.62,0.89]: cube(f'SHIP_Device_PowerLight_{z}',(7.4,-2.27,z),(0.22,0.025,0.035),M['amber'],devices,0.01)
    # Medical station and pod.
    cube('SHIP_MedBed_Base',(8.9,-2.0,0.46),(1.30,0.56,0.28),M['medical'],medical,0.10)
    cube('SHIP_MedBed_Pad',(8.9,-2.0,0.79),(1.18,0.47,0.10),M['cloth'],medical,0.06)
    cube('SHIP_MedBed_FootModule',(7.73,-2.0,0.74),(0.18,0.52,0.42),M['wall'],medical,0.07)
    cube('SHIP_MedBed_HeadModule',(10.07,-2.0,0.92),(0.20,0.54,0.58),M['medical'],medical,0.07)
    cube('SHIP_MedScanner_Arch',(8.9,-2.0,1.62),(0.10,0.72,0.10),M['cyan'],medical,0.04)
    cube('SHIP_MedCabinet',(10.7,-2.0,0.82),(0.55,0.25,0.82),M['medical'],medical,0.05)
    # Rounded housings, articulated supports and exposed service hardware keep the
    # interior kit from reading as a collection of plain cuboids.
    for sx in [-1,1]:
        sphere(f'SHIP_Console_SideHousing_{sx}',(3.7+sx*0.44,-2.24,0.50),(0.11,0.28,0.34),M['armor'],controls,segments=10,rings=5)
        beam_between(f'SHIP_Console_Support_{sx}',(3.7+sx*0.34,-2.02,0.12),(3.7+sx*0.40,-2.35,0.70),0.035,M['steel'],controls,vertices=8)
    cyl('SHIP_Console_HoloProjector',(3.7,-2.48,1.13),0.12,0.055,M['steel'],controls,vertices=12)
    sphere('SHIP_Console_HoloEmitter',(3.7,-2.49,1.19),(0.055,0.055,0.035),M['cyan'],controls,segments=10,rings=5)
    for i in range(5):
        cyl(f'SHIP_Console_Dial_{i}',(3.52+i*0.09,-2.575,0.60+(i%2)*0.08),0.020,0.018,M['amber'] if i==2 else M['steel'],controls,rot=(math.radians(90),0,0),vertices=10)
    sphere('SHIP_PilotSeat_Cushion',(5.1,-2.15,0.48),(0.29,0.34,0.12),M['cloth'],controls,segments=12,rings=6)
    sphere('SHIP_PilotSeat_Headrest',(5.1,-1.72,1.13),(0.22,0.13,0.18),M['cloth'],controls,segments=12,rings=6)
    for sx in [-1,1]:
        beam_between(f'SHIP_PilotSeat_Arm_{sx}',(5.1+sx*0.27,-2.18,0.48),(5.1+sx*0.34,-2.02,0.78),0.045,M['steel'],controls,vertices=8)
        sphere(f'SHIP_PilotSeat_ControlGrip_{sx}',(5.1+sx*0.34,-2.04,0.82),(0.055,0.075,0.075),M['black'],controls,segments=8,rings=4)
    cyl('SHIP_Device_PowerCore',(7.4,-2.29,0.64),0.16,0.78,M['cyan'],devices,vertices=12)
    for z in [0.30,0.50,0.70,0.90,1.08]:
        cyl(f'SHIP_PowerJunction_CoreRing_{z}',(7.4,-2.30,z),0.205,0.045,M['steel'],devices,vertices=12)
    for sx in [-1,1]:
        beam_between(f'SHIP_PowerJunction_Conduit_{sx}',(7.4+sx*0.25,-2.23,0.28),(7.4+sx*0.48,-2.05,0.08),0.035,M['armor2'],devices,vertices=8)
        sphere(f'SHIP_PowerJunction_Insulator_{sx}',(7.4+sx*0.40,-2.12,0.16),(0.070,0.070,0.090),M['black'],devices,segments=8,rings=4)
    for sx in [-1,1]:
        cyl(f'SHIP_MedBed_Hydraulic_{sx}',(8.9+sx*0.70,-2.0,0.32),0.055,0.44,M['steel'],medical,vertices=10)
        beam_between(f'SHIP_MedBed_ScannerArm_{sx}',(8.9+sx*0.78,-2.0,0.70),(8.9+sx*0.48,-2.0,1.34),0.045,M['medical'],medical,vertices=10)
        sphere(f'SHIP_MedScanner_Sensor_{sx}',(8.9+sx*0.42,-2.0,1.38),(0.095,0.12,0.075),M['cyan'],medical,segments=10,rings=5)
    sphere('SHIP_MedBed_HeadCushion',(8.9,-1.74,0.79),(0.34,0.18,0.09),M['cloth'],medical,segments=12,rings=6)
    cyl('SHIP_MedScanner_Rotator',(8.9,-2.0,1.47),0.13,0.10,M['steel'],medical,rot=(0,math.radians(90),0),vertices=12)
    # Heavy drive machinery and life-support equipment are separate runtime assets.
    engine_x=13.0
    cube('SHIP_Engine_Cradle',(engine_x,-2.0,0.30),(1.18,0.62,0.22),M['wall'],devices,0.10)
    cyl('SHIP_Engine_ReactorCore',(engine_x,-2.0,0.92),0.47,1.55,M['cyan'],devices,rot=(0,math.radians(90),0),vertices=16)
    for ix,xoff in enumerate([-0.82,-0.54,-0.26,0.26,0.54,0.82]):
        cyl(f'SHIP_Engine_ContainmentRing_{ix}',(engine_x+xoff,-2.0,0.92),0.62,0.10,M['steel'],devices,rot=(0,math.radians(90),0),vertices=14)
    for sx in [-1,1]:
        cube(f'SHIP_Engine_EndHousing_{sx}',(engine_x+sx*1.03,-2.0,0.92),(0.22,0.57,0.57),M['armor'],devices,0.10)
        beam_between(f'SHIP_Engine_Brace_{sx}',(engine_x+sx*0.76,-2.45,0.24),(engine_x+sx*0.55,-2.31,1.37),0.065,M['armor2'],devices,vertices=10)
        cyl(f'SHIP_Engine_Coupling_{sx}',(engine_x+sx*1.28,-2.0,0.92),0.31,0.34,M['black'],devices,rot=(0,math.radians(90),0),vertices=12)
    for iz,z in enumerate([0.47,1.37]):
        beam_between(f'SHIP_Engine_CoolantLine_{iz}',(engine_x-0.86,-2.54,z),(engine_x+0.86,-2.54,z),0.055,M['medical'],devices,vertices=10)
    cube('SHIP_Engine_ServicePanel',(engine_x,-2.63,1.62),(0.48,0.05,0.23),M['amber'],devices,0.025,rot=(math.radians(10),0,0))

    coolant_x=16.2
    cube('SHIP_Coolant_Base',(coolant_x,-2.0,0.20),(1.05,0.55,0.20),M['wall'],devices,0.08)
    for sx in [-1,1]:
        tank_x=coolant_x+sx*0.52
        cyl(f'SHIP_Coolant_Tank_{sx}',(tank_x,-2.0,0.98),0.34,1.42,M['medical'],devices,vertices=14)
        cyl(f'SHIP_Coolant_TankCap_{sx}',(tank_x,-2.0,1.74),0.24,0.18,M['steel'],devices,vertices=12)
        for iz,z in enumerate([0.52,1.05,1.48]):
            cyl(f'SHIP_Coolant_TankBand_{sx}_{iz}',(tank_x,-2.0,z),0.37,0.065,M['armor2'],devices,vertices=14)
        beam_between(f'SHIP_Coolant_FeedLine_{sx}',(tank_x,-2.28,0.42),(coolant_x+sx*0.22,-2.44,0.18),0.055,M['cyan'],devices,vertices=10)
    cube('SHIP_Coolant_Manifold',(coolant_x,-2.48,0.86),(0.30,0.15,0.38),M['armor'],devices,0.06)
    for iz,z in enumerate([0.65,0.86,1.07]):
        cube(f'SHIP_Coolant_Status_{iz}',(coolant_x,-2.645,z),(0.18,0.018,0.035),M['cyan'] if iz<2 else M['amber'],devices,0.008)
    for sx in [-1,1]:
        cyl(f'SHIP_Coolant_Valve_{sx}',(coolant_x+sx*0.24,-2.66,0.50),0.095,0.045,M['amber'],devices,rot=(math.radians(90),0,0),vertices=10)
    # Architectural seams, fasteners, vents and controls break up large silhouettes.
    for wall_x in [3.6,5.8]:
        cube(f'SHIP_Wall_Inset_{wall_x}',(wall_x,-0.112,1.0),(0.72,0.012,0.70),M['black'],walls,0.018)
        for sx in [-0.82,0.82]:
            for z in [0.22,1.78]:
                cyl(f'SHIP_Wall_Bolt_{wall_x}_{sx}_{z}',(wall_x+sx,-0.135,z),0.035,0.025,M['steel'],walls,rot=(math.radians(90),0,0),vertices=6)
    for i,z in enumerate([0.48,0.62,0.76]):
        cube(f'SHIP_Console_Key_{i}',(3.70+(i-1)*0.12,-2.574,z),(0.042,0.012,0.025),M['amber'] if i==1 else M['cyan'],controls,0.006)
    for i,x in enumerate([4.87,5.10,5.33]):
        cyl(f'SHIP_PilotSeat_BaseRail_{i}',(x,-2.18,0.08),0.035,0.65,M['steel'],controls,rot=(math.radians(90),0,0),vertices=8)
    cube('SHIP_MedBed_SideRail_L',(8.9-0.82,-2.02,0.82),(0.035,0.34,0.14),M['steel'],medical,0.018)
    cube('SHIP_MedBed_SideRail_R',(8.9+0.82,-2.02,0.82),(0.035,0.34,0.14),M['steel'],medical,0.018)
    cube('SHIP_MedBed_Monitor',(9.62,-2.18,1.18),(0.18,0.045,0.15),M['cyan'],medical,0.025,rot=(0,math.radians(-12),0))
    for i,z in enumerate([0.30,0.55,0.80,1.05,1.30]):
        cube(f'SHIP_MedCabinet_Drawer_{i}',(10.7,-2.268,z),(0.45,0.018,0.085),M['trim'],medical,0.012)
        cube(f'SHIP_MedCabinet_Handle_{i}',(10.7,-2.295,z),(0.10,0.010,0.018),M['steel'],medical,0.006)
    for i,z in enumerate([0.32,0.48,0.64,0.80,0.96]):
        cube(f'SHIP_PowerJunction_Vent_{i}',(7.4+(i%2)*0.08-0.04,-2.272,z),(0.13,0.012,0.018),M['black'],devices,0.004)
    # Door access panel and hazard marker.
    cube('SHIP_Door_AccessPanel',(9.66,-0.16,1.08),(0.10,0.035,0.20),M['black'],walls,0.018)
    cube('SHIP_Door_AccessLight',(9.66,-0.198,1.15),(0.055,0.012,0.025),M['cyan'],walls,0.006)
    # Floor tiles are material samples and snap-ready geometry.
    floor_mats=[]
    for name,color,metal,rough in [('MAT_Floor_Deck',(0.045,0.055,0.060),0.85,0.42),('MAT_Floor_Caution',(0.25,0.12,0.012),0.55,0.5),('MAT_Floor_Dust',(0.12,0.075,0.04),0.15,0.9),('MAT_Floor_BioCorruption',(0.12,0.025,0.07),0.05,0.68)]: floor_mats.append(mat(name,color,metal,rough))
    for i,fm in enumerate(floor_mats):
        tile=cube(f'SHIP_FloorTile_{fm.name.replace("MAT_Floor_","")}',(3.6+i*2.2,-4.0,0),(1.0,1.0,0.06),fm,floors,0.025)
        for j in [-0.65,0,0.65]: cube(f'{tile.name}_Groove_{j}',(tile.location.x+j,-4.0,-0.07),(0.025,1.0,0.015),M['trim'],floors,0.005)
        for j in [-0.65,0,0.65]: cube(f'{tile.name}_CrossGroove_{j}',(tile.location.x,-4.0+j,-0.068),(1.0,0.022,0.014),M['black'],floors,0.004)
    # Raised grate and warning stripes as reusable overlays.
    for i in range(7):
        cube(f'SHIP_Floor_GrateBar_{i}',(3.6-0.72+i*0.24,-4.0,0.075),(0.065,0.72,0.018),M['steel'],floors,0.01)
    for i in range(6):
        cube(f'SHIP_Floor_HazardStripe_{i}',(5.8-0.82+i*0.32,-4.0,0.078),(0.11,0.80,0.016),M['amber'] if i%2==0 else M['black'],floors,0.006,rot=(0,0,math.radians(12)))
    # The complete control deck tilts around a real hinge line instead of each
    # panel rotating around an arbitrary mesh origin.
    console_rotating = [o for o in controls.objects if o.name.startswith('SHIP_Console_') and not any(
        token in o.name for token in ('Base', 'Support', 'SideHousing'))]
    console_pivot = rotation_pivot('PIVOT_SHIP_Console',(3.7,-2.28,0.78),controls,'LOCAL_X',console_rotating)
    console_pivot['rotation_limit_deg'] = (-12.0, 28.0)
    console_pivot['default_angle_deg'] = 8.0
    for obj in c.all_objects:
        if obj.type=='MESH': obj['snap_grid_m']=0.25
    return c


def build_ship_interior_props(root):
    c=coll('ENV_ShipInteriorProps',root)
    storage=coll('SHIPPROP_Storage',c); utility=coll('SHIPPROP_Utility',c)
    crew=coll('SHIPPROP_Crew',c); maintenance=coll('SHIPPROP_Maintenance',c)

    # Reinforced cargo crate with readable corners and latches.
    x,y=20.0,-2.0
    cube('SHIPPROP_CargoCrate_Body',(x,y,0.48),(0.68,0.46,0.40),M['armor'],storage,0.08)
    cube('SHIPPROP_CargoCrate_Lid',(x,y-0.01,0.91),(0.72,0.49,0.08),M['wall'],storage,0.04)
    for sx in [-1,1]:
        for sy in [-1,1]:
            cube(f'SHIPPROP_CargoCrate_Corner_{sx}_{sy}',(x+sx*0.60,y+sy*0.39,0.50),(0.09,0.08,0.38),M['steel'],storage,0.025)
    for sx in [-1,1]:
        cube(f'SHIPPROP_CargoCrate_Latch_{sx}',(x+sx*0.26,y-0.475,0.76),(0.09,0.025,0.12),M['amber'],storage,0.015)
    cube('SHIPPROP_CargoCrate_Label',(x,y-0.475,0.42),(0.22,0.018,0.10),M['cyan'],storage,0.008)

    # Two-door crew locker.
    x=22.3
    cube('SHIPPROP_Locker_Housing',(x,y,1.05),(0.65,0.34,1.02),M['wall'],storage,0.07)
    for sx in [-1,1]:
        cube(f'SHIPPROP_Locker_Door_{sx}',(x+sx*0.31,y-0.365,1.05),(0.29,0.035,0.92),M['armor'],storage,0.035)
        cube(f'SHIPPROP_Locker_Handle_{sx}',(x+sx*0.12,y-0.414,1.02),(0.025,0.018,0.18),M['steel'],storage,0.008)
        for iz in range(4):
            cube(f'SHIPPROP_Locker_Vent_{sx}_{iz}',(x+sx*0.31,y-0.407,1.58+iz*0.075),(0.16,0.012,0.018),M['black'],storage,0.004)
    cube('SHIPPROP_Locker_Status',(x,y-0.414,1.90),(0.055,0.012,0.035),M['cyan'],storage,0.006)

    # Maintenance workbench with drawers and diagnostic screen.
    x=24.9
    cube('SHIPPROP_Workbench_Top',(x,y,0.92),(0.95,0.48,0.09),M['steel'],maintenance,0.04)
    for sx in [-1,1]:
        cube(f'SHIPPROP_Workbench_Leg_{sx}',(x+sx*0.78,y+0.24,0.45),(0.09,0.12,0.45),M['wall'],maintenance,0.025)
        cube(f'SHIPPROP_Workbench_LegFront_{sx}',(x+sx*0.78,y-0.24,0.45),(0.09,0.12,0.45),M['wall'],maintenance,0.025)
    cube('SHIPPROP_Workbench_DrawerBank',(x+0.53,y-0.08,0.56),(0.30,0.34,0.28),M['armor'],maintenance,0.04)
    for iz in range(3):
        cube(f'SHIPPROP_Workbench_Drawer_{iz}',(x+0.53,y-0.43,0.40+iz*0.18),(0.25,0.025,0.065),M['trim'],maintenance,0.01)
    cube('SHIPPROP_Workbench_ScreenStand',(x-0.42,y+0.10,1.18),(0.045,0.06,0.27),M['steel'],maintenance,0.015)
    cube('SHIPPROP_Workbench_DiagnosticScreen',(x-0.42,y-0.02,1.43),(0.35,0.055,0.24),M['cyan'],maintenance,0.035,rot=(math.radians(8),0,0))
    for ix in range(5):
        cyl(f'SHIPPROP_Workbench_ToolSocket_{ix}',(x-0.45+ix*0.18,y-0.49,0.99),0.028,0.022,M['amber'] if ix==2 else M['black'],maintenance,rot=(math.radians(90),0,0),vertices=8)

    # Stacked crew bunk with privacy frame and reading lights.
    x=27.6
    for level,z in enumerate([0.48,1.38]):
        cube(f'SHIPPROP_Bunk_Frame_{level}',(x,y,z),(1.02,0.46,0.10),M['wall'],crew,0.05)
        cube(f'SHIPPROP_Bunk_Mattress_{level}',(x,y-0.01,z+0.16),(0.92,0.40,0.10),M['cloth'],crew,0.06)
        cube(f'SHIPPROP_Bunk_Pillow_{level}',(x+0.70,y-0.02,z+0.28),(0.20,0.32,0.08),M['medical'],crew,0.05)
        cube(f'SHIPPROP_Bunk_Light_{level}',(x-0.78,y-0.44,z+0.42),(0.13,0.025,0.045),M['amber'],crew,0.012)
    for sx in [-1,1]:
        cube(f'SHIPPROP_Bunk_Post_{sx}',(x+sx*0.94,y+0.38,0.98),(0.07,0.07,0.98),M['steel'],crew,0.02)

    # Galley dispenser and fold-out meal tray.
    x=30.3
    cube('SHIPPROP_Galley_Housing',(x,y,1.04),(0.72,0.38,1.02),M['medical'],crew,0.07)
    cube('SHIPPROP_Galley_Display',(x,y-0.405,1.56),(0.42,0.035,0.23),M['cyan'],crew,0.025)
    cube('SHIPPROP_Galley_DispenseBay',(x,y-0.43,0.92),(0.43,0.08,0.28),M['black'],crew,0.025)
    cube('SHIPPROP_Galley_Tray',(x,y-0.73,0.70),(0.54,0.34,0.055),M['steel'],crew,0.035,rot=(math.radians(-4),0,0))
    for ix in [-0.22,0,0.22]:
        cyl(f'SHIPPROP_Galley_Button_{ix}',(x+ix,y-0.447,1.28),0.035,0.018,M['amber'] if ix==0 else M['cyan'],crew,rot=(math.radians(90),0,0),vertices=8)

    # Air scrubber / life support tower.
    x,y=20.0,-5.0
    cube('SHIPPROP_AirScrubber_Base',(x,y,0.18),(0.72,0.50,0.18),M['wall'],utility,0.06)
    cyl('SHIPPROP_AirScrubber_Core',(x,y,1.02),0.43,1.55,M['medical'],utility,vertices=14)
    for z in [0.38,0.88,1.38,1.72]:
        cyl(f'SHIPPROP_AirScrubber_Band_{z}',(x,y,z),0.47,0.075,M['armor2'],utility,vertices=14)
    for sx in [-1,1]:
        cyl(f'SHIPPROP_AirScrubber_Filter_{sx}',(x+sx*0.53,y,0.88),0.18,0.92,M['black'],utility,vertices=10)
        beam_between(f'SHIPPROP_AirScrubber_Pipe_{sx}',(x+sx*0.48,y,1.32),(x+sx*0.72,y,1.72),0.045,M['cyan'],utility,vertices=8)
    cube('SHIPPROP_AirScrubber_Meter',(x,y-0.445,1.08),(0.22,0.035,0.18),M['cyan'],utility,0.025)

    # Wall vent with fan hub and protective grille.
    x=22.6
    cube('SHIPPROP_Vent_Housing',(x,y,1.02),(0.78,0.16,0.78),M['wall'],utility,0.06)
    cyl('SHIPPROP_Vent_FanHub',(x,y-0.19,1.02),0.15,0.12,M['steel'],utility,rot=(math.radians(90),0,0),vertices=12)
    for i in range(8):
        a=math.radians(i*45)
        cube(f'SHIPPROP_Vent_FanBlade_{i}',(x+math.cos(a)*0.28,y-0.235,1.02+math.sin(a)*0.28),(0.23,0.035,0.055),M['armor'],utility,0.015,rot=(0,a,0))
    for i in range(6):
        cube(f'SHIPPROP_Vent_Grille_{i}',(x,y-0.285,0.52+i*0.20),(0.66,0.018,0.025),M['steel'],utility,0.006)

    # Modular exposed pipe rack.
    x=25.2
    cube('SHIPPROP_PipeRack_Backplate',(x,y,1.03),(0.95,0.12,1.00),M['wall'],maintenance,0.05)
    pipe_colors=[M['medical'],M['armor2'],M['cyan']]
    for i,px in enumerate([-0.55,0,0.55]):
        cyl(f'SHIPPROP_PipeRack_Vertical_{i}',(x+px,y-0.20,1.02),0.075,1.62,pipe_colors[i],maintenance,vertices=10)
        cyl(f'SHIPPROP_PipeRack_Valve_{i}',(x+px,y-0.30,1.20),0.15,0.055,M['amber'],maintenance,rot=(math.radians(90),0,0),vertices=10)
    for z in [0.38,1.68]:
        beam_between(f'SHIPPROP_PipeRack_Header_{z}',(x-0.72,y-0.20,z),(x+0.72,y-0.20,z),0.065,M['steel'],maintenance,vertices=10)

    # Emergency station: extinguisher, oxygen mask and alarm.
    x=27.7
    cube('SHIPPROP_Emergency_Backplate',(x,y,1.02),(0.72,0.12,1.00),M['wall'],utility,0.05)
    cyl('SHIPPROP_Extinguisher_Bottle',(x-0.25,y-0.25,0.86),0.16,0.92,M['red'],utility,vertices=12)
    cyl('SHIPPROP_Extinguisher_Nozzle',(x-0.25,y-0.27,1.39),0.07,0.20,M['black'],utility,vertices=10)
    beam_between('SHIPPROP_Extinguisher_Hose',(x-0.10,y-0.25,1.22),(x+0.30,y-0.27,0.72),0.026,M['black'],utility,vertices=8)
    sphere('SHIPPROP_Emergency_Mask',(x+0.30,y-0.27,1.08),(0.20,0.07,0.24),M['medical'],utility,segments=10,rings=5)
    cube('SHIPPROP_Emergency_Alarm',(x+0.32,y-0.27,1.67),(0.18,0.05,0.12),M['red'],utility,0.025)

    # Open storage shelf with modular supply bins.
    x=30.3
    for sx in [-1,1]:
        cube(f'SHIPPROP_Shelf_Post_{sx}',(x+sx*0.74,y,1.02),(0.06,0.34,1.00),M['steel'],storage,0.018)
    for level,z in enumerate([0.22,0.72,1.22,1.72]):
        cube(f'SHIPPROP_Shelf_Beam_{level}',(x,y,z),(0.80,0.36,0.055),M['steel'],storage,0.018)
        if level<3:
            for ix in [-0.42,0,0.42]:
                cube(f'SHIPPROP_SupplyBin_{level}_{ix}',(x+ix,y-0.02,z+0.23),(0.18,0.28,0.17),M['armor2'] if level==1 else M['armor'],storage,0.035)
                cube(f'SHIPPROP_SupplyBinLabel_{level}_{ix}',(x+ix,y-0.31,z+0.24),(0.08,0.012,0.045),M['cyan'],storage,0.006)

    # Portable cable reel and ceiling light fixture.
    x=32.6
    cyl('SHIPPROP_CableReel_Core',(x,y,0.46),0.24,0.48,M['black'],maintenance,rot=(0,math.radians(90),0),vertices=12)
    for sx in [-1,1]:
        cyl(f'SHIPPROP_CableReel_Flange_{sx}',(x+sx*0.28,y,0.46),0.42,0.08,M['armor2'],maintenance,rot=(0,math.radians(90),0),vertices=12)
    beam_between('SHIPPROP_CableReel_Handle',(x-0.34,y,0.78),(x+0.34,y,0.78),0.045,M['steel'],maintenance,vertices=8)
    cube('SHIPPROP_CeilingLight_Housing',(x,y,1.58),(0.72,0.34,0.10),M['wall'],utility,0.04)
    cube('SHIPPROP_CeilingLight_Diffuser',(x,y-0.02,1.45),(0.58,0.27,0.055),M['cyan'],utility,0.03)
    for obj in c.all_objects:
        if obj.type=='MESH':
            obj['snap_grid_m']=0.25
            obj['asset_family']='ship_interior_prop'
            obj['collision_hint']='box_or_convex_hull'
    return c


def build_navigation_data_props(root):
    c=coll('ENV_NavigationDataProps',root)
    nav=coll('NAV_NavigationCore',c); docs=coll('EDOC_ElectronicDocuments',c)
    x,y=35.0,-2.0
    # Navigation core: pedestal, service housings, gyroscopic rings and stellar core.
    cyl('NAV_Core_Base',(x,y,0.18),1.18,0.34,M['wall'],nav,vertices=16)
    cyl('NAV_Core_DeckRing',(x,y,0.40),0.98,0.16,M['steel'],nav,vertices=16)
    cyl('NAV_Core_ServiceDrum',(x,y,0.68),0.78,0.44,M['armor'],nav,vertices=16)
    for i,a in enumerate(range(0,360,60)):
        rad=math.radians(a); px=x+math.cos(rad)*0.84; py=y+math.sin(rad)*0.84
        cube(f'NAV_Core_ServicePod_{i}',(px,py,0.60),(0.24,0.20,0.25),M['armor2'] if i%2 else M['wall'],nav,0.045,rot=(0,0,rad))
        cube(f'NAV_Core_Status_{i}',(px-math.sin(rad)*0.21,py+math.cos(rad)*0.21,0.66),(0.08,0.015,0.035),M['amber'] if i%3==0 else M['cyan'],nav,0.006,rot=(0,0,rad))
    stellar=sphere('NAV_Core_StellarSphere',(x,y,1.55),(0.48,0.48,0.48),M['cyan'],nav,segments=16,rings=8)
    outer=torus('NAV_Core_GimbalOuter',(x,y,1.55),0.84,0.075,M['armor'],nav,rot=(math.radians(90),0,0),major_segments=20)
    middle=torus('NAV_Core_GimbalMiddle',(x,y,1.55),0.66,0.055,M['steel'],nav,rot=(0,math.radians(90),0),major_segments=20)
    inner=torus('NAV_Core_GimbalInner',(x,y,1.55),0.54,0.035,M['amber'],nav,rot=(math.radians(58),math.radians(22),math.radians(18)),major_segments=20)
    # Nested, concentric gimbal pivots. Each ring now rotates about the stellar
    # sphere rather than its mesh bounds or the world origin.
    p_outer=rotation_pivot('PIVOT_NAV_GimbalOuter',(x,y,1.55),nav,'LOCAL_Z',[outer])
    p_middle=rotation_pivot('PIVOT_NAV_GimbalMiddle',(x,y,1.55),nav,'LOCAL_Y',[middle])
    p_inner=rotation_pivot('PIVOT_NAV_GimbalInner',(x,y,1.55),nav,'LOCAL_X',[inner,stellar])
    middle_world=p_middle.matrix_world.copy(); p_middle.parent=p_outer; p_middle.matrix_parent_inverse=Matrix.Identity(4); p_middle.matrix_basis=p_outer.matrix_world.inverted() @ middle_world
    inner_world=p_inner.matrix_world.copy(); p_inner.parent=p_middle; p_inner.matrix_parent_inverse=Matrix.Identity(4); p_inner.matrix_basis=p_middle.matrix_world.inverted() @ inner_world
    add_loop_rotation(p_outer,'NAV_Core_GimbalOuter_Spin',2,120)
    add_loop_rotation(p_middle,'NAV_Core_GimbalMiddle_Spin',1,90)
    add_loop_rotation(p_inner,'NAV_Core_GimbalInner_Spin',0,64)
    for sx in [-1,1]:
        beam_between(f'NAV_Core_Arch_{sx}',(x+sx*0.78,y,0.72),(x+sx*0.86,y,1.75),0.09,M['armor'],nav,vertices=10)
        sphere(f'NAV_Core_Bearing_{sx}',(x+sx*0.85,y,1.55),(0.16,0.16,0.16),M['steel'],nav,segments=10,rings=5)
        beam_between(f'NAV_Core_Coolant_{sx}',(x+sx*0.58,y-0.55,0.40),(x+sx*0.78,y-0.25,0.92),0.045,M['cyan'],nav,vertices=8)
    for i in range(3):
        cyl(f'NAV_Core_DataCylinder_{i}',(x-0.22+i*0.22,y-0.73,0.58),0.075,0.34,M['cyan'],nav,vertices=10)
        torus(f'NAV_Core_DataCylinderRing_{i}',(x-0.22+i*0.22,y-0.73,0.58),0.080,0.012,M['steel'],nav,major_segments=10,minor_segments=4)
    for obj in nav.all_objects:
        if obj.type=='MESH': obj['asset_family']='navigation_core'; obj['snap_grid_m']=0.25

    # Electronic document family. All displays face -Y and use abstract emissive panels.
    y=-5.0
    doc_specs=[('RuggedSlate',33.0,0.62,0.42),('MissionDossier',34.6,0.88,0.43),('HoloClipboard',36.5,0.58,0.46),('DataWafer',38.0,0.36,0.30),('DamagedLog',39.2,0.58,0.45),('MedicalRecord',40.7,0.52,0.58)]
    for name,dx,w,h in doc_specs:
        cube(f'EDOC_{name}_Frame',(dx,y,0.82),(w,0.07,h),M['armor'],docs,0.055)
        cube(f'EDOC_{name}_Screen',(dx,y-0.078,0.84),(w*0.80,0.018,h*0.72),M['cyan'],docs,0.018)
        for sx in [-1,1]:
            cube(f'EDOC_{name}_Grip_{sx}',(dx+sx*w*0.88,y,0.82),(w*0.10,0.11,h*0.70),M['black'],docs,0.025)
        cube(f'EDOC_{name}_Status',(dx+w*0.68,y-0.103,0.82+h*0.70),(w*0.12,0.012,h*0.06),M['amber'] if name!='DamagedLog' else M['red'],docs,0.005)
    # Folded dossier hinge and transparent projection layer.
    beam_between('EDOC_MissionDossier_Hinge',(34.6,-5.09,0.46),(34.6,-5.09,1.18),0.035,M['steel'],docs,vertices=8)
    cube('EDOC_HoloClipboard_Projector',(36.5,y,0.32),(0.26,0.12,0.10),M['steel'],docs,0.03)
    cube('EDOC_HoloClipboard_Glass',(36.5,y-0.035,1.30),(0.44,0.018,0.18),M['cyan'],docs,0.018)
    # Cylindrical memory canister and identity chip.
    cyl('EDOC_MemoryCanister_Body',(42.1,y,0.78),0.22,1.02,M['armor'],docs,vertices=12)
    cyl('EDOC_MemoryCanister_Core',(42.1,y-0.02,0.78),0.14,0.78,M['cyan'],docs,vertices=12)
    for z in [0.31,1.25]: cyl(f'EDOC_MemoryCanister_Cap_{z}',(42.1,y,z),0.25,0.12,M['steel'],docs,vertices=12)
    cube('EDOC_IdentityChip_Frame',(43.0,y,0.72),(0.30,0.055,0.22),M['armor2'],docs,0.035)
    cube('EDOC_IdentityChip_Display',(43.0,y-0.064,0.74),(0.18,0.012,0.11),M['cyan'],docs,0.012)
    for i in range(5): cube(f'EDOC_IdentityChip_Contact_{i}',(42.82+i*0.09,y+0.065,0.55),(0.025,0.012,0.05),M['brass'],docs,0.004)
    for obj in docs.all_objects:
        if obj.type=='MESH': obj['asset_family']='electronic_document'; obj['pickup_scale']='handheld'; obj['forward_axis']='-Y'
    return c


def build_additional_ship_props(root):
    c=coll('ENV_AdditionalShipProps',root)
    nav=coll('ADDPROP_NavigationComms',c); maintain=coll('ADDPROP_Maintenance',c)
    science=coll('ADDPROP_ScienceSurvival',c); security=coll('ADDPROP_Security',c)
    # Holographic star-chart table.
    x,y=34.0,-8.0
    cyl('ADDPROP_StarChart_Base',(x,y,0.28),0.90,0.40,M['wall'],nav,vertices=14)
    cyl('ADDPROP_StarChart_Table',(x,y,0.78),1.05,0.16,M['armor'],nav,vertices=16)
    torus('ADDPROP_StarChart_Rim',(x,y,0.90),0.82,0.045,M['cyan'],nav,major_segments=20)
    sphere('ADDPROP_StarChart_Hologram',(x,y,1.20),(0.48,0.48,0.18),M['cyan'],nav,segments=14,rings=6)
    # Communications relay dish and intercom.
    x=37.0
    cyl('ADDPROP_CommRelay_Base',(x,y,0.28),0.55,0.42,M['wall'],nav,vertices=12)
    beam_between('ADDPROP_CommRelay_Mast',(x,y,0.40),(x,y,1.48),0.10,M['steel'],nav,vertices=10)
    torus('ADDPROP_CommRelay_DishRim',(x,y-0.12,1.55),0.50,0.065,M['armor'],nav,rot=(math.radians(70),0,0),major_segments=16)
    sphere('ADDPROP_CommRelay_Dish',(x,y-0.10,1.52),(0.43,0.12,0.43),M['medical'],nav,segments=12,rings=6)
    beam_between('ADDPROP_CommRelay_Antenna',(x,y-0.40,1.50),(x,y-0.72,1.56),0.035,M['amber'],nav,vertices=8)
    cube('ADDPROP_WallIntercom_Housing',(38.5,y,1.05),(0.38,0.16,0.55),M['wall'],nav,0.05)
    cube('ADDPROP_WallIntercom_Screen',(38.5,y-0.175,1.25),(0.24,0.018,0.15),M['cyan'],nav,0.015)
    for i in range(5): cube(f'ADDPROP_WallIntercom_Grille_{i}',(38.5,y-0.177,0.78+i*0.07),(0.22,0.012,0.016),M['black'],nav,0.004)
    # Drone repair cradle and compact drone.
    x=40.5
    cyl('ADDPROP_DroneCradle_Platform',(x,y,0.24),0.95,0.32,M['wall'],maintain,vertices=14)
    for sx in [-1,1]:
        beam_between(f'ADDPROP_DroneCradle_Arm_{sx}',(x+sx*0.72,y,0.32),(x+sx*0.72,y,1.55),0.085,M['armor'],maintain,vertices=10)
        beam_between(f'ADDPROP_DroneCradle_ToolArm_{sx}',(x+sx*0.70,y,1.45),(x+sx*0.35,y-0.12,0.92),0.045,M['steel'],maintain,vertices=8)
    sphere('ADDPROP_MaintenanceDrone_Body',(x,y,0.85),(0.42,0.30,0.25),M['armor'],maintain,segments=10,rings=5)
    sphere('ADDPROP_MaintenanceDrone_Eye',(x,y-0.31,0.88),(0.12,0.045,0.09),M['cyan'],maintain,segments=8,rings=4)
    for sx in [-1,1]: beam_between(f'ADDPROP_MaintenanceDrone_Leg_{sx}',(x+sx*0.24,y,0.72),(x+sx*0.48,y-0.08,0.42),0.045,M['steel'],maintain,vertices=8)
    # Tool cart and fabrication printer.
    x=43.2
    cube('ADDPROP_ToolCart_Body',(x,y,0.65),(0.72,0.42,0.62),M['armor'],maintain,0.07)
    for z in [0.35,0.65,0.95]: cube(f'ADDPROP_ToolCart_Drawer_{z}',(x,y-0.445,z),(0.58,0.025,0.10),M['trim'],maintain,0.012)
    for sx in [-1,1]:
        for sy in [-1,1]: cyl(f'ADDPROP_ToolCart_Wheel_{sx}_{sy}',(x+sx*0.56,y+sy*0.30,0.12),0.12,0.09,M['black'],maintain,rot=(0,math.radians(90),0),vertices=10)
    x=45.5
    cube('ADDPROP_Fabricator_Housing',(x,y,1.02),(0.74,0.48,1.00),M['wall'],maintain,0.08)
    cube('ADDPROP_Fabricator_Chamber',(x,y-0.50,1.08),(0.48,0.08,0.45),M['black'],maintain,0.04)
    cube('ADDPROP_Fabricator_Field',(x,y-0.59,1.08),(0.38,0.018,0.34),M['cyan'],maintain,0.025)
    cube('ADDPROP_Fabricator_Tray',(x,y-0.72,0.56),(0.50,0.30,0.055),M['steel'],maintain,0.025)

    # Second row: science, survival and security assets.
    y=-11.0; x=34.0
    cyl('ADDPROP_Specimen_Base',(x,y,0.20),0.58,0.32,M['wall'],science,vertices=14)
    cyl('ADDPROP_Specimen_Glass',(x,y,1.04),0.42,1.48,M['cyan'],science,vertices=16)
    for z in [0.30,1.78]: cyl(f'ADDPROP_Specimen_Cap_{z}',(x,y,z),0.52,0.18,M['armor'],science,vertices=14)
    for sx in [-1,1]: beam_between(f'ADDPROP_Specimen_Pipe_{sx}',(x+sx*0.36,y,0.45),(x+sx*0.55,y,0.20),0.045,M['medical'],science,vertices=8)
    x=36.5
    cube('ADDPROP_WasteRecycler_Body',(x,y,0.88),(0.72,0.48,0.86),M['wall'],science,0.08)
    cube('ADDPROP_WasteRecycler_Hatch',(x,y-0.50,1.15),(0.48,0.045,0.30),M['armor2'],science,0.035)
    torus('ADDPROP_WasteRecycler_Intake',(x,y-0.56,0.62),0.22,0.055,M['amber'],science,rot=(math.radians(90),0,0),major_segments=12)
    x=39.0
    cube('ADDPROP_BatteryRack_Frame',(x,y,1.02),(0.82,0.36,1.00),M['steel'],science,0.045)
    for row,z in enumerate([0.42,0.98,1.54]):
        for col,sx in enumerate([-0.42,0.42]):
            cube(f'ADDPROP_BatteryModule_{row}_{col}',(x+sx,y-0.38,z),(0.30,0.12,0.22),M['armor'],science,0.035)
            cube(f'ADDPROP_BatteryStatus_{row}_{col}',(x+sx,y-0.51,z),(0.12,0.012,0.035),M['cyan'] if row<2 else M['amber'],science,0.005)
    x=41.6
    cube('ADDPROP_DeconArch_Top',(x,y,2.05),(0.95,0.32,0.14),M['armor'],science,0.06)
    for sx in [-1,1]:
        cube(f'ADDPROP_DeconArch_Post_{sx}',(x+sx*0.82,y,1.08),(0.14,0.32,0.95),M['wall'],science,0.05)
        for z in [0.60,1.15,1.70]: sphere(f'ADDPROP_DeconNozzle_{sx}_{z}',(x+sx*0.68,y-0.34,z),(0.055,0.07,0.055),M['cyan'],science,segments=8,rings=4)
    cube('ADDPROP_DeconArch_Floor',(x,y,0.10),(0.86,0.52,0.10),M['steel'],science,0.035)
    # Security camera, beacon, suit rack, salvage scanner and emergency terminal.
    x=44.0
    cube('ADDPROP_SecurityCamera_Mount',(x,y+0.18,1.60),(0.22,0.16,0.20),M['wall'],security,0.04)
    sphere('ADDPROP_SecurityCamera_Body',(x,y-0.05,1.38),(0.30,0.28,0.24),M['armor'],security,segments=10,rings=5)
    sphere('ADDPROP_SecurityCamera_Lens',(x,y-0.31,1.38),(0.12,0.045,0.12),M['red'],security,segments=8,rings=4)
    cyl('ADDPROP_WarningBeacon_Base',(45.0,y,0.30),0.28,0.22,M['wall'],security,vertices=12)
    cyl('ADDPROP_WarningBeacon_Light',(45.0,y,0.65),0.21,0.48,M['red'],security,vertices=12)
    torus('ADDPROP_WarningBeacon_Cage',(45.0,y,0.65),0.25,0.025,M['steel'],security,rot=(math.radians(90),0,0),major_segments=12)
    x=47.0
    cube('ADDPROP_SuitRack_Frame',(x,y,1.08),(0.90,0.30,1.05),M['wall'],science,0.06)
    for sx in [-1,1]:
        sphere(f'ADDPROP_SuitRack_Helmet_{sx}',(x+sx*0.38,y-0.34,1.48),(0.24,0.16,0.24),M['medical'],science,segments=10,rings=5)
        cube(f'ADDPROP_SuitRack_Torso_{sx}',(x+sx*0.38,y-0.30,0.88),(0.26,0.14,0.42),M['medical'],science,0.06)
    x=49.5
    cube('ADDPROP_EmergencyNav_Base',(x,y,0.78),(0.72,0.42,0.74),M['wall'],nav,0.07)
    cube('ADDPROP_EmergencyNav_Screen',(x,y-0.45,1.12),(0.48,0.045,0.34),M['cyan'],nav,0.03,rot=(math.radians(8),0,0))
    for i in range(5): cube(f'ADDPROP_EmergencyNav_Key_{i}',(x-0.32+i*0.16,y-0.48,0.55),(0.05,0.018,0.04),M['amber'] if i==2 else M['steel'],nav,0.006)
    # Handheld salvage scanner positioned beside terminal.
    cube('ADDPROP_SalvageScanner_Body',(51.0,y,0.92),(0.24,0.12,0.36),M['armor'],maintain,0.045)
    cube('ADDPROP_SalvageScanner_Display',(51.0,y-0.13,1.02),(0.16,0.018,0.16),M['cyan'],maintain,0.012)
    cube('ADDPROP_SalvageScanner_Grip',(51.0,y,0.50),(0.10,0.10,0.18),M['black'],maintain,0.025,rot=(math.radians(-12),0,0))
    for obj in c.all_objects:
        if obj.type=='MESH': obj['asset_family']='additional_ship_prop'; obj['snap_grid_m']=0.25; obj['collision_hint']='box_or_convex_hull'
    return c


def build_tutorial_level1_replacements(root):
    c=coll('REPL_TutorialLevel1',root); tutorial=coll('REPL_Tutorial',c); level1=coll('REPL_Level1',c)
    # Medical terminal: freestanding and wall-mounted variants.
    x,y=55.0,-2.0
    cube('REPL_MedTerminal_Base',(x,y,0.18),(0.62,0.44,0.18),M['wall'],tutorial,0.07)
    cube('REPL_MedTerminal_Pedestal',(x,y,0.82),(0.46,0.34,0.56),M['medical'],tutorial,0.08)
    beam_between('REPL_MedTerminal_ScreenArm',(x,y,1.12),(x,y-0.22,1.55),0.085,M['steel'],tutorial,vertices=10)
    cube('REPL_MedTerminal_Screen',(x,y-0.34,1.66),(0.58,0.07,0.36),M['armor'],tutorial,0.055,rot=(math.radians(8),0,0))
    cube('REPL_MedTerminal_Display',(x,y-0.414,1.68),(0.46,0.018,0.26),M['cyan'],tutorial,0.022,rot=(math.radians(8),0,0))
    cyl('REPL_MedTerminal_HoloProjector',(x,y-0.36,1.08),0.16,0.08,M['steel'],tutorial,vertices=12)
    sphere('REPL_MedTerminal_Hologram',(x,y-0.36,1.27),(0.18,0.18,0.30),M['cyan'],tutorial,segments=10,rings=5)
    cube('REPL_MedTerminal_DataSlot',(x+0.28,y-0.37,0.82),(0.12,0.035,0.09),M['amber'],tutorial,0.012)
    for sx in [-1,1]: beam_between(f'REPL_MedTerminal_Cable_{sx}',(x+sx*0.24,y+0.18,0.42),(x+sx*0.38,y+0.12,0.06),0.028,M['black'],tutorial,vertices=8)
    x=57.0
    cube('REPL_MedTerminalWall_Back',(x,y,1.05),(0.55,0.18,0.70),M['wall'],tutorial,0.06)
    cube('REPL_MedTerminalWall_Screen',(x,y-0.20,1.28),(0.40,0.035,0.25),M['cyan'],tutorial,0.025)
    sphere('REPL_MedTerminalWall_Scanner',(x-0.30,y-0.22,0.86),(0.10,0.05,0.10),M['cyan'],tutorial,segments=8,rings=4)
    # Standalone weapon-arm rig compatible with the humanoid arm proportions.
    armc=coll('REPL_WeaponArms',tutorial)
    bones=[('root',(0,0,1.15),(0,0,1.30),None),('upper_arm.L',(0,0,1.30),(0.34,-0.05,1.18),'root'),('lower_arm.L',(0.34,-0.05,1.18),(0.58,-0.24,1.08),'upper_arm.L'),('hand.L',(0.58,-0.24,1.08),(0.72,-0.34,1.03),'lower_arm.L'),('upper_arm.R',(0,0,1.30),(-0.34,-0.05,1.18),'root'),('lower_arm.R',(-0.34,-0.05,1.18),(-0.58,-0.24,1.08),'upper_arm.R'),('hand.R',(-0.58,-0.24,1.08),(-0.72,-0.34,1.03),'lower_arm.R')]
    rig=make_armature('RIG_WeaponArms_Standard',bones,armc,x=59.0); rig.location.y=-2.0
    for side,sx in [('L',1),('R',-1)]:
        pieces=[(beam_between(f'REPL_Arm_Upper_{side}',(0,0,1.30),(0.34*sx,-0.05,1.18),0.095,M['cloth'],armc,vertices=8),f'upper_arm.{side}'),(sphere(f'REPL_Arm_Elbow_{side}',(0.36*sx,-0.07,1.17),(0.11,0.10,0.10),M['armor'],armc,segments=8,rings=4),f'lower_arm.{side}'),(beam_between(f'REPL_Arm_Forearm_{side}',(0.36*sx,-0.08,1.16),(0.60*sx,-0.25,1.07),0.085,M['armor2'],armc,vertices=8),f'lower_arm.{side}'),(cube(f'REPL_Arm_Hand_{side}',(0.67*sx,-0.30,1.04),(0.09,0.12,0.065),M['black'],armc,0.025),f'hand.{side}')]
        for obj,bone in pieces: bind_rigid(obj,rig,bone)
    cube('REPL_Arm_TestWeapon',(0,-0.62,1.12),(0.54,0.18,0.10),M['armor'],armc,0.04); bind_rigid(bpy.context.object if bpy.context.object and bpy.context.object.name=='REPL_Arm_TestWeapon' else armc.objects.get('REPL_Arm_TestWeapon'),rig,'hand.R')

    # Auxiliary engine with physical armor bands and independent impeller.
    x,y=62.0,-2.0
    cyl('REPL_AuxEngine_Core',(x,y,0.90),0.58,1.65,M['armor'],level1,rot=(0,math.radians(90),0),vertices=16)
    cyl('REPL_AuxEngine_Emitter',(x-0.82,y,0.90),0.40,0.30,M['cyan'],level1,rot=(0,math.radians(90),0),vertices=14)
    for i,ox in enumerate([-0.62,-0.20,0.22,0.64]): torus(f'REPL_AuxEngine_Band_{i}',(x+ox,y,0.90),0.62,0.085,M['steel'],level1,rot=(0,math.radians(90),0),major_segments=16)
    for sy in [-1,1]: beam_between(f'REPL_AuxEngine_Pipe_{sy}',(x-0.55,y+sy*0.50,0.62),(x+0.52,y+sy*0.50,0.62),0.045,M['cyan'],level1,vertices=8)
    impeller=coll('REPL_AuxEngine_Impeller',level1)
    rotor_center=(x+1.02,y,0.90)
    rotor_parts=[]
    rotor_parts.append(cyl('REPL_AuxEngine_ImpellerHub',rotor_center,0.18,0.28,M['steel'],impeller,rot=(0,math.radians(90),0),vertices=12))
    for i in range(10):
        a=math.radians(i*36)
        rotor_parts.append(cube(f'REPL_AuxEngine_Blade_{i}',(rotor_center[0],y+math.cos(a)*0.34,0.90+math.sin(a)*0.34),(0.045,0.27,0.075),M['armor2'],impeller,0.02,rot=(a,0,0)))
    rotor_pivot=rotation_pivot('PIVOT_REPL_AuxEngine_Impeller',rotor_center,impeller,'LOCAL_X',rotor_parts)
    rotor_pivot['rotation_direction']='clockwise_viewed_from_positive_x'
    add_loop_rotation(rotor_pivot,'REPL_AuxEngine_Impeller_Spin',0,36)
    # Magazine, pickup-effect geometry and document states.
    x=65.0
    extruded_outline('REPL_Magazine_Body',[(-0.24,-0.42),(0.20,-0.38),(0.30,0.32),(-0.18,0.42)],0.30,1.10,(x,y,0),M['armor'],level1)
    cube('REPL_Magazine_Window',(x,y-0.43,0.72),(0.12,0.025,0.27),M['amber'],level1,0.015)
    for i in range(5): cyl(f'REPL_Magazine_Round_{i}',(x,y-0.46,0.52+i*0.10),0.025,0.14,M['brass'],level1,rot=(0,math.radians(90),0),vertices=8)
    effect=coll('REPL_MagazinePickupEffect',level1)
    for i,z in enumerate([0.08,0.38,0.76]): torus(f'REPL_MagPickup_Ring_{i}',(66.1,y,z),0.36-i*0.06,0.025,M['cyan'],effect,major_segments=14)
    for i,a in enumerate(range(0,360,60)):
        rad=math.radians(a); cone(f'REPL_MagPickup_Fin_{i}',(66.1+math.cos(rad)*0.28,y+math.sin(rad)*0.28,0.52),0.045,0.005,0.65,M['cyan'],effect,rot=(0,0,rad),vertices=5)
    for state,dx,screen in [('Unread',67.5,M['amber']),('Read',69.0,M['cyan'])]:
        cube(f'REPL_StoryDocument_{state}_Frame',(dx,y,0.78),(0.56,0.08,0.42),M['armor'],level1,0.055)
        cube(f'REPL_StoryDocument_{state}_Screen',(dx,y-0.09,0.80),(0.44,0.018,0.30),screen,level1,0.025)
        cube(f'REPL_StoryDocument_{state}_Latch',(dx,y-0.12,0.42),(0.15,0.03,0.08),M['steel'],level1,0.015)
    for obj in c.all_objects:
        if obj.type=='MESH': obj['replacement_asset']=True; obj['forward_axis']='-Y'
    return c


def add_ship_engines(collection,x,y,z,spacing,material=None):
    material=material or M['armor']
    for sx in [-1,1]:
        cyl(f'{collection.name}_Engine_{sx}_{x}',(x+sx*spacing,y,z),0.22,0.52,material,collection,rot=(math.radians(90),0,0),vertices=10)
        cyl(f'{collection.name}_Glow_{sx}_{x}',(x+sx*spacing,y+0.28,z),0.14,0.06,M['cyan'],collection,rot=(math.radians(90),0,0),vertices=10)


def build_space_travel_replacements(root):
    c=coll('REPL_SpaceTravel',root); ships=coll('REPL_Ships',c); station=coll('REPL_Station',c); debris=coll('REPL_Debris',c)
    # Player shuttle: long pressure hull, glazed flight deck, aerodynamic lifting
    # surfaces, tail planes and paired drive pods replace the old flat diamond.
    x,y=55.0,-8.0
    extruded_outline('REPL_PlayerShip_Hull',[(0,-2.35),(0.42,-2.05),(0.66,-1.25),(0.72,0.85),(0.52,1.68),(-0.52,1.68),(-0.72,0.85),(-0.66,-1.25),(-0.42,-2.05)],0.38,0.92,(x,y,0),M['medical'],ships)
    extruded_outline('REPL_PlayerShip_Belly',[(-0.48,-1.55),(0.48,-1.55),(0.58,1.35),(-0.58,1.35)],0.22,0.48,(x,y,0),M['wall'],ships)
    extruded_outline('REPL_PlayerShip_Cockpit',[(0,-2.22),(0.34,-1.90),(0.43,-1.18),(-0.43,-1.18),(-0.34,-1.90)],0.82,1.16,(x,y,0),M['cyan'],ships)
    for sx in [-1,1]:
        wing=[(sx*px,py) for px,py in [(0,-0.70),(1.82,0.08),(1.58,0.72),(0,0.52)]]
        tail=[(sx*px,py) for px,py in [(0,0.72),(0.92,1.30),(0.72,1.56),(0,1.30)]]
        extruded_outline(f'REPL_PlayerShip_Wing_{sx}',wing,0.43,0.58,(x+sx*0.53,y,0),M['armor'],ships)
        extruded_outline(f'REPL_PlayerShip_TailPlane_{sx}',tail,0.56,0.68,(x+sx*0.42,y,0),M['armor2'],ships)
        cyl(f'REPL_PlayerShip_EnginePod_{sx}',(x+sx*0.73,y+0.82,0.55),0.27,1.42,M['armor'],ships,rot=(math.radians(90),0,0),vertices=16)
        cyl(f'REPL_PlayerShip_EngineNozzle_{sx}',(x+sx*0.73,y+1.56,0.55),0.23,0.18,M['black'],ships,rot=(math.radians(90),0,0),vertices=14)
        cyl(f'REPL_PlayerShip_EngineGlow_{sx}',(x+sx*0.73,y+1.66,0.55),0.15,0.035,M['cyan'],ships,rot=(math.radians(90),0,0),vertices=14)
        for iy in [-0.72,-0.18,0.36,0.90]:
            cube(f'REPL_PlayerShip_HullPanel_{sx}_{iy}',(x+sx*0.665,y+iy,0.68),(0.018,0.20,0.13),M['trim'],ships,0.008)
    extruded_outline('REPL_PlayerShip_DorsalFin',[(-0.06,0.28),(0.06,0.28),(0.05,1.58),(-0.05,1.12)],0.84,1.55,(x,y,0),M['armor2'],ships)
    for i,wy in enumerate([-1.78,-1.52,-1.26]):
        cube(f'REPL_PlayerShip_CockpitWindow_{i}',(x+(i-1)*0.22,y+wy,1.075),(0.16,0.025,0.085),M['cyan'],ships,0.015)
    torus('REPL_PlayerShip_DockingCollar',(x,y+0.28,0.68),0.29,0.055,M['steel'],ships,rot=(math.radians(90),0,0),major_segments=16)
    # Noctis stealth ship.
    x=59.0
    extruded_outline('REPL_Noctis_Hull',[(0,-1.90),(0.26,-1.15),(0.92,0.28),(0.48,1.35),(0,1.05),(-0.48,1.35),(-0.92,0.28),(-0.26,-1.15)],0.40,0.72,(x,y,0),M['black'],ships)
    for sx in [-1,1]: extruded_outline(f'REPL_Noctis_Fin_{sx}',[(0,-0.9),(0.20,-0.2),(0.50,1.1),(0.08,0.7)],0.56,0.66,(x+sx*0.72,y,0),M['armor'],ships)
    add_ship_engines(ships,x,y+1.02,0.56,0.34,M['black'])
    # Erebus heavy ship.
    x=63.0
    extruded_outline('REPL_Erebus_Hull',[(-0.82,-1.25),(0.82,-1.25),(1.10,0.82),(0.72,1.35),(-0.72,1.35),(-1.10,0.82)],0.32,0.96,(x,y,0),M['armor2'],ships)
    for sx in [-1,1]:
        cube(f'REPL_Erebus_ArmorBlock_{sx}',(x+sx*0.88,y+0.10,0.78),(0.34,0.78,0.40),M['wall'],ships,0.08)
        cyl(f'REPL_Erebus_Reactor_{sx}',(x+sx*0.62,y+1.42,0.64),0.28,0.46,M['red'],ships,rot=(math.radians(90),0,0),vertices=12)
    # Cargo and patrol ships.
    x=67.0
    extruded_outline('REPL_CargoShip_Bridge',[(-0.55,-1.15),(0.55,-1.15),(0.78,-0.30),(0.58,0.35),(-0.58,0.35),(-0.78,-0.30)],0.45,0.88,(x,y,0),M['medical'],ships)
    for i in range(3): cube(f'REPL_CargoShip_Container_{i}',(x,y+0.62+i*0.62,0.62),(0.82,0.28,0.38),M['armor2'],ships,0.05)
    add_ship_engines(ships,x,y+2.10,0.62,0.52)
    x=71.0
    extruded_outline('REPL_PatrolShip_Hull',[(0,-1.45),(0.52,-0.62),(0.78,0.36),(0.38,1.08),(-0.38,1.08),(-0.78,0.36),(-0.52,-0.62)],0.40,0.78,(x,y,0),M['steel'],ships)
    for sx in [-1,1]: beam_between(f'REPL_PatrolShip_Wing_{sx}',(x+sx*0.34,y,0.62),(x+sx*1.05,y+0.55,0.62),0.10,M['armor'],ships,vertices=8)
    add_ship_engines(ships,x,y+0.98,0.58,0.36)
    # Giant orbital station: concentric habitat rings around a reinforced spindle,
    # radial dock arms, solar wings and antenna crown.
    x,y=63.0,-14.0
    cyl('REPL_Station_Core',(x,y,1.65),0.56,3.30,M['wall'],station,vertices=20)
    for z,r in [(0.30,0.78),(0.82,1.22),(1.52,1.54),(2.22,1.20),(2.82,0.82)]:
        torus(f'REPL_Station_HabRing_{z}',(x,y,z),r,0.18,M['armor'],station,major_segments=24,minor_segments=8)
        cyl(f'REPL_Station_CoreCollar_{z}',(x,y,z),0.70,0.16,M['steel'],station,vertices=18)
    for i,a in enumerate(range(0,360,45)):
        rad=math.radians(a); ex=x+math.cos(rad)*1.52; ey=y+math.sin(rad)*1.52
        beam_between(f'REPL_Station_RadialSpoke_{i}',(x+math.cos(rad)*0.55,y+math.sin(rad)*0.55,1.52),(ex,ey,1.52),0.075,M['steel'],station,vertices=10)
        cube(f'REPL_Station_HabPod_{i}',(x+math.cos(rad)*1.58,y+math.sin(rad)*1.58,1.52),(0.32,0.19,0.22),M['medical'] if i%2 else M['armor2'],station,0.045,rot=(0,0,rad))
    ring_pts=[(x,y-2.35,1.10),(x+2.35,y,1.10),(x,y+2.35,1.10),(x-2.35,y,1.10)]
    for i,(px,py,pz) in enumerate(ring_pts):
        beam_between(f'REPL_Station_DockSpine_{i}',(x,y,1.10),(px,py,pz),0.15,M['armor2'],station,vertices=12)
        cube(f'REPL_Station_DockHead_{i}',(px,py,pz),(0.34,0.34,0.32),M['wall'],station,0.07)
        sphere(f'REPL_Station_DockLight_{i}',(px,py,pz+0.38),(0.08,0.08,0.08),M['amber'],station,segments=8,rings=4)
    for sx in [-1,1]:
        beam_between(f'REPL_Station_SolarBoom_{sx}',(x+sx*0.58,y,2.34),(x+sx*2.48,y,2.34),0.075,M['steel'],station,vertices=10)
        for ix in range(3):
            cube(f'REPL_Station_SolarPanel_{sx}_{ix}',(x+sx*(1.05+ix*0.62),y,2.34),(0.27,0.06,0.58),M['cyan'],station,0.025)
    for i,a in enumerate(range(0,360,45)):
        rad=math.radians(a); beam_between(f'REPL_Station_Antenna_{i}',(x+math.cos(rad)*0.45,y+math.sin(rad)*0.45,2.55),(x+math.cos(rad)*0.88,y+math.sin(rad)*0.88,3.15),0.035,M['steel'],station,vertices=6)
    # Six debris variants.
    y=-19.0
    for idx,dx in enumerate([55,58,61,64,67,70]):
        if idx==0:
            extruded_outline('REPL_Debris_BrokenHull',[(-0.8,-0.5),(0.5,-0.7),(0.9,0.2),(0.2,0.7),(-0.7,0.4)],0.30,0.64,(dx,y,0),M['wall'],debris)
            for i in range(4): beam_between(f'REPL_Debris_BrokenRib_{i}',(dx-0.55+i*0.28,y-0.45,0.32),(dx-0.35+i*0.24,y+0.45,0.74),0.035,M['steel'],debris,vertices=6)
        elif idx==1:
            cyl('REPL_Debris_EngineWreck',(dx,y,0.62),0.55,1.22,M['armor'],debris,rot=(0,math.radians(90),0),vertices=12)
            for i in range(8): cube(f'REPL_Debris_EngineBlade_{i}',(dx+0.65,y+math.cos(i*math.pi/4)*0.25,0.62+math.sin(i*math.pi/4)*0.25),(0.05,0.20,0.05),M['steel'],debris,0.01,rot=(i*math.pi/4,0,0))
        elif idx==2:
            beam_between('REPL_Debris_AntennaMast',(dx,y,0.20),(dx,y,1.75),0.08,M['steel'],debris,vertices=8)
            torus('REPL_Debris_AntennaDish',(dx,y-0.08,1.35),0.42,0.06,M['armor'],debris,rot=(math.radians(65),0,0),major_segments=12)
        elif idx==3:
            for i in range(4): cube(f'REPL_Debris_Cargo_{i}',(dx+(i%2-0.5)*0.70,y+(i//2-0.5)*0.65,0.55),(0.32,0.28,0.40),M['armor2'],debris,0.05)
        elif idx==4:
            beam_between('REPL_Debris_SolarSpine',(dx-0.9,y,0.58),(dx+0.9,y,0.58),0.06,M['steel'],debris,vertices=8)
            for sx in [-1,1]: cube(f'REPL_Debris_SolarPanel_{sx}',(dx+sx*0.62,y,0.58),(0.42,0.05,0.58),M['cyan'],debris,0.02,rot=(0,math.radians(12*sx),0))
        else:
            sphere('REPL_Debris_InfectedCore',(dx,y,0.68),(0.78,0.52,0.58),M['flesh'],debris,segments=10,rings=5)
            for i,a in enumerate(range(0,360,60)):
                rad=math.radians(a); taper_between(f'REPL_Debris_InfectedSpike_{i}',(dx+math.cos(rad)*0.48,y+math.sin(rad)*0.35,0.68),(dx+math.cos(rad)*1.08,y+math.sin(rad)*0.75,0.82),0.10,0.01,M['bone'],debris,vertices=6)
        cube(f'REPL_Debris_WarningPlate_{idx}',(dx,y-0.62,0.45),(0.22,0.035,0.12),M['amber'],debris,0.015)
    for obj in c.all_objects:
        if obj.type=='MESH': obj['replacement_asset']=True; obj['collision_hint']='convex_hull'
    return c


def build_destination_arrival_replacements(root):
    c=coll('REPL_DestinationArrival',root); dock=coll('REPL_DockingStructure',c); infected=coll('REPL_InfectedStructure',c); lights=coll('REPL_LightPylons',c); ship=coll('REPL_DockedShip',c)
    # Left industrial docking structure.
    x,y=56.0,-24.0
    cube('REPL_Dock_Platform',(x,y,0.18),(2.50,1.25,0.18),M['wall'],dock,0.08)
    torus('REPL_Dock_Collar',(x,y+0.40,1.28),0.92,0.14,M['steel'],dock,rot=(math.radians(90),0,0),major_segments=18)
    for sx in [-1,1]:
        beam_between(f'REPL_Dock_GantryPost_{sx}',(x+sx*1.70,y+0.45,0.30),(x+sx*1.70,y+0.45,2.45),0.13,M['armor'],dock,vertices=10)
        beam_between(f'REPL_Dock_GantryTop_{sx}',(x+sx*1.70,y+0.45,2.40),(x+sx*0.68,y+0.38,2.05),0.11,M['steel'],dock,vertices=10)
        beam_between(f'REPL_Dock_ClampArm_{sx}',(x+sx*0.82,y+0.28,1.28),(x+sx*0.38,y-0.15,1.05),0.10,M['armor2'],dock,vertices=10)
        beam_between(f'REPL_Dock_FuelHose_{sx}',(x+sx*1.42,y+0.35,0.55),(x+sx*0.62,y-0.32,0.88),0.045,M['amber'],dock,vertices=8)
    for i in range(5): cube(f'REPL_Dock_DeckLight_{i}',(x-1.60+i*0.80,y-1.10,0.38),(0.16,0.05,0.035),M['amber'],dock,0.008)
    # Right infected structure with metal frame and organic overgrowth.
    x=66.0
    cube('REPL_Infected_FrameBase',(x,y,0.18),(2.45,1.20,0.18),M['wall'],infected,0.08)
    torus('REPL_Infected_FrameArch',(x,y+0.35,1.35),1.15,0.13,M['armor'],infected,rot=(math.radians(90),0,0),major_segments=16)
    for i,(ox,oz,sc) in enumerate([(-1.35,0.75,0.55),(-0.70,1.55,0.48),(0.10,0.90,0.70),(0.85,1.65,0.52),(1.45,0.72,0.62)]):
        sphere(f'REPL_Infected_Sac_{i}',(x+ox,y-0.42,oz),(sc,sc*0.65,sc*0.80),M['flesh'],infected,segments=10,rings=5)
        sphere(f'REPL_Infected_Glow_{i}',(x+ox,y-0.78,oz),(sc*0.32,sc*0.12,sc*0.32),M['red'],infected,segments=8,rings=4)
    for i,a in enumerate(range(0,360,45)):
        rad=math.radians(a); taper_between(f'REPL_Infected_Tendril_{i}',(x+math.cos(rad)*0.75,y,1.25+math.sin(rad)*0.55),(x+math.cos(rad)*2.35,y-0.20,1.55+math.sin(rad)*1.05),0.12,0.015,M['void'],infected,vertices=6)
    # Vertical light pylons.
    for idx,px in enumerate([60.3,62.0]):
        cube(f'REPL_LightPylon_Base_{idx}',(px,y,0.25),(0.42,0.42,0.25),M['wall'],lights,0.06)
        beam_between(f'REPL_LightPylon_Mast_{idx}',(px,y,0.45),(px,y,2.55),0.12,M['steel'],lights,vertices=10)
        for z in [0.85,1.30,1.75,2.20]: cyl(f'REPL_LightPylon_Cell_{idx}_{z}',(px,y, z),0.22,0.30,M['cyan'],lights,vertices=10)
        for sx in [-1,1]: cube(f'REPL_LightPylon_Amber_{idx}_{sx}',(px+sx*0.38,y,1.18),(0.16,0.08,0.06),M['amber'],lights,0.015)
    # Docked copy of the player ship.
    x=61.2; y=-25.2
    extruded_outline('REPL_DockedPlayerShip_Hull',[(0,-1.35),(0.46,-0.78),(0.78,0.15),(0.62,1.05),(-0.62,1.05),(-0.78,0.15),(-0.46,-0.78)],0.55,0.99,(x,y,0),M['armor'],ship)
    extruded_outline('REPL_DockedPlayerShip_Cockpit',[(0,-1.18),(0.30,-0.72),(0.38,-0.20),(-0.38,-0.20),(-0.30,-0.72)],0.92,1.20,(x,y,0),M['cyan'],ship)
    add_ship_engines(ship,x,y+0.86,0.78,0.47)
    for sx in [-1,1]: beam_between(f'REPL_DockedPlayerShip_Leg_{sx}',(x+sx*0.42,y+0.28,0.60),(x+sx*0.62,y+0.40,0.22),0.07,M['steel'],ship,vertices=8)
    hull = ship.objects['REPL_DockedPlayerShip_Hull']
    join_objects(hull.name, [hull] + [obj for obj in ship.objects if obj != hull], ship)
    for obj in c.all_objects:
        if obj.type=='MESH': obj['replacement_asset']=True; obj['snap_grid_m']=0.25
    return c


def build_remaining_world_replacements(root):
    c=coll('REPL_RemainingWorldObjects',root); tutorial=coll('REPL_TutorialWorld',c); level1=coll('REPL_Level1World',c); spacefx=coll('REPL_SpaceEffects',c)
    # Tutorial floor tiles: real thickness, bevel, grooves and alternate service geometry.
    tile_outline=[(0,-0.95),(0.95,0),(0,0.95),(-0.95,0)]
    for i,(x,matl) in enumerate([(75.0,M['wall']),(77.2,M['armor']),(79.4,M['trim'])]):
        extruded_outline(f'REPL_TutorialFloor_Tile_{i}',tile_outline,0.0,0.14,(x,-2.0,0),matl,tutorial)
        extruded_outline(f'REPL_TutorialFloor_Inset_{i}',[(0,-0.70),(0.70,0),(0,0.70),(-0.70,0)],0.14,0.18,(x,-2.0,0),M['black'],tutorial)
        for a in range(0,360,90):
            rad=math.radians(a); cyl(f'REPL_TutorialFloor_Bolt_{i}_{a}',(x+math.cos(rad)*0.55,-2.0+math.sin(rad)*0.55,0.19),0.035,0.025,M['steel'],tutorial,vertices=8)
    torus('REPL_TutorialFloor_ServiceRing',(79.4,-2.0,0.20),0.38,0.045,M['amber'],tutorial,major_segments=14)
    # Organic infection traces replace colored diamonds with asymmetrical raised growth.
    trace_a=[(-0.80,-0.10),(-0.48,-0.42),(-0.08,-0.22),(0.30,-0.58),(0.72,-0.18),(0.46,0.18),(0.78,0.50),(0.20,0.42),(-0.25,0.68),(-0.38,0.28),(-0.86,0.38)]
    trace_b=[(-0.72,-0.42),(-0.25,-0.56),(0.05,-0.20),(0.48,-0.48),(0.82,-0.05),(0.38,0.22),(0.62,0.62),(0.12,0.50),(-0.28,0.78),(-0.42,0.24),(-0.80,0.08)]
    for idx,(x,outline,matl,glow) in enumerate([(81.8,trace_a,M['void'],M['red']),(84.0,trace_b,M['flesh'],M['cyan'])]):
        extruded_outline(f'REPL_InfectionTrace_{idx}',outline,0.02,0.09,(x,-2.0,0),matl,tutorial)
        for j,(ox,oy) in enumerate(outline[::2]):
            sphere(f'REPL_InfectionTrace_Node_{idx}_{j}',(x+ox,-2.0+oy,0.12),(0.10,0.08,0.07),glow,tutorial,segments=7,rings=4)
    # Three distinct tutorial records as physical data modules.
    for i,x in enumerate([75.0,76.6,78.2]):
        cube(f'REPL_TutorialRecord_{i}_Frame',(x,-5.0,0.72),(0.52,0.09,0.38),M['armor'],tutorial,0.055)
        cube(f'REPL_TutorialRecord_{i}_Display',(x,-5.10,0.74),(0.40,0.018,0.26),M['cyan'] if i<2 else M['amber'],tutorial,0.02)
        cube(f'REPL_TutorialRecord_{i}_DataPort',(x+0.36,-5.11,0.52),(0.09,0.018,0.08),M['steel'],tutorial,0.012)
        for j in range(i+1): cyl(f'REPL_TutorialRecord_{i}_Key_{j}',(x-0.20+j*0.16,-5.12,0.42),0.028,0.016,M['amber'],tutorial,rot=(math.radians(90),0,0),vertices=8)
    # Navigation pickup, rescue signal and warning effects use reusable volumetric markers.
    x=80.2
    cyl('REPL_NavCoreMarker_Base',(x,-5.0,0.08),0.42,0.12,M['steel'],tutorial,vertices=14)
    for i,z in enumerate([0.10,0.42,0.78]): torus(f'REPL_NavCoreMarker_Ring_{i}',(x,-5.0,z),0.42-i*0.07,0.025,M['cyan'],tutorial,major_segments=14)
    sphere('REPL_NavCoreMarker_Core',(x,-5.0,0.52),(0.18,0.18,0.24),M['cyan'],tutorial,segments=8,rings=4)
    x=82.0
    cyl('REPL_RescueSignal_Base',(x,-5.0,0.14),0.38,0.22,M['wall'],tutorial,vertices=12)
    beam_between('REPL_RescueSignal_Mast',(x,-5.0,0.24),(x,-5.0,1.48),0.055,M['steel'],tutorial,vertices=8)
    for z,r in [(0.72,0.30),(1.12,0.42),(1.48,0.52)]: torus(f'REPL_RescueSignal_Wave_{z}',(x,-5.0,z),r,0.022,M['void'],tutorial,major_segments=14)
    sphere('REPL_RescueSignal_Emitter',(x,-5.0,1.50),(0.12,0.12,0.12),M['cyan'],tutorial,segments=8,rings=4)
    x=84.0
    cyl('REPL_WarningEffect_Base',(x,-5.0,0.10),0.32,0.16,M['wall'],tutorial,vertices=12)
    cyl('REPL_WarningEffect_Beacon',(x,-5.0,0.52),0.22,0.60,M['red'],tutorial,vertices=12)
    for i,a in enumerate(range(0,360,45)):
        rad=math.radians(a); taper_between(f'REPL_WarningEffect_Ray_{i}',(x+math.cos(rad)*0.20,-5.0+math.sin(rad)*0.20,0.52),(x+math.cos(rad)*0.72,-5.0+math.sin(rad)*0.72,0.58),0.035,0.004,M['red'],tutorial,vertices=5)
    # Screen-fixed teal decoration becomes a segmented emissive instrument with housing.
    x=86.0
    cube('REPL_ScreenTealBar_Housing',(x,-5.0,0.90),(0.22,0.10,0.82),M['wall'],tutorial,0.045)
    for i in range(5): cube(f'REPL_ScreenTealBar_Cell_{i}',(x,-5.11,0.35+i*0.27),(0.12,0.018,0.09),M['cyan'],tutorial,0.012)
    cube('REPL_ScreenTealBar_Cap',(x,-5.0,1.78),(0.28,0.13,0.08),M['steel'],tutorial,0.025)
    # Cockpit status overlays: active ring and infection growth are separate meshes.
    x=88.2
    torus('REPL_CockpitStatus_ActiveRing',(x,-5.0,0.70),0.55,0.045,M['cyan'],tutorial,rot=(math.radians(90),0,0),major_segments=16)
    for i,a in enumerate(range(0,360,60)):
        rad=math.radians(a); taper_between(f'REPL_CockpitStatus_Infection_{i}',(x+math.cos(rad)*0.24,-5.0,0.70+math.sin(rad)*0.24),(x+math.cos(rad)*0.76,-5.0,0.70+math.sin(rad)*0.76),0.08,0.008,M['void'],tutorial,vertices=6)
    sphere('REPL_CockpitStatus_InfectionCore',(x,-5.0,0.70),(0.28,0.10,0.28),M['red'],tutorial,segments=8,rings=4)

    # Level-one floor family and corridor stripe insert.
    for i,(x,matl) in enumerate([(75.0,M['armor']),(77.2,M['wall']),(79.4,M['armor2']),(81.6,M['trim'])]):
        extruded_outline(f'REPL_Level1Floor_Tile_{i}',tile_outline,0.0,0.16,(x,-8.0,0),matl,level1)
        for s in [-1,1]: beam_between(f'REPL_Level1Floor_Rail_{i}_{s}',(x-0.52,-8.0+s*0.34,0.18),(x+0.52,-8.0+s*0.34,0.18),0.025,M['steel'],level1,vertices=6)
    extruded_outline('REPL_Level1Corridor_StripeTile',tile_outline,0.0,0.16,(84.0,-8.0,0),M['wall'],level1)
    for i in range(3):
        beam_between(f'REPL_Level1Corridor_CyanChannel_{i}',(83.48+i*0.52,-8.42,0.19),(83.48+i*0.52,-7.58,0.19),0.045,M['cyan'],level1,vertices=8)
    for i in range(4): cyl(f'REPL_Level1Corridor_Fastener_{i}',(84.0+(-0.45 if i%2==0 else 0.45),-8.0+(-0.45 if i<2 else 0.45),0.20),0.035,0.025,M['steel'],level1,vertices=8)

    # Space background decorations become distant debris structures rather than diamonds.
    asteroid('REPL_SpaceBackdrop_DebrisA',(76.0,-12.0,0.95),(1.25,0.52,0.74),8.4,spacefx)
    asteroid('REPL_SpaceBackdrop_DebrisB',(79.5,-12.0,1.20),(0.90,0.70,1.18),11.7,spacefx)
    for i,x in enumerate([76.0,79.5]):
        for j in range(3): beam_between(f'REPL_SpaceBackdrop_Truss_{i}_{j}',(x-0.50+j*0.35,-12.0,0.45),(x-0.20+j*0.32,-12.0,1.58),0.035,M['steel'],spacefx,vertices=6)
        cube(f'REPL_SpaceBackdrop_WarningPlate_{i}',(x,-12.58,0.78),(0.28,0.035,0.16),M['amber'],spacefx,0.018)
    # Personal-ship flame meshes: external and internal plumes are independent.
    x=83.0; y=-12.0
    cyl('REPL_EngineFlame_Nozzle',(x,y,0.70),0.34,0.34,M['armor'],spacefx,rot=(math.radians(90),0,0),vertices=12)
    cone('REPL_EngineFlame_Outer',(x,y+0.72,0.70),0.30,0.035,1.30,M['cyan'],spacefx,rot=(math.radians(90),0,0),vertices=12)
    cone('REPL_EngineFlame_Inner',(x,y+0.52,0.70),0.17,0.018,0.92,M['amber'],spacefx,rot=(math.radians(90),0,0),vertices=10)
    for i,a in enumerate(range(0,360,90)):
        rad=math.radians(a); taper_between(f'REPL_EngineFlame_Lobe_{i}',(x+math.cos(rad)*0.18,y+0.25,0.70+math.sin(rad)*0.18),(x+math.cos(rad)*0.05,y+1.45,0.70+math.sin(rad)*0.05),0.06,0.008,M['cyan'],spacefx,vertices=6)
    for obj in c.all_objects:
        if obj.type=='MESH': obj['replacement_asset']=True; obj['snap_grid_m']=0.25
    return c


def asteroid(name, loc, scale, seed, collection):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=1.0, location=loc)
    o=bpy.context.object;o.name=name
    for v in o.data.vertices:
        p=v.co.normalized(); n=math.sin(p.x*7.1+seed)+math.sin(p.y*9.7-seed*0.4)+math.sin(p.z*11.3+seed*0.7)
        v.co *= 1.0+n*0.075
    o.scale=scale;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);assign(o,M['rock']);move_to(o,collection)
    o['collision_hint']='convex_hull';o['lod_hint']='decimate_0.5'
    return o


def build_space(root):
    c=coll('ENV_Space_Asteroids',root)
    for i,(loc,sc) in enumerate([((12,-1,0.7),(0.75,0.55,0.62)),((14,-1.3,1.0),(1.15,0.72,0.90)),((16.5,-0.6,0.55),(0.48,0.40,0.52)),((18,-1.5,1.15),(1.4,1.0,0.78))]):
        o=asteroid(f'SPACE_Asteroid_{chr(65+i)}',loc,sc,2.3+i*1.7,c)
        o.rotation_euler=(0.2*i,0.35*i,0.12*i)
        o.keyframe_insert('rotation_euler',frame=1)
        o.rotation_euler=(0.2*i+0.6,0.35*i+1.4,0.12*i+2.0)
        o.keyframe_insert('rotation_euler',frame=121)
        if o.animation_data and o.animation_data.action:
            o.animation_data.action.name=f'SPACE_Asteroid_{chr(65+i)}_DriftSpin'
            o.animation_data.action.use_fake_user=True
        # Separate surface fragments preserve a cheap low-poly cratered read without booleans.
        for j in range(3):
            ang=(i*1.7+j*2.05)
            frag=sphere(f'SPACE_Asteroid_{chr(65+i)}_SurfaceChunk_{j}',(loc[0]+math.cos(ang)*sc[0]*0.72,loc[1]+math.sin(ang)*sc[1]*0.72,loc[2]+(j-1)*sc[2]*0.26),(0.16*sc[0],0.10*sc[1],0.12*sc[2]),M['dust'],c,segments=6,rings=3)
            frag.rotation_euler=(ang*0.3,ang*0.2,ang)
            frag.parent=o
            frag.matrix_parent_inverse=o.matrix_world.inverted()
    return c


def projectile_props(obj, projectile_type, length_m, diameter_m, speed_hint):
    obj['projectile_type'] = projectile_type
    obj['forward_axis'] = '-Y'
    obj['length_m'] = length_m
    obj['diameter_m'] = diameter_m
    obj['speed_hint_mps'] = speed_hint
    obj['collision_shape'] = 'capsule'
    obj['pivot'] = 'center'
    return obj


def build_projectiles(root):
    c = coll('FX_Projectile_Meshes', root)
    y = -5.35
    # Physical sizes are intentionally readable rather than strict real-world cartridge scale.
    parts = [
        cyl('PROJ_RifleBallistic_Body',(11.70,y,0.46),0.018,0.090,M['brass'],c,rot=(math.radians(90),0,0),vertices=10),
        cone('PROJ_RifleBallistic_Nose',(11.70,y-0.064,0.46),0.018,0.003,0.040,M['steel'],c,rot=(math.radians(90),0,0),vertices=10),
        cyl('PROJ_RifleBallistic_Tracer',(11.70,y+0.050,0.46),0.014,0.014,M['tracer'],c,rot=(math.radians(90),0,0),vertices=10)]
    rifle = join_objects('PROJ_Rifle_Ballistic', parts, c)
    projectile_props(rifle,'ballistic',0.13,0.036,780)

    parts = [
        cyl('PROJ_AP_Core',(12.05,y,0.46),0.020,0.110,M['black'],c,rot=(math.radians(90),0,0),vertices=8),
        cone('PROJ_AP_Penetrator',(12.05,y-0.082,0.46),0.020,0.001,0.055,M['steel'],c,rot=(math.radians(90),0,0),vertices=8),
        cyl('PROJ_AP_WarningBand',(12.05,y+0.040,0.46),0.022,0.018,M['red'],c,rot=(math.radians(90),0,0),vertices=8)]
    ap = join_objects('PROJ_Rifle_ArmorPiercing', parts, c)
    projectile_props(ap,'armor_piercing',0.165,0.044,920)

    parts = [
        cyl('PROJ_Plasma_Core',(12.42,y,0.46),0.026,0.135,M['cyan'],c,rot=(math.radians(90),0,0),vertices=10),
        cone('PROJ_Plasma_Head',(12.42,y-0.088,0.46),0.026,0.005,0.055,M['cyan'],c,rot=(math.radians(90),0,0),vertices=10),
        cone('PROJ_Plasma_Tail',(12.42,y+0.083,0.46),0.026,0.006,0.045,M['tracer'],c,rot=(math.radians(-90),0,0),vertices=10)]
    for sx in [-1,1]:
        parts.append(cube(f'PROJ_Plasma_Fin_{sx}',(12.42+0.034*sx,y+0.020,0.46),(0.018,0.034,0.006),M['steel'],c,0.005))
    plasma = join_objects('PROJ_Energy_PlasmaBolt', parts, c)
    projectile_props(plasma,'energy',0.235,0.068,430)

    parts = [
        cyl('PROJ_ShellCase_Body',(12.82,y,0.46),0.026,0.105,M['brass'],c,rot=(math.radians(90),0,0),vertices=10),
        cyl('PROJ_ShellCase_Rim',(12.82,y+0.057,0.46),0.030,0.012,M['brass'],c,rot=(math.radians(90),0,0),vertices=10),
        cyl('PROJ_ShellCase_Primer',(12.82,y+0.065,0.46),0.010,0.006,M['steel'],c,rot=(math.radians(90),0,0),vertices=10)]
    casing = join_objects('PROJ_Rifle_SpentCasing', parts, c)
    casing['projectile_type']='spent_casing'; casing['forward_axis']='-Y'; casing['pivot']='center'

    # A short loop is included for visible tracer roll; translation remains game-controlled.
    for obj in [rifle,ap,plasma]:
        obj.rotation_euler=(0,0,0); obj.keyframe_insert('rotation_euler',frame=1)
        obj.rotation_euler=(0,math.radians(360),0); obj.keyframe_insert('rotation_euler',frame=13)
        if obj.animation_data and obj.animation_data.action:
            obj.animation_data.action.name=obj.name+'_Spin'
            obj.animation_data.action.use_fake_user=True
            obj.animation_data.action['loop']=True
            obj.animation_data.action['translation']='game_controlled'
    return c


def setup_scene():
    sc=bpy.context.scene
    sc.render.engine='BLENDER_EEVEE'
    sc.render.resolution_x=1280;sc.render.resolution_y=720;sc.render.resolution_percentage=100
    sc.render.image_settings.file_format='PNG'
    sc.render.film_transparent=False
    sc.world.color=(0.004,0.006,0.012)
    sc.frame_start=1;sc.frame_end=120;sc.render.fps=30
    sc['asset_pack']='DarkSciFi_Modular_v1_1'
    sc['unit_scale_m']=1.0
    sc.unit_settings.system='METRIC'


def camera_and_light():
    bpy.ops.object.camera_add(location=(8,-29,17),rotation=(math.radians(63),0,math.radians(34)))
    cam=bpy.context.object;cam.name='PREVIEW_Camera';bpy.context.scene.camera=cam
    # Aim camera at overall showcase center.
    direction=Vector((7,-1.5,0.8))-cam.location
    cam.rotation_euler=direction.to_track_quat('-Z','Y').to_euler();cam.data.lens=52
    bpy.ops.object.light_add(type='AREA',location=(2,-6,9));key=bpy.context.object;key.name='PREVIEW_Key';key.data.energy=1800;key.data.shape='DISK';key.data.size=7;key.data.color=(0.48,0.68,1.0)
    bpy.ops.object.light_add(type='AREA',location=(11,2,5));fill=bpy.context.object;fill.name='PREVIEW_Amber';fill.data.energy=1100;fill.data.size=5;fill.data.color=(1.0,0.28,0.08)
    bpy.ops.object.light_add(type='AREA',location=(-5,-1,3));rim=bpy.context.object;rim.name='PREVIEW_Rim';rim.data.energy=900;rim.data.size=4;rim.data.color=(0.18,0.75,1.0)


def save_libraries(root, category_collections):
    master=os.path.join(ROOT,'DarkSciFi_ModularAssetPack.blend')
    bpy.ops.wm.save_as_mainfile(filepath=master,compress=True)
    action_prefix={'Humanoid_Modular.blend':'HUM_','Void_Quadruped.blend':'VOID_','Space_Asteroids.blend':'SPACE_','Projectile_Meshes.blend':'PROJ_'}
    for filename,collections in category_collections.items():
        blocks=set(collections)
        prefix=action_prefix.get(filename)
        if prefix:
            blocks.update(a for a in bpy.data.actions if a.name.startswith(prefix))
        bpy.data.libraries.write(os.path.join(LIB,filename),blocks,fake_user=True,compress=True)


def aim_camera(target, location, lens=52):
    cam=bpy.data.objects['PREVIEW_Camera']
    cam.location=location
    cam.data.lens=lens
    cam.rotation_euler=(Vector(target)-cam.location).to_track_quat('-Z','Y').to_euler()


def render_previews(groups):
    scene=bpy.context.scene
    def visible(names):
        for c in groups:
            c.hide_render = c.name not in names
    def place_lights(cx,cy):
        bpy.data.objects['PREVIEW_Key'].location=(cx-4.0,cy-5.0,9.0)
        bpy.data.objects['PREVIEW_Amber'].location=(cx+5.0,cy+2.0,6.0)
        bpy.data.objects['PREVIEW_Rim'].location=(cx-6.0,cy,4.0)
    visible({c.name for c in groups})
    aim_camera((7,-1.5,0.8),(8,-29,17),52)
    scene.render.filepath=os.path.join(PREVIEW,'AssetPack_Overview.png')
    bpy.ops.render.render(write_still=True)
    visible({'CHAR_Humanoid_Modular','CHAR_Void_Quadruped_Modular'})
    aim_camera((-1.35,-0.35,0.85),(-1.4,-7.5,3.6),58)
    scene.render.filepath=os.path.join(PREVIEW,'Characters.png')
    bpy.ops.render.render(write_still=True)
    visible({'ENV_Ship_ModularKit'})
    aim_camera((9.8,-2.0,0.82),(9.8,-18.0,10.2),52)
    scene.render.filepath=os.path.join(PREVIEW,'ShipKit.png')
    bpy.ops.render.render(write_still=True)
    visible({'ENV_Space_Asteroids'})
    aim_camera((15.0,-1.0,0.75),(15.0,-11.5,6.0),58)
    scene.render.filepath=os.path.join(PREVIEW,'Asteroids.png')
    bpy.ops.render.render(write_still=True)
    visible({'FX_Projectile_Meshes'})
    aim_camera((12.26,-5.36,0.46),(12.26,-7.60,1.35),58)
    scene.render.filepath=os.path.join(PREVIEW,'Projectiles.png')
    bpy.ops.render.render(write_still=True)
    visible({'ENV_ShipInteriorProps'})
    aim_camera((26.3,-3.45,0.95),(26.3,-25.0,13.5),52)
    scene.render.filepath=os.path.join(PREVIEW,'ShipInteriorProps.png')
    bpy.ops.render.render(write_still=True)
    visible({'ENV_NavigationDataProps'})
    place_lights(38.0,-3.5)
    aim_camera((38.0,-3.7,1.0),(38.0,-22.0,11.5),50)
    scene.render.filepath=os.path.join(PREVIEW,'NavigationDataProps.png')
    bpy.ops.render.render(write_still=True)
    visible({'ENV_AdditionalShipProps'})
    place_lights(42.5,-9.5)
    aim_camera((42.5,-9.5,1.0),(42.5,-34.0,15.5),50)
    scene.render.filepath=os.path.join(PREVIEW,'AdditionalShipProps.png')
    bpy.ops.render.render(write_still=True)
    visible({'REPL_TutorialLevel1'})
    place_lights(62.0,-2.0)
    aim_camera((62.0,-2.0,1.0),(62.0,-23.0,13.0),52)
    scene.render.filepath=os.path.join(PREVIEW,'TutorialLevel1Replacements.png')
    bpy.ops.render.render(write_still=True)
    visible({'REPL_SpaceTravel'})
    place_lights(63.0,-13.0)
    aim_camera((63.0,-13.0,1.25),(63.0,-42.0,21.0),50)
    scene.render.filepath=os.path.join(PREVIEW,'SpaceTravelReplacements.png')
    bpy.ops.render.render(write_still=True)
    bpy.data.collections['REPL_Debris'].hide_render=True
    place_lights(61.5,-10.5)
    aim_camera((61.5,-10.5,1.15),(61.5,-31.0,15.0),54)
    scene.render.filepath=os.path.join(PREVIEW,'RefinedSpacecraftAndStation.png')
    bpy.ops.render.render(write_still=True)
    bpy.data.collections['REPL_Debris'].hide_render=False
    visible({'REPL_DestinationArrival'})
    place_lights(61.0,-24.0)
    aim_camera((61.0,-24.0,1.15),(61.0,-44.0,12.0),52)
    scene.render.filepath=os.path.join(PREVIEW,'DestinationArrivalReplacements.png')
    bpy.ops.render.render(write_still=True)
    visible({'REPL_RemainingWorldObjects'})
    bpy.data.collections['REPL_TutorialWorld'].hide_render=False
    bpy.data.collections['REPL_Level1World'].hide_render=True
    bpy.data.collections['REPL_SpaceEffects'].hide_render=True
    place_lights(81.5,-3.7)
    aim_camera((81.5,-3.7,0.75),(81.5,-25.0,12.5),52)
    scene.render.filepath=os.path.join(PREVIEW,'RemainingTutorialWorld.png')
    bpy.ops.render.render(write_still=True)
    bpy.data.collections['REPL_TutorialWorld'].hide_render=True
    bpy.data.collections['REPL_Level1World'].hide_render=False
    place_lights(79.5,-8.0)
    aim_camera((79.5,-8.0,0.25),(79.5,-22.0,8.5),55)
    scene.render.filepath=os.path.join(PREVIEW,'RemainingLevel1World.png')
    bpy.ops.render.render(write_still=True)
    bpy.data.collections['REPL_Level1World'].hide_render=True
    bpy.data.collections['REPL_SpaceEffects'].hide_render=False
    place_lights(79.5,-12.0)
    aim_camera((79.5,-12.0,0.85),(79.5,-25.0,8.0),55)
    scene.render.filepath=os.path.join(PREVIEW,'RemainingSpaceEffects.png')
    bpy.ops.render.render(write_still=True)
    bpy.data.collections['REPL_TutorialWorld'].hide_render=False
    bpy.data.collections['REPL_Level1World'].hide_render=False
    visible({c.name for c in groups})


def write_docs():
    data={
      'pack':'DarkSciFi_Modular_v1_1','units':'meters','fps':30,'forward_axis':'-Y','up_axis':'+Z',
      'humanoid':{'rig':'RIG_Humanoid_7Head','height_m':1.82,'socket_standard':'HUM_v1','animations':{
        'walk':{'action':'HUM_Walk_Loop','loop':True,'blend_in_frames':5,'blend_out_frames':5},
        'run':{'action':'HUM_Run_Loop','loop':True,'blend_in_frames':5,'blend_out_frames':5},
        'turn_left':'HUM_Turn_Left_90','turn_right':'HUM_Turn_Right_90','attack':'HUM_Attack_Melee','jump':'HUM_Jump',
        'aim_enter':'HUM_Aim_Rifle_Enter','aim_idle':{'action':'HUM_Aim_Rifle_Idle','loop':True},'aim_fire':'HUM_Aim_Rifle_Fire','death':'HUM_Death_Fall',
        'walk_to_run':{'action':'HUM_Walk_To_Run','then':'HUM_Run_Loop'},'run_to_walk':{'action':'HUM_Run_To_Walk','then':'HUM_Walk_Loop'},
        'directional_pose_blend':['HUM_Pose_Turn_Neg45','HUM_Pose_Turn_Zero','HUM_Pose_Turn_Pos45']},
        'recommended_layers':['locomotion base','directional pose additive','upper-body rifle aim override','attack or fire override']},
      'void_quadruped':{'rig':'RIG_Void_Quadruped','socket_standard':'VOID_v1','animations':{
        'walk':{'action':'VOID_Walk_Loop','loop':True},'run':{'action':'VOID_Run_Loop','loop':True},'turn_left':'VOID_Turn_Left_90','turn_right':'VOID_Turn_Right_90','attack':'VOID_Attack_Claw','pounce':'VOID_Attack_Pounce','jump':'VOID_Jump','death':'VOID_Death_Collapse','walk_to_run':'VOID_Walk_To_Run','run_to_walk':'VOID_Run_To_Walk','directional_pose_blend':['VOID_Pose_Turn_Neg45','VOID_Pose_Turn_Zero','VOID_Pose_Turn_Pos45']}},
      'projectiles':{'forward_axis':'-Y','pivot':'center','translation':'game-controlled','assets':['PROJ_Rifle_Ballistic','PROJ_Rifle_ArmorPiercing','PROJ_Energy_PlasmaBolt','PROJ_Rifle_SpentCasing'],'spin_actions':['PROJ_Rifle_Ballistic_Spin','PROJ_Rifle_ArmorPiercing_Spin','PROJ_Energy_PlasmaBolt_Spin']},
      'ship_interior_props':{'snap_grid_m':0.25,'library':'Libraries/ShipInterior_Props.blend','families':['storage','utility','crew','maintenance'],'placement':'append or link the ENV_ShipInteriorProps collection, then move individual named parts as one prop assembly'},
      'navigation_data_props':{'library':'Libraries/NavigationDataProps.blend','families':['navigation_core','electronic_document'],'navigation_core':'three concentric nested pivots rotate about the stellar sphere on local Z/Y/X axes','documents':'handheld pickup props facing -Y'},
      'additional_ship_props':{'library':'Libraries/AdditionalShipProps.blend','families':['navigation_comms','maintenance','science_survival','security'],'snap_grid_m':0.25},
      'mesh_replacements':{'tutorial_level1':'Libraries/TutorialLevel1_Replacements.blend','space_travel':'Libraries/SpaceTravel_Replacements.blend','destination_arrival':'Libraries/DestinationArrival_Replacements.blend','rule':'all replacement parts are physical meshes; auxiliary impeller uses a concentric local-X pivot; player craft is a shuttle silhouette and the station uses habitat rings, radial docks and solar wings'},
      'remaining_world_replacements':{'library':'Libraries/RemainingWorld_Replacements.blend','families':['tutorial_floor','infection_traces','tutorial_records','navigation_marker','rescue_signal','warning_effect','screen_teal_bar','cockpit_status','level1_floor','corridor_stripe','space_backdrop_debris','engine_flames'],'rule':'all previously drawn diamonds and rectangles are represented by volumetric meshes'},
      'modular_rules':{'human':'Enable exactly one base head; face, helmet, chest armor and equipment are optional overlays. All HUM_v1 parts share the same skeleton and origin.','void':'Base body stays enabled; horn, eye cluster, heavy carapace and tail blade are swappable VOID_v1 overlays.','ship':'2 m wall modules and 2 m floor tiles snap on a 0.25 m grid.'},
      'export_notes':['Apply no transforms to armatures before export.','Export deform bones only when supported.','Keep action names unchanged so the animation state map remains valid.','Procedural materials should be baked or replaced with engine PBR textures during integration.']}
    with open(os.path.join(DOCS,'AnimationAndAssembly.json'),'w',encoding='utf-8') as f: json.dump(data,f,ensure_ascii=False,indent=2)
    readme='''# Dark Sci-Fi Modular Blender Asset Pack\n\n- Blender 5.2 authoring source, metric units, +Z up, -Y forward.\n- Low-poly modular humanoid uses a 7-head heroic proportion and HUM_v1 shared skeleton.\n- The pulse rifle is a multi-part runtime asset with receiver, barrel, muzzle, stock, grip, magazine, optic, rail, energy coils and status lighting.\n- Rifle animation clips include equip-to-aim, breathing aim idle and firing recoil poses for upper-body layering after weapon pickup.\n- Humanoid and void rigs include distinct fall and collapse death actions.\n- Void quadruped is an original low-center, four-legged assault creature with VOID_v1 modular overlays.\n- Ship controls, pilot seat, medical bed and power junction include rounded housings, articulated supports, hydraulics, conduits and emissive instruments.\n- Ship walls and floor tiles use a 2 m module and 0.25 m snap grid.\n- Materials use dark gunmetal, oxidized armor, cold cyan displays, warning amber, desaturated skin and violet-red alien tissue.\n- Animation clips include walk, run, left/right turn, attack, jump, rifle aiming, death, turn interpolation poses, and walk/run transitions.\n- Projectile meshes use a centered pivot and -Y forward axis; gameplay controls their translation.\n\n## Libraries\n\n- `DarkSciFi_ModularAssetPack.blend`: complete source and showcase scene.\n- `Libraries/Humanoid_Modular.blend`: human rig, body parts, clothing, equipment, rifle and actions.\n- `Libraries/Void_Quadruped.blend`: quadruped rig, modular parts, actions.\n- `Libraries/Ship_ModularKit.blend`: walls, controls, medical devices, floor tiles/materials.\n- `Libraries/Space_Asteroids.blend`: four low-poly asteroids and drift-spin actions.\n- `Libraries/Projectile_Meshes.blend`: ballistic, armor-piercing, plasma projectiles and spent casing.\n\nSee `AnimationAndAssembly.json` for clip mapping and blend recommendations.\n'''
    readme=readme.replace('\n\nSee `AnimationAndAssembly.json`','\n- `Libraries/ShipInterior_Props.blend`: cargo, lockers, bunks, galley, workbench, life support, vents, pipe rack, emergency gear and shelving.\n\nSee `AnimationAndAssembly.json`')
    readme=readme.replace('\n\nSee `AnimationAndAssembly.json`','\n- `Libraries/NavigationDataProps.blend`: navigation core, data slates, holographic clipboard, memory canister and identity chip.\n- `Libraries/AdditionalShipProps.blend`: communications, drone maintenance, fabrication, science, survival and security props.\n\nSee `AnimationAndAssembly.json`')
    readme=readme.replace('\n\nSee `AnimationAndAssembly.json`','\n- `Libraries/TutorialLevel1_Replacements.blend`: medical terminal, weapon-arm rig, auxiliary engine, magazine, pickup effect and story documents.\n- `Libraries/SpaceTravel_Replacements.blend`: player ship, named ships, station and six debris families.\n- `Libraries/DestinationArrival_Replacements.blend`: docking gantry, infected structure, light pylons and docked player ship.\n\nSee `AnimationAndAssembly.json`')
    readme=readme.replace('\n\nSee `AnimationAndAssembly.json`','\n- `Libraries/RemainingWorld_Replacements.blend`: floor tiles, infection traces, markers, signals, status effects, backdrop debris and engine plumes.\n\nSee `AnimationAndAssembly.json`')
    with open(os.path.join(DOCS,'README.md'),'w',encoding='utf-8') as f:f.write(readme)


def main():
    clean();materials();setup_scene();root=coll('DarkSciFi_ModularAssetPack')
    hum,ha=build_humanoid(root);void,va=build_void(root);ship=build_ship(root);shipprops=build_ship_interior_props(root);navdata=build_navigation_data_props(root);additional=build_additional_ship_props(root);repl_tl=build_tutorial_level1_replacements(root);repl_space=build_space_travel_replacements(root);repl_arrival=build_destination_arrival_replacements(root);repl_remaining=build_remaining_world_replacements(root);space=build_space(root);projectiles=build_projectiles(root)
    camera_and_light();write_docs()
    save_libraries(root,{'Humanoid_Modular.blend':[hum],'Void_Quadruped.blend':[void],'Ship_ModularKit.blend':[ship],'ShipInterior_Props.blend':[shipprops],'NavigationDataProps.blend':[navdata],'AdditionalShipProps.blend':[additional],'TutorialLevel1_Replacements.blend':[repl_tl],'SpaceTravel_Replacements.blend':[repl_space],'DestinationArrival_Replacements.blend':[repl_arrival],'RemainingWorld_Replacements.blend':[repl_remaining],'Space_Asteroids.blend':[space],'Projectile_Meshes.blend':[projectiles]})
    render_previews([hum,void,ship,shipprops,navdata,additional,repl_tl,repl_space,repl_arrival,repl_remaining,space,projectiles])
    print('ASSET_PACK_COMPLETE',ROOT)


if __name__=='__main__':
    main()
