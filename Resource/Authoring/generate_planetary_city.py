"""Build the standalone planetary city asset library and its contact sheet."""
import math
import random
import sys
from pathlib import Path

import bpy
from mathutils import Euler, Vector


ROOT = Path(__file__).resolve().parents[1]
PALETTE = (
    ('Concrete', (.24, .27, .30), 0),
    ('DarkMetal', (.08, .10, .13), 0),
    ('Trim', (.37, .41, .44), 0),
    ('DarkGlass', (.023, .033, .044), 0),
    ('CyanGlass', (.045, .64, .85), 2),
    ('AmberGlass', (.96, .45, .10), 2),
    ('Soot', (.039, .035, .033), 0),
    ('FlameOrange', (1, .16, .012), 3),
    ('FlameGold', (1, .57, .045), 4),
    ('Smoke', (.055, .049, .047), 0),
    ('StandbyAmber', (.68, .28, .035), 0),
)
FAMILIES = ('TerraceHousing', 'RoundClinic', 'SkybridgeOffices', 'PowerPlant', 'CommsTower',
            'PowerRelay')
STATES = ('Lit', 'Burning', 'Collapsed', 'Unpowered')
BUILDING_SCALE = 4.0


class Geometry:
    def __init__(self):
        self.vertices, self.faces, self.slots = [], [], []

    def loft(self, x, y, levels, material, sides=4, rotation=(0, 0, 0), window_slot=None,
             crown_offsets=None):
        start = len(self.vertices)
        first_z = levels[0][0]
        matrix = Euler(rotation).to_matrix()
        for level, (z, rx, ry, dx, dy) in enumerate(levels):
            for i in range(sides):
                angle = math.tau * i / sides + math.pi / sides
                correction = math.sqrt(2) if sides == 4 else 1
                crown = crown_offsets[i] if crown_offsets and level == len(levels) - 1 else 0
                point = matrix @ Vector((dx + correction * rx * math.cos(angle),
                                         dy + correction * ry * math.sin(angle), z - first_z + crown))
                self.vertices.append(point + Vector((x, y, first_z)))
        faces = [tuple(start + i for i in reversed(range(sides)))]
        wall_panels = []
        for j in range(len(levels) - 1):
            a = start + j * sides
            for i in range(sides):
                k = (i + 1) % sides
                panel = (a+i, a+k, a+sides+k, a+sides+i)
                if window_slot is not None and j == 1:
                    wall_panels.append(panel)
                else:
                    faces.append(panel)
        rim = tuple(start + (len(levels)-1)*sides+i for i in range(sides))
        if crown_offsets:
            faces.extend((rim[0], rim[i], rim[i+1]) for i in range(1, sides-1))
        else:
            faces.append(rim)
        self.faces.extend(faces)
        self.slots.extend([material] * len(faces))
        for side, panel in enumerate(wall_panels):
            self.glaze_panel(panel, material, window_slot(side), 1 if sides == 12 else 3)

    def glaze_panel(self, panel, wall_slot, glass_slot, window_count):
        # Tile the wall with shared vertices. Glass replaces wall faces on
        # the same plane, so there are no overlapping or protruding surfaces.
        a, b, c, d = (self.vertices[i] for i in panel)
        columns = [0]
        for window in range(window_count):
            columns.extend(((window + .22) / window_count, (window + .78) / window_count))
        columns.append(1)
        grid = []
        for row, v in enumerate((0, .25, .71, 1)):
            left, right = a.lerp(d, v), b.lerp(c, v)
            indices = []
            for column, u in enumerate(columns):
                if column == 0 or column == len(columns) - 1:
                    # Keep the four original corner vertices shared with the trim.
                    if row == 0 or row == 3:
                        indices.append(panel[(0 if column == 0 else 1) if row == 0
                                             else (3 if column == 0 else 2)])
                        continue
                indices.append(len(self.vertices))
                self.vertices.append(left.lerp(right, u))
            grid.append(indices)
        for row in range(3):
            for column in range(len(columns) - 1):
                self.faces.append((grid[row][column], grid[row][column+1],
                                   grid[row+1][column+1], grid[row+1][column]))
                self.slots.append(glass_slot if row == 1 and column % 2 else wall_slot)

    def box(self, x, y, z, w, d, h, material, rotation=(0, 0, 0)):
        self.loft(x, y, [(z, w/2, d/2, 0, 0), (z+h, w/2, d/2, 0, 0)],
                  material, rotation=rotation)

    def create(self, name, collection, materials):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.vertices, [], self.faces)
        mesh.update()
        assert not mesh.validate()
        for material in materials:
            mesh.materials.append(material)
        for polygon, slot in zip(mesh.polygons, self.slots):
            polygon.material_index = slot
        obj = bpy.data.objects.new(name, mesh)
        collection.objects.link(obj)
        return obj


