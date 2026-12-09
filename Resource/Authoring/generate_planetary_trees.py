"""Generate the five paired living and dead tree assets."""
import math
import random
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[1]
NAMES = ('Umbrella', 'Columnar', 'RoundCrown', 'OpenCrown', 'Weeping')
# Height, crown spread, branch count, lowest branch height.
FORMS = ((4.2, 2.8, 13, .43), (6.0, .83, 17, .27),
         (5.0, 1.55, 18, .36), (5.45, 2.35, 16, .33),
         (4.9, 2.22, 13, .46))
COLORS = ((.15,.090,.048), (.23,.145,.083), (.085,.048,.026),
          (.34,.23,.135), (.048,.12,.023), (.085,.205,.034),
          (.16,.29,.045), (.23,.35,.065))


def tube(bm, points, radii, sides, rng, dead=False):
    points = [Vector(p) for p in points]
    rings = []
    for i, (p, radius) in enumerate(zip(points, radii)):
        direction = (points[min(i+1,len(points)-1)] - points[max(i-1,0)]).normalized()
        side = direction.cross(Vector((.31,.83,.44))).normalized()
        up = direction.cross(side)
        ring = []
        for k in range(sides):
            angle = math.tau*k/sides
            offset = (side*math.cos(angle)+up*math.sin(angle))*radius*rng.uniform(.86,1.14)
            if dead and i == len(points)-1:
                offset += direction * radius * rng.uniform(-.6,1.5)
            ring.append(bm.verts.new(p+offset))
        rings.append(ring)
    bm.faces.new(list(reversed(rings[0]))).material_index = 0
    bm.faces.new(rings[-1]).material_index = 3 if dead else 1
    for a, b in zip(rings, rings[1:]):
        for k in range(sides):
            n = (k+1)%sides
            bm.faces.new((a[k],a[n],b[n],b[k])).material_index = rng.choices(
                (0,1,2), (6,3,2 if dead else 1))[0]


def foliage(bm, center, size, rng):
    verts = bmesh.ops.create_icosphere(bm, subdivisions=1, radius=1)['verts']
    center = Vector(center)
    material = rng.choice((5, 5, 6))
    for v in verts:
        v.co = center + Vector(tuple(v.co[k]*size[k] for k in range(3)))
    for face in {f for v in verts for f in v.link_faces}:
        face.material_index = material
        face.smooth = True


def build(index, dead):
    h, width, count, base = FORMS[index]
    wood, leaves = bmesh.new(), bmesh.new()
    rng = random.Random(910+index)
    leaf_rng = random.Random(380+index)
    trunk_radius = (.34,.18,.20,.25,.33)[index]
    bend = (.36,.07,.025,.07,.62)[index]

    def stem(t):
        return Vector((bend*math.sin(t*2.7),-.12*t*t,h*t))

    top = .91 if dead else 1.0
    trunk = [stem(t*top) for t in (0,.1,.27,.46,.65,.83,1)]
    tube(wood,trunk,[trunk_radius*r for r in (1.48,1,.89,.67,.49,.29,.09)],7,
         random.Random(823+index),dead)
    for j in range(7):
        a = j*math.tau/7
        reach = trunk_radius*rng.uniform(1.6,3.2)
        tube(wood,[(0,0,trunk_radius*1.3),(math.cos(a)*reach*.55,math.sin(a)*reach*.55,.13),
                   (math.cos(a)*reach,math.sin(a)*reach,.025)],
             [trunk_radius*.46,trunk_radius*.30,.013],5,rng)
    for j in range(count):
        t = j/(count-1)
        angle = j*2.39996
        direction = Vector((math.cos(angle),math.sin(angle),0))
        attach = stem(base + t*((.79 if index in (0,4) else .89)-base))
        profile = (.90-.38*t, .67+.31*math.sin(math.pi*t)-.45*t,
                   .39+.64*math.sin(math.pi*t), 1-.57*t, .91-.27*t)[index]
        reach = width*profile*rng.uniform(.80,1.14)
        elbow = attach+direction*reach*.48+Vector((0,0,h*.105))
        tip = attach+direction*reach+Vector((0,0,h*(.22 if index==0 else .14)))
        if index == 0:
            tip.z = h*(.76+.19*t)
        if index == 4:
            tip.z = elbow.z-h*(.08+.04*t)
        thickness = trunk_radius*(.54-.29*t)
        tube(wood,[attach,elbow,tip],[thickness,thickness*.60,.018],4,
             random.Random(490+j),dead)
        perpendicular = Vector((-direction.y,direction.x,0))
        for k in (-1,0,1):
            start = elbow.lerp(tip,.26+.23*(k+1))
            end = start+direction*reach*.22+perpendicular*k*reach*.36
            end.z += h*(-.18 if index == 4 else (.07+.03*(k==0)))
            if dead and (j+k)%4 == 0:
                end = start.lerp(end,.53)
            tube(wood,[start,end],[thickness*.36,.005],
                 3,random.Random(600+j*8+k),dead)
        if not dead and (j % 2 == 0 or j == count - 1):
            # Larger clusters at alternating branch tips preserve crown coverage.
            center = elbow.lerp(tip, .87)
            center.z += h * (-.13 if index == 4 else .07)
            radius = (.99, .68, .91, .68, .63)[index] * 1.25
            height_ratio = (.54, 1.24, .93, .69, 1.65)[index]
            foliage(leaves, center, (radius, radius*.90, radius*height_ratio), leaf_rng)
    if dead:
        # Broken bark strips expose darker timber near the lower trunk.
        for j in range(5):
            a = j*math.tau/5
            direction = Vector((math.cos(a),math.sin(a),0))
            start = stem(.08)+direction*trunk_radius*.81
            end = stem(.24+j*.027)+direction*trunk_radius*.61
            tube(wood,[start,start.lerp(end,.46)+direction*.05,end],
                 [.035,.071,.006],4,rng,True)
    return wood,leaves


