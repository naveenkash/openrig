"""Knobs, switches and lamps. Each is drawn on a 100 px square and shot many
times at once: one picture holds every position, all under the same light."""
import math

import bpy

import materials as m
import parts as p
from studio import PX

SWEEP = 270
FRAMES = 101
COLUMNS = 11


def flutes(count, depth):
    """Scallops cut into a round edge."""
    return lambda a: 1 - depth * (0.5 + 0.5 * math.cos(count * a)) ** 2


def knurl(count, depth):
    return lambda a: 1 - depth * abs(2 * ((a * count / (2 * math.pi)) % 1) - 1)


def pointer(top, bottom, width, near, material, thick=2.0):
    p.slab(-width / 2, -top, width, top - bottom, near, near + thick, width / 2, material, 0.4)


def amp(cap="#e2e4e6"):
    """A ribbed black knob with a broad spun-metal cap, its mark engraved in the cap."""
    black = m.plastic("#17171a", 0.4, 0.15)
    p.turned(0, 0, [(49, 0), (49.3, 2), (48.6, 3.6), (44, 5)], black, 200)
    p.shaped(0, 0, [(46.5, 4, 1), (45.4, 34, 1), (43.6, 37.5, 0.8), (41, 39, 0.3), (36.4, 39, 0), (36, 37, 0), (35.4, 37, 0)], flutes(30, 0.1), black, sides=600)
    p.turned(0, 0, [(35.2, 37), (35, 40.4), (34, 41.6), (3, 41), (0.01, 41)], m.spun(cap, 0.24), 160)
    pointer(31, 12, 3.6, -41.9, m.plastic("#141210", 0.5), 1.4)


def chrome():
    """A knurled metal knob with a polished dome."""
    p.shaped(0, 0, [(49, 0, 1), (49, 24, 1), (47.6, 26, 0.6), (44, 27, 0), (40, 27, 0)], knurl(72, 0.05), m.metal("#c9ccd1", 0.2), sides=864)
    dome = [(39.4, 27), (39, 30)] + [(38 * math.cos(a) + 0.01, 31 + 7 * math.sin(a)) for a in [math.pi / 2 * i / 24 for i in range(25)]]
    p.turned(0, 0, dome, m.metal("#e4e6e9", 0.1), 160)
    line = p.slab(-3.4, -47.5, 6.8, 36, -40, -20, 2, m.plastic("#08080a", 0.35), 0.3)
    line.name = "line"


def pedal():
    """A moulded black knob with coarse ribs and a dished top."""
    black, white = m.plastic("#161618", 0.36, 0.2), m.plastic("#ffffff", 0.4)
    p.shaped(0, 0, [(49.2, 0, 1), (47, 30, 1), (45.5, 33, 0.7), (42.5, 34.5, 0.2), (39.5, 34.5, 0), (38.5, 33.6, 0), (20, 32, 0), (0.5, 31.6, 0)], flutes(24, 0.08), black, sides=480)
    pointer(44.5, 5, 6.4, -35.6, white, 5)


def cream():
    """A chicken-head pointer in aged ivory, on its nut."""
    ivory = m.plastic("#efe4c4", 0.34, 0.35)
    p.turned(0, 0, [(28, 0), (28, 1.5), (26, 2), (0.01, 2)], m.metal("#a9adb3", 0.25), 64)
    half = [(0, -49), (3, -48), (5.5, -42), (11, -20), (18.5, -14), (22, -6), (22.5, 0), (21, 7), (17, 13), (12.5, 17), (10.5, 28), (8, 32.5), (0, 34)]
    outline = half + [(-x, y) for x, y in half[-2:0:-1]]
    p.extruded(p.smooth(outline), -30, -3, ivory, 4.5, 6)
    # The ridge along the top narrows to the point.
    p.extruded(p.smooth([(0, -46), (3.4, -36), (6.5, 0), (6, 26), (0, 30), (-6, 26), (-6.5, 0), (-3.4, -36)]), -35, -26, ivory, 3, 5)
    pointer(43, 4, 2.8, -35.7, m.plastic("#1a130b", 0.5), 3)
    p.turned(0, 22, [(2.2, 0), (0.01, 0)], m.plastic("#0c0905", 0.6), 24, -35.4)