def story(g, family, floor, ruined):
    z = floor * .85
    profiles = (
        [(0, 0, 2.4-floor*.20, 1.65-floor*.08, 4)],
        [(0, 0, 2.05, 1.73, 12)],
        [(-1.32, 0, .94, 1.38, 4), (1.32, 0, .94, 1.38, 4)],
        [(0, 0, 2.35-floor*.37, 1.62-floor*.13, 4)],
        [(0, 0, 1.43-floor*.13, 1.16-floor*.11, 4)],
    )
    for tower, (x, y, w, d, sides) in enumerate(profiles[family]):
        broken = ruined and floor >= (1 if family == 3 else 2)
        if broken and tower == 1:
            continue
        if broken:
            x -= w*.42
            w *= .55
            d *= .86
        g.loft(x,y,[(z,w*1.04,d*1.04,0,0),(z+.12,w,d,0,0),
                    (z+.73,w,d,0,0),(z+.82,w*1.05,d*1.05,0,0)],0,sides,
               window_slot=lambda side: 3 if ruined else 4+(side+floor+tower)%2,
               crown_offsets=[(.13, -.06, .02, .25, -.075)[i % 5]
                              for i in range(sides)] if broken else None)
        if broken:
            for i in range(3):
                g.box(x+(i-1)*w*.53, -d*.75, z+.73, .07,.08,.34+i*.10,1,
                      (.2, -.25+i*.22, 0))
        if not broken:
            for side in (-1, 1):
                g.box(x+side*w*.88,-d-.045,z,.11,.18,.75,2)


def building(family, state):
    g = Geometry()
    ruined = state == 'Collapsed'
    floors = (6, 5, 6, 3, 7)[family]
    for floor in range(floors if not ruined else floors-2 if family != 3 else 2):
        story(g, family, floor, ruined)
    fixture_start = len(g.vertices)
    roof = .28 + floors*.85
    g.box(0,-1.8,.28,.78,.25,.68,3 if ruined else 5)
    if family == 2 and not ruined:
        g.box(0,.05,2.88,1.3,1.1,.72,0)
        g.box(0,-.53,3.11,.78,.06,.22,4)
    if family == 1 and not ruined:
        g.box(0,-1.77,2.55,.78,.19,.72,1)
        g.box(0,-1.89,2.78,.54,.05,.14,4)
        g.box(0,-1.89,2.59,.14,.05,.52,4)
    if family == 3:
        # The Noctis relay is turned 180 degrees to face its entrance.
        # Seat the stacks on the camera-facing half of the roof in that view.
        stack_y = -.78
        for x in (-.48,.48):
            top = roof + (1.6 if ruined else 2.35)
            if ruined:
                levels = [(roof-.9,.26,.26,0,0), (top-.15,.19,.19,0,0),
                          (top,.22,.22,0,0)]
            else:
                # Align the stack with the top slab and keep each side triangle
                # short enough for the runtime's centroid depth sort.
                base = roof - .035
                shoulder = top - .15
                levels = [
                    (base + (shoulder-base)*i/8, .26-.07*i/8, .26-.07*i/8, 0, 0)
                    for i in range(9)
                ]
                levels.append((top,.22,.22,0,0))
            g.loft(x,stack_y,levels,1,10,(0,.22 if ruined else 0,0))
            if not ruined:
                g.loft(x,stack_y,[(top-.30,.205,.205,0,0),(top-.20,.205,.205,0,0)],5,10)
    elif not ruined:
        for x in (-.44,.40):
            g.box(x,.28,roof,.48,.63,.32,1)
            g.loft(x,.28,[(roof+.31,.045,.045,0,0),(roof+.94,.027,.027,0,0)],2,8)
    if family == 4 and not ruined:
        for z in (3.2,4.55):
            g.loft(.62,-.44,[(z,.12,.12,0,0),(z+.24,.38,.38,0,0),
                             (z+.33,.45,.45,0,0)],2,12,(1.18,.75,0))
    if ruined:
        rng = random.Random(700+family)
        for side in (-1, 1):
            for i in range(8):
                x = side * rng.uniform(.6, 2.65)
                y = -rng.uniform(1.7, 2.55)
                width = rng.uniform(.11, .40)
                depth = rng.uniform(.09, .32)
                height = rng.uniform(.08, .28)
                g.loft(x, y, [(.28, width, depth, 0, 0),
                              (.28 + height, width*.50, depth*.68, width*.18, -depth*.13)],
                       rng.choice((0, 1, 2)), rng.choice((3, 4, 5)),
                       (0, 0, rng.uniform(-math.pi, math.pi)))
        for i in range(13):
            g.box(rng.uniform(-1.4,2.2),rng.uniform(-1.85,.9),.30+rng.uniform(0,.45),
                  rng.uniform(.26,1.3),rng.uniform(.22,.98),rng.uniform(.12,.49),
                  i%3,(rng.uniform(-.6,.6),rng.uniform(-.55,.55),rng.uniform(-3,3)))
        for i in range(3):
            g.box(.65+i*.38,-.8+i*.3,.38,.58,1.38,.20,0,(.7,-.75,.18+i*.23))
    elif state == 'Burning':
        fire_x = (1.25, .95, 1.27, .96, .38)[family]
        fire_y = (-1.42,-1.58,-1.39,-1.56,-.79)[family]
        z = (2.6, 2.5, 3.44, 1.64, 3.55)[family]
        g.box(fire_x,fire_y-.10,z-.13,.8,.10,.52,6)
    for vertex in g.vertices[fixture_start:]:
        vertex.z = max(0, vertex.z - .28)
    return g