def mesh_object(bm, name, collection, materials):
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    assert not mesh.validate()
    for material in materials:
        mesh.materials.append(material)
    mesh.calc_loop_triangles()
    obj = bpy.data.objects.new(name,mesh)
    collection.objects.link(obj)
    return len(mesh.loop_triangles)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    materials = []
    for i, rgb in enumerate(COLORS):
        material = bpy.data.materials.new(f'Tree_{i:02d}')
        material.diffuse_color = (*rgb,1)
        materials.append(material)
    for i,name in enumerate(NAMES):
        for dead in (False,True):
            label = f'TREE_{i+1:02d}_{name}_{"Dead" if dead else "Living"}'
            col = bpy.data.collections.new(label)
            col.asset_mark()
            col.asset_data.description = 'Ground-centered planetary vegetation.'
            wood,leaves = build(i,dead)
            count = mesh_object(wood,label+'_Wood',col,materials[:4])
            assert bool(leaves.faces) != dead
            if not dead:
                count += mesh_object(leaves,label+'_Foliage',col,materials)
            else:
                leaves.free()
            instance = bpy.data.objects.new(label,None)
            instance.instance_type = 'COLLECTION'
            instance.instance_collection = col
            instance.location = ((i-2)*7.3, -5.5 if dead else 5.5,0)
            scene.collection.objects.link(instance)
            print(label,count,'triangles',flush=True)
    assert sum(c.asset_data is not None for c in bpy.data.collections)==10
    scene.world = bpy.data.worlds.new('TreeStudio')
    bpy.ops.object.camera_add(location=(0,-29,23))
    camera = bpy.context.object
    camera.rotation_euler = (Vector((0,0,2.8))-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.type = 'ORTHO'
    camera.data.ortho_scale = 37
    scene.camera = camera
    scene.render.engine = 'BLENDER_WORKBENCH'
    shading = scene.display.shading
    shading.light = 'STUDIO'
    shading.color_type = 'MATERIAL'
    shading.show_cavity = True
    shading.cavity_type = 'BOTH'
    shading.background_type = 'WORLD'
    scene.world.color = (.065,.065,.065)
    scene.render.resolution_x = 1800
    scene.render.resolution_y = 960
    scene.render.resolution_percentage = 100
    scene.render.filepath = str(ROOT/'Previews'/'PlanetaryCity_TreeAssets.png')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Libraries'/'PlanetaryCity_Trees.blend'),compress=True)
    bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    main()