def rack():
    """An anodised studio knob: fine knurl, spun face. Its lit mark is the interface's, in the unit's colour."""
    dark = m.metal("#3b3e45", 0.3)
    p.shaped(0, 0, [(49, 0, 1), (49, 26, 1), (47, 29, 0.4), (43, 30, 0), (38, 30, 0)], knurl(96, 0.045), dark, sides=1152)
    p.turned(0, 0, [(38, 30), (37.6, 32.5), (36.4, 33.6), (2, 32.8), (0.01, 32.8)], m.spun("#5a5e66", 0.3), 160)
    p.slab(-3.4, -47, 6.8, 36, -34.2, -20, 3, m.plastic("#050506", 0.5), 0.3)


KNOBS = {"amp": amp, "gold": lambda: amp("#f6cc86"), "chrome": chrome, "pedal": pedal, "cream": cream, "rack": rack}


SMALLER = 0.94  # a knob seen at a slant needs room in its square: the interface draws the square larger by as much
SLANT = 8  # degrees


# Seen from in front, a flat metal cap mirrors the bright top of the room and
# burns out: on a pedal it is a darker metal.
IN_FRONT = {"amp": lambda: amp("#8b8e93"), "gold": lambda: amp("#ad8f62")}


def strip(kind, tilt=0):
    """Every position of a knob, a turn of the sweep apart, in rows of COLUMNS."""
    (IN_FRONT.get(kind, KNOBS[kind]) if tilt < 0 else KNOBS[kind])()
    made = list(bpy.context.collection.objects)
    for i in range(FRAMES):
        turn = math.radians(-SWEEP / 2 + SWEEP * i / (FRAMES - 1))
        holder = bpy.data.objects.new("turn", None)
        bpy.context.collection.objects.link(holder)
        for obj in made:
            copy = obj.copy()
            copy.parent = holder
            bpy.context.collection.objects.link(copy)
        holder.rotation_euler = (0, turn, 0)
        holder.scale = (SMALLER,) * 3
        holder.location = ((i % COLUMNS * 100 + 50) * PX, 0, -(i // COLUMNS * 100 + 50) * PX / math.cos(math.radians(tilt)))
    for obj in made:
        bpy.data.objects.remove(obj)
    return COLUMNS * 100, math.ceil(FRAMES / COLUMNS) * 100


def hexagon(x, y, r, turn=0):
    return [(x + r * math.cos(math.radians(60 * i + turn)), y + r * math.sin(math.radians(60 * i + turn))) for i in range(6)]


def toggles():
    """A bat-handle switch, down then up, each on 52 x 88."""
    steel = m.metal()
    for i, lean in enumerate((1, -1)):
        x, y = 26 + 52 * i, 44
        p.turned(x, y, [(20.5, 0), (20.5, 1.2), (19.5, 2), (0.01, 2)], steel, 96)
        p.extruded(hexagon(x, y, 17.5), -7.5, -1.5, steel, 1.4)
        p.turned(x, y, [(10.8, 7), (10.8, 12), (9.8, 13), (7.4, 13), (6.8, 10), (0.01, 10)], steel, 64)
        bat = p.turned(0, 0, [(3.4, 0), (3.6, 10), (5.8, 36)] + [(6 * math.cos(a) + 0.01, 39 + 6 * math.sin(a)) for a in [math.pi / 2 * k / 12 for k in range(13)]], m.metal("#e3e5e8", 0.1), 64)
        bat.location = (x * PX, -8 * PX, -y * PX)
        bat.rotation_euler = (lean * math.radians(46), 0, 0)
    return 104, 88


def footswitches():
    """A stomp switch, up then held down, each on 104 x 104."""
    steel = m.metal()
    for i, sunk in enumerate((0, 7)):
        x, y = 52 + 104 * i, 52
        p.turned(x, y, [(50, 0), (50, 1.5), (48.6, 2.6), (0.01, 2.6)], steel, 128)
        p.extruded(hexagon(x, y, 47), -13, -2, steel, 2.6)
        p.turned(x, y, [(34, 12), (34, 22), (32, 24), (28, 24), (26.6, 22), (26.6, 6), (0.01, 6)], steel, 96)
        dome = [(25.6, 6), (25.6, 30)] + [(25.6 * math.cos(a) + 0.01, 30 + 10 * math.sin(a)) for a in [math.pi / 2 * k / 24 for k in range(25)]]
        p.turned(x, y, dome, m.metal("#eceef0", 0.1), 128, sunk)
    return 208, 104


def jewels():
    """A faceted pilot lamp, dark then lit, each on 52 x 52."""
    steel = m.metal()
    for i in range(2):
        x, y = 26 + 52 * i, 26
        p.turned(x, y, [(25.5, 0), (25.5, 3), (24, 5.5), (20, 6.5), (18.6, 5)], steel, 96)
        lens = m.Shader("lens", m.srgb("#b3140a" if i else "#6a0f09"), 0.06, 0, 1)
        if i:
            lens.set("Emission Color", (1, 0.03, 0.01, 1))
            lens.set("Emission Strength", 0.75)
        gem = p.turned(x, y, [(18.6, 5), (17.4, 10), (11.5, 15), (5, 17.4), (0.01, 17.6)], lens.mat, 12)
        for face in gem.data.polygons:
            face.use_smooth = False
    return 104, 52


def rockers():
    """A rocker switch off then on, and one with a lamp in it off then on, each on 50 x 74."""
    black, white = m.plastic("#17181a", 0.36, 0.1), m.plastic("#e9e6de", 0.5)
    for i in range(4):
        x, on, lamp = 50 * i, i % 2, i >= 2
        p.frame((x + 2, 2, 46, 70), (x + 8, 9, 34, 56), -6, 4, 5, 2, black, 1.8, 4)
        p.slab(x + 7, 8, 36, 58, 7, 9, 1, m.rubber("#040404"), 0)
        face = lens(on) if lamp else black
        # Two faces that meet in a shallow V, rocked about their middle.
        pivot = bpy.data.objects.new("pivot", None)
        bpy.context.collection.objects.link(pivot)
        paddle = [p.slab(x + 9, 10, 32, 54, -7, 7, 2, face, 1.4, 4)]
        paddle.append(p.slab(x + 24, 17, 2, 12, -7.6, -6, 0.8, white, 0.1))
        paddle.append(p.turned(x + 25, 50, [(6, 7), (6, 7.5), (4.2, 7.5), (4.2, 7)], white, 48))
        pivot.location = ((x + 25) * PX, 0, -37 * PX)
        bpy.context.view_layer.update()
        for part in paddle:
            part.parent = pivot
            part.matrix_parent_inverse = pivot.matrix_world.inverted()
        pivot.rotation_euler = (math.radians(14 if on else -14), 0, 0)
    return 200, 74


def lens(lit):
    """Red moulding with a lamp behind it: brightest in the middle, where the bulb is."""
    s = m.Shader("lens", m.srgb("#c41a12" if lit else "#3a0705"), 0.34, 0, 0.12)
    if lit:
        coord, far = s.node("ShaderNodeTexCoord"), s.node("ShaderNodeVectorMath")
        far.operation = "DISTANCE"
        s.link(coord.outputs["Generated"], far.inputs[0])
        far.inputs[1].default_value = (0.5, 0.0, 0.62)
        s.to("Emission Color", s.ramp(far.outputs["Value"], (0.0, (1, 0.16, 0.08, 1)), (0.28, (0.85, 0.012, 0.006, 1)), (0.75, (0.16, 0.001, 0.001, 1))))
        s.set("Emission Strength", 0.6)
    return s.mat