def power_relay(state):
    g = Geometry()
    collapsed = state == 'Collapsed'
    powered = state in ('Lit', 'Burning')
    glass = 4 if powered else 3
    g.loft(0, 0, [(0, 2.25, 1.7, 0, 0), (.62, 2.05, 1.58, 0, 0)], 1, 8)
    for z, width, depth in ((.62, 1.95, 1.45), (1.12, 1.73, 1.29)):
        g.loft(-.32 if collapsed else 0, 0,
               [(z, width, depth, 0, 0), (z+.08, width*.94, depth*.94, 0, 0),
                (z+.37, width*.94, depth*.94, 0, 0), (z+.46, width, depth, 0, 0)],
               0, 8, window_slot=lambda side: glass,
               crown_offsets=[0, -.08, -.02, .22, .09, .24, .03, -.06] if collapsed else None)
    # Rim segments leave a visible socket even when the cartridge is absent.
    for i in range(8):
        if collapsed and i in (0, 1, 7):
            continue
        angle = i * math.tau / 8
        g.box(.73*math.cos(angle), .73*math.sin(angle), 1.58, .21, .57, .19, 2,
              (0, 0, angle))
    if powered:
        g.loft(0, 0, [(1.58, .49, .46, 0, 0), (1.96, .44, .42, 0, 0),
                      (2.07, .31, .29, 0, 0)], 1, 8)
        g.loft(0, 0, [(1.65, .495, .465, 0, 0), (1.81, .475, .445, 0, 0)], 4, 8)
    g.box(0, -1.67, 0, .86, .51, .68, 1)
    g.box(0, -1.77, .68, .48, .26, .06, glass if powered else 10)
    g.box(-1.13, -.64, 1.60, .12, .12, .22, glass if powered else 10)
    for side in (-1, 1):
        for i in range(4):
            x = side * (1.87 + i*.19)
            if collapsed and side == 1:
                g.box(x, .15+i*.23, 0, .38, .70, .18, 2, (0, 0, .31*i))
            else:
                g.loft(x, .12, [(0, .08, .61, 0, 0), (1.17, .08, .48, 0, .08),
                                 (1.42, .065, .33, 0, .13)], 2)
    for i in range(3):
        x = .72 + .25*i
        length = .8 if collapsed else 1.44 + .12*i
        y = -1.48 - length*.5
        g.box(x, y, 0, .18, length, .15, 1, (0, 0, .12*i if collapsed else 0))
        if powered:
            g.box(x, y, .15, .055, length*.84, .023, glass)
    rng = random.Random(806)
    if collapsed:
        for i in range(19):
            x, y = rng.uniform(.65, 2.75), rng.uniform(-2.95, 1.55)
            r = rng.uniform(.09, .28)
            g.loft(x, y, [(0, r, r*.68, 0, 0), (r*.8, r*.52, r*.42, .05, .02)],
                   i % 3, 3 + i % 3, (0, 0, rng.uniform(-3, 3)))
    if state == 'Burning':
        for x, y, z, height in ((2.0, .3, .4, 2.55), (2.27, -.4, .1, 2.24),
                                (1.54, -.67, 1.18, 1.73), (.93, -1.02, 1.54, 1.4),
                                (.78, -2.46, .16, 1.28), (1.24, -2.72, .16, .89)):
            g.loft(x, y, [(z, .31, .24, 0, 0), (z+height*.48, .22, .19, .08, .04),
                          (z+height, .025, .02, .27, .09)], 7, 6)
            g.loft(x, y-.17, [(z, .15, .11, 0, 0),
                              (z+height*.65, .018, .02, .11, 0)], 8, 5)
        for i in range(5):
            z = 2.45 + i*.31
            r = .27 + i*.09
            g.loft(2.15+i*.19, .42, [(z, r*.62, r*.6, 0, 0),
                                     (z+r*.45, r, r*.83, .07, .03),
                                     (z+r, r*.63, r*.58, .15, .09)], 9, 7)
    return g


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    materials = []
    for name, rgb, emission in PALETTE:
        mat = bpy.data.materials.new('CITY_' + name)
        mat.diffuse_color = (*rgb, 1)
        mat.use_nodes = True
        shader = mat.node_tree.nodes.get('Principled BSDF')
        shader.inputs['Base Color'].default_value = (*rgb,1)
        shader.inputs['Emission Color'].default_value = (*rgb,1)
        shader.inputs['Emission Strength'].default_value = emission
        materials.append(mat)
    for i, family in enumerate(FAMILIES):
        for j, state in enumerate(STATES):
            if family == 'PowerRelay' and state == 'Burning':
                continue
            name = f'CITY_{i+1:02d}_{family}_{state}'
            asset = bpy.data.collections.new(name)
            g = power_relay(state) if family == 'PowerRelay' else building(i,state)
            if state == 'Unpowered' and family != 'PowerRelay':
                powered = building(i, 'Lit')
                assert g.vertices == powered.vertices and g.faces == powered.faces
                g.slots = [3 if slot in (4, 5) else slot for slot in g.slots]
            g.vertices = [vertex * BUILDING_SCALE for vertex in g.vertices]
            model = g.create(name,asset,materials)
            model.asset_mark()
            model.asset_data.description = f'{family}, {state}. Single mesh, ground pivot, front -Y.'
            if state in ('Collapsed', 'Unpowered'):
                used = {p.material_index for p in model.data.polygons}
                assert not any(PALETTE[slot][2] for slot in used)
            instance = bpy.data.objects.new(name+'_Preview',None)
            instance.instance_type = 'COLLECTION'
            instance.instance_collection = asset
            instance.location = Vector(((i-2.5)*7.4,(1.5-j)*12,0)) * BUILDING_SCALE
            scene.collection.objects.link(instance)
    assert sum(o.type == 'MESH' and o.asset_data is not None
               for o in bpy.data.objects) == len(FAMILIES) * len(STATES) - 1
    scene.world = bpy.data.worlds.new('Studio')
    scene.world.color = (.12,.12,.12)
    bpy.ops.object.camera_add(location=Vector((12,-42,52)) * BUILDING_SCALE)
    cam = bpy.context.object
    cam.rotation_euler = (Vector((0,0,2.6)) * BUILDING_SCALE - cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.type = 'ORTHO'
    cam.data.ortho_scale = 57 * BUILDING_SCALE
    cam.data.clip_end *= BUILDING_SCALE
    scene.camera = cam
    for location, power, size in [((-12,-12,24),6500,18),((13,12,23),5500,15)]:
        bpy.ops.object.light_add(type='AREA',location=Vector(location) * BUILDING_SCALE)
        light = bpy.context.object
        light.rotation_euler = (-light.location).to_track_quat('-Z','Y').to_euler()
        light.data.energy = power * BUILDING_SCALE ** 2
        light.data.size = size * BUILDING_SCALE
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = 1800
    scene.render.resolution_y = 1630
    scene.render.resolution_percentage = 100
    scene.render.filepath = str(ROOT/'Previews'/'PlanetaryCity_BuildingAssets.png')
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Libraries'/'PlanetaryCity_Buildings.blend'), compress=True)
    if '--skip-preview' not in sys.argv:
        bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    main()
