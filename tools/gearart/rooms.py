"""The rooms gear stands in, and the boards pedals stand on.

A room's floor is z = 0 and the gear stands on it at depth 0. Sizes here are
in Blender units (100 px); x runs from 0 to WIDE, d is the depth into the room.
"""
import math

import bpy

import cab
import materials as m
import parts as p
import studio

WIDE, HIGH, BELOW = 12, 6, 0.7  # the picture's size, and how much of it is floor in front of the gear
BACK = 13  # how far the far wall is
U = 100


def box(x, d, z, w, deep, h, material, r=0.02, bevel=0.02):
    return p.slab(x * U, -(z + h) * U, w * U, h * U, d * U, (d + deep) * U, r * U, material, bevel * U)


def courses(axes, size, tones, gap, rough, joint=0.02, offset=0.5, bump=0.5, grain=None, coat=0.0):
    """Boards, bricks, blocks and tiles: rows of pieces, no two quite one colour.
    `axes` says which way a row runs and which way rows stack; `grain` streaks each piece along its length."""
    s = m.Shader("courses", m.srgb(tones[0]), rough, 0.0, coat)
    coord, split, join = s.node("ShaderNodeTexCoord"), s.node("ShaderNodeSeparateXYZ"), s.node("ShaderNodeCombineXYZ")
    s.link(coord.outputs["Object"], split.inputs[0])
    s.link(split.outputs[axes[0]], join.inputs["X"])
    s.link(split.outputs[axes[1]], join.inputs["Y"])

    def bricks(a, b, mortar):
        n = s.node("ShaderNodeTexBrick", Scale=1.0, Mortar_Size=joint, Mortar_Smooth=0.35, Bias=0.0, Brick_Width=size[0], Row_Height=size[1])
        n.offset = offset
        for socket, colour in (("Color1", a), ("Color2", b), ("Mortar", mortar)):
            n.inputs[socket].default_value = colour
        s.link(join.outputs[0], n.inputs["Vector"])
        return n.outputs[0]

    white, black = (1, 1, 1, 1), (0, 0, 0, 1)
    chance = bricks(white, black, (0.5, 0.5, 0.5, 1))
    face = s.ramp(chance, *[(i / (len(tones) - 1), m.srgb(t)) for i, t in enumerate(tones)])
    raised = bricks(white, white, black)
    if grain:
        # Each piece is cut from another part of the tree.
        shift = s.node("ShaderNodeVectorMath")
        shift.operation = "MULTIPLY_ADD"
        s.link(chance, shift.inputs[0])
        shift.inputs[1].default_value = (37, 19, 0)
        s.link(join.outputs[0], shift.inputs[2])
        for scale, stretch, stops in ((1.0, (0.35, 5, 1), ((0.3, 0.62), (0.62, 1.12))), (1.0, (1.1, 34, 1), ((0.32, 0.7), (0.6, 1.08)))):
            mapping, noise = s.node("ShaderNodeMapping"), s.node("ShaderNodeTexNoise", Scale=scale, Detail=8.0, Roughness=0.62, Distortion=0.7)
            mapping.inputs["Scale"].default_value = stretch
            s.link(shift.outputs[0], mapping.inputs[0])
            s.link(mapping.outputs[0], noise.inputs["Vector"])
            face = s.blend("MULTIPLY", face, s.ramp(noise.outputs[0], *stops), grain)
        # Growth rings, cut through lengthwise: long loops, wandering as they do in a real board.
        mapping, rings = s.node("ShaderNodeMapping"), s.node("ShaderNodeTexWave", Scale=1.0, Distortion=7.0, Detail=3.0, Detail_Scale=0.8, Detail_Roughness=0.6)
        rings.bands_direction = "Y"
        mapping.inputs["Scale"].default_value = (0.16, 2.2, 1)
        s.link(shift.outputs[0], mapping.inputs[0])
        s.link(mapping.outputs[0], rings.inputs["Vector"])
        face = s.blend("MULTIPLY", face, s.ramp(rings.outputs[1], (0.0, 0.8), (0.4, 1.0), (1.0, 1.04)), grain)
        s.bump(noise.outputs[0], 0.12, 0.01)
    else:
        face = s.blend("MULTIPLY", face, s.ramp(s.noise(7, 8, rough=0.7), (0.3, 0.72), (0.65, 1.08)), 1)
        s.bump(s.noise(22, 6, rough=0.7), 0.25 if coat == 0 else 0.0, 0.02)
    stain = s.ramp(s.noise(0.45, 7, rough=0.65), (0.33, 0.62), (0.6, 1.0))
    s.to("Base Color", s.blend("MULTIPLY", s.blend("MIX", m.srgb(gap), face, raised), stain, 1))
    s.bump(raised, bump, 0.04)
    s.to("Roughness", s.ramp(s.noise(1.3, 7, rough=0.7), (0.3, rough * 0.7), (0.7, min(1, rough * 1.4))))
    return s.mat


def planks(*tones, rough=0.36, length=6.5, width=0.62):
    return courses(("Y", "X"), (length, width), tones, "#0d0906", rough, 0.008, 0.37, 0.35, grain=0.9, coat=0.12)


def ground(material):
    data = p.mesh("floor", lambda bm: bm.faces.new([bm.verts.new(v) for v in ((-14, -30, 0), (26, -30, 0), (26, 30, 0), (-14, 30, 0))]))
    data.data.materials.append(material)


def wall(material, d=BACK):
    data = p.mesh("wall", lambda bm: bm.faces.new([bm.verts.new(v) for v in ((-14, d, 0), (26, d, 0), (26, d, 22), (-14, d, 22))]))
    data.data.materials.append(material)


def curtain(colour, d=BACK - 0.8, fold=0.62):
    """Heavy cloth hung in uneven folds down to the floor."""

    def build(bm):
        rows = []
        for z in (-0.1, 0.4, 1.2, 3, 6, 16):
            row = []
            for i in range(1401):
                x = -10 + 32 * i / 1400
                wave = math.sin(x * 2 * math.pi / fold + 1.6 * math.sin(x * 0.83)) + 0.35 * math.sin(x * 4.1 + 0.5 * z)
                row.append(bm.verts.new((x, d + 0.3 * wave * (1 - 0.02 * z), z + 0.02 * wave)))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for i in range(1400):
                bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))

    s = m.Shader("velvet", m.srgb(colour), 0.9)
    s.set("Sheen Weight", 0.25)
    s.set("Sheen Tint", m.srgb(colour))
    s.bump(s.noise(30, 4), 0.2, 0.01)
    p.finish(p.mesh("curtain", build), s.mat)


def plain(colour, rough=0.9, bump=0.3):
    s = m.Shader("plain", m.srgb(colour), rough)
    s.bump(s.noise(26, 6, rough=0.7), bump, 0.02)
    m.aged(s, m.srgb(colour), 0.12, 2)
    return s.mat


def light(kind, at, target, power, colour, size=0.6, cone=50):
    from mathutils import Vector

    data = bpy.data.lights.new(kind, "SPOT" if kind == "spot" else "AREA")
    data.energy, data.color = power, colour
    if kind == "spot":
        data.spot_size, data.spot_blend, data.shadow_soft_size = math.radians(cone), 0.75, size
    else:
        data.size = size
    obj = bpy.data.objects.new(kind, data)
    obj.location = at
    obj.rotation_euler = (Vector(target) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(obj)


WARM, WHITE, COOL = (1, 0.72, 0.42), (1, 0.93, 0.84), (0.6, 0.76, 1)


def pool(power=5200, colour=WHITE, wash=1300, wash_colour=WARM):
    """The lamp over the gear, and light running up the wall behind it."""
    light("spot", (6, -5, 15), (6, 3, 0), power, colour, 0.8, 62)
    light("spot", (1, 3, 12), (2, BACK, 3), wash, wash_colour, 0.5, 60)
    light("spot", (11, 3, 12), (10, BACK, 3), wash, wash_colour, 0.5, 60)
    light("area", (6, -14, 10), (6, 5, 1), power * 0.12, COOL, 9)


def case(x, d, w=3.0, h=1.7):
    """A road case: black laminate between aluminium edges, with ball corners and butterfly latches."""
    skin, edge = m.painted("#141517", 0.42, 3, 0.2), m.metal("#a4a9b0", 0.32)
    z = 0.32
    box(x, d, z, w, 1.8, h, skin, 0.03)
    for zz in (z, z + h * 0.62, z + h * 0.62 + 0.09, z + h):
        box(x - 0.03, d - 0.03, zz - 0.04, w + 0.06, 0.08, 0.08, edge, 0.01, 0.01)
        for side in (x - 0.03, x + w - 0.05):
            box(side, d - 0.03, zz - 0.04, 0.08, 1.86, 0.08, edge, 0.01, 0.01)
    for side in (x - 0.03, x + w - 0.05):
        box(side, d - 0.03, z, 0.08, 0.08, h, edge, 0.01, 0.01)
        for zz in (z, z + h):
            ball = p.turned(side * U + 4, -zz * U, [(13 * math.cos(a) + 0.01, 13 * math.sin(a)) for a in [math.pi / 2 * i / 10 for i in range(11)]], edge, 32, (d + 0.02) * U)
            ball.name = "ball"
    for lx in (x + w * 0.25, x + w * 0.75):
        box(lx - 0.2, d - 0.05, z + h * 0.62 - 0.17, 0.4, 0.05, 0.4, edge, 0.04, 0.01)
        box(lx - 0.09, d - 0.1, z + h * 0.62 - 0.05, 0.18, 0.06, 0.16, m.metal("#54575c", 0.4), 0.06, 0.01)
    box(x + w / 2 - 0.3, d - 0.05, z + 0.35, 0.6, 0.05, 0.36, m.metal("#54575c", 0.4), 0.04, 0.01)
    for wx in (x + 0.3, x + w - 0.3):
        p.turned(wx * U, -0.16 * U, [(16, -8), (16, 8), (6, 8.5), (0.01, 9)], m.rubber(), 32, (d + 0.4) * U)


def lamp(x, d, height=3.7):
    """A floor lamp with a linen shade, lit."""
    brass = m.metal("#caa25a", 0.3)
    p.tube([(x * U, 0, d * U), (x * U, -height * U, d * U)], 3, brass)
    box(x - 0.55, d - 0.5, 0, 1.1, 1.0, 0.09, brass, 0.4)
    shade = m.Shader("shade", m.srgb("#8a6a40"), 0.9)
    # The bulb is in its middle: linen glows there and falls off to the rims and the sides.
    coord, split = shade.node("ShaderNodeTexCoord"), shade.node("ShaderNodeSeparateXYZ")
    shade.link(coord.outputs["Generated"], split.inputs[0])
    dark, lit = (0.16, 0.05, 0.012, 1), (1, 0.5, 0.19, 1)
    tall = shade.ramp(split.outputs["Z"], (0.0, 0.75), (0.35, 1.0), (1.0, 0.3))
    wide = shade.ramp(split.outputs["X"], (0.03, dark), (0.5, lit), (0.97, dark))
    linen = shade.ramp(shade.noise(24, 3, (1, 1, 6)), (0.3, 0.8), (0.7, 1.05))
    shade.to("Emission Color", shade.blend("MULTIPLY", shade.blend("MULTIPLY", wide, tall, 1), linen, 1))
    shade.set("Emission Strength", 0.5)

    def build(bm):
        rings = [[bm.verts.new((x + r * math.cos(a), d + r * math.sin(a), z)) for a in [2 * math.pi * i / 64 for i in range(64)]] for r, z in ((0.95, height - 0.4), (0.62, height + 0.9))]
        for i in range(64):
            bm.faces.new((rings[0][i], rings[0][(i + 1) % 64], rings[1][(i + 1) % 64], rings[1][i]))

    p.finish(p.mesh("shade", build), shade.mat)
    light("spot", (x, d, height + 0.6), (x, d, 0), 260, WARM, 0.4, 120)


def stack(x, d, look, scale=0.78):
    """A spare cab against the wall."""
    before = set(bpy.data.objects)
    g = {"box": (0, 0, 500, 500), "front": (20, 20, 460, 460), "grille": (20, 20, 460, 460)}
    cab.build("", look, g, {"script": None, "block": None}, 5, badge=False)
    holder = bpy.data.objects.new("stack", None)
    bpy.context.collection.objects.link(holder)
    for obj in set(bpy.data.objects) - before - {holder}:
        obj.parent = holder
    holder.scale = (scale,) * 3
    holder.location = (x, d, (5 + 0.3) * scale)
    box(x + 0.3, d + 0.5, 0.5, 3.2, 0.1, 3, m.plastic("#060607", 0.9))


BLACK_CAB = {"body": "#19191b", "piping": "#c9c2ae", "grille": "#2c2b29", "logo": "block"}
TAN_CAB = {"body": "#8c6236", "piping": "#e9dab6", "grille": "#a18655", "logo": "script", "panel": "gold"}


def studio_room():
    ground(planks("#8f6238", "#a87646", "#7d5431", "#b8854f"))
    wall(plain("#25262a", 0.95))
    felt = m.Shader("felt", m.srgb("#34363d"), 0.95)
    felt.bump(felt.noise(60, 4), 0.3, 0.01)
    slat, dark = planks("#7a4f2b", "#8d5e35", length=30, width=0.9), m.plastic("#0b0a0a", 0.9)
    for i in range(3):
        box(3.2 + i * 1.95, BACK - 0.22, 0.5, 1.85, 0.22, 9, felt.mat, 0.05, 0.07)
    for start in (-3.4, 9.2):
        box(start, BACK - 0.1, 0.3, 6.4, 0.1, 12, dark)
        for i in range(22):
            box(start + i * 0.29, BACK - 0.32, 0.3, 0.16, 0.24, 12, slat, 0.01, 0.015)
    box(-14, BACK - 0.4, 0, 40, 0.1, 0.3, m.painted("#101012", 0.5))
    case(-1.7, 8)
    lamp(12.9, 9.5)
    pool()


def booth():
    s = m.Shader("carpet", m.srgb("#3b3d44"), 0.97)
    s.bump(s.noise(38, 6, rough=0.8), 0.9, 0.05)
    s.to("Base Color", s.ramp(s.noise(30, 5, rough=0.8), (0.3, m.srgb("#3a3d44")), (0.7, m.srgb("#7a7f8b"))))
    ground(s.mat)
    foam = m.Shader("foam", m.srgb("#54575e"), 0.95)
    foam.bump(foam.noise(70, 3), 0.3, 0.01)

    def build(bm):
        size = 0.5
        for i in range(-6, 32):
            for j in range(0, 24):
                x, z = i * size, j * size
                base = [bm.verts.new((x + a * size, BACK, z + b * size)) for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))]
                tip = bm.verts.new((x + size / 2, BACK - 0.36, z + size / 2))
                for k in range(4):
                    bm.faces.new((base[k], base[(k + 1) % 4], tip))

    p.finish(p.mesh("foam", build), foam.mat, smooth=False)
    raking(11000, (1, 0.86, 0.7))
    pool(9000, WHITE, 3500, (1, 0.86, 0.7))


def live():
    ground(planks("#a8672f", "#bd7a3c", "#935526", "#c98a4a"))
    wall(plain("#100c09", 0.95))
    timber = [planks(*t, length=40, width=1.3) for t in (("#8a5a31", "#9c6a3d"), ("#6d4425", "#7d5230"), ("#a3713f", "#b17d49"))]
    x, i = -3.0, 0
    while x < 16:
        w = (0.5, 0.32, 0.62, 0.4)[i % 4]
        box(x, BACK - (0.5, 0.3, 0.62, 0.42)[(i * 3) % 4], 0.2, w, 0.4, 12, timber[(i * 7) % 3], 0.01, 0.02)
        x, i = x + w + 0.13, i + 1
    stack(12.0, 9.2, TAN_CAB, 0.66)
    pool(5600, WHITE, 1900)


def big_studio():
    ground(planks("#c79f6d", "#d6b07f", "#b98f5e", "#dcbc90", rough=0.28))
    wall(plain("#5b5852", 0.9))
    panel = [plain(c, 0.85, 0.15) for c in ("#a39b8c", "#968e80", "#aca596")]
    for i in range(9):
        box(-4 + i * 2.35, BACK - 0.5 - 0.25 * (i % 2), 0.6, 2.2, 0.4, 12, panel[(i * 5) % 3], 0.02, 0.05)
    # A diffuser of deep wooden wells either side.
    wood = planks("#7d5a37", "#8f6a43", length=20, width=0.8)
    for start in (-0.9, 10.6):
        for i, deep in enumerate((0.2, 0.7, 0.45, 0.95, 0.3, 0.8, 0.5)):
            box(start + i * 0.32, BACK - 0.8 - deep, 1.0, 0.3, deep + 0.2, 7, wood, 0.01, 0.02)
    pool(6400, (1, 0.97, 0.92), 2400, (1, 0.88, 0.72))


def garage():
    s = m.Shader("concrete", m.srgb("#77756f"), 0.6)
    s.to("Base Color", s.ramp(s.noise(1.5, 9, (1, 0.32, 1), rough=0.72), (0.3, m.srgb("#55534e")), (0.52, m.srgb("#77746d")), (0.7, m.srgb("#8b8880"))))
    s.bump(s.noise(9, 9, rough=0.75), 0.25, 0.02)
    s.to("Roughness", s.ramp(s.noise(1.0, 6, (1, 0.3, 1)), (0.36, 0.22), (0.56, 0.7)))
    ground(s.mat)
    wall(courses(("X", "Z"), (1.9, 0.92), ("#8d9094", "#a1a4a6", "#7f8286"), "#55575a", 0.75, 0.03, bump=0.8))
    steel, oak = m.metal("#6d7076", 0.45), planks("#8a6a44", "#9b7950", length=20, width=0.5)
    for x in (-1.4, 1.6):
        for d in (10.4, 11.8):
            box(x, d, 0, 0.1, 0.1, 7, steel)
    card, tape, tin = plain("#8a6d4c", 0.95, 0.15), m.painted("#a58d62", 0.4), m.metal("#8b8f95", 0.35)
    for z, paint in ((1.0, "#3c4f5e"), (3.0, "#6d3a2c"), (5.0, "#4c5243")):
        box(-1.5, 10.3, z, 3.3, 1.7, 0.12, oak)
        # A taped-up carton, and tins of paint beside it.
        box(-1.15, 10.7, z + 0.12, 1.25, 1, 0.8, card, 0.02, 0.03)
        box(-0.62, 10.69, z + 0.12, 0.16, 1.02, 0.805, tape, 0.005, 0.03)
        for at, scale in ((0.62, 1.0), (1.22, 0.8)):
            can = p.turned(0, 0, [(0.01, 0), (24, 0), (26, 2), (26, 5), (25, 6), (25, 54), (26, 55), (26, 60), (0.01, 60)], tin, 64)
            label = p.turned(0, 0, [(25.3, 12), (25.3, 48)], m.painted(paint, 0.5, at), 64)
            for part in (can, label):
                part.rotation_euler, part.location, part.scale = (math.radians(-90), 0, 0), (at, 11.1, z + 0.12), (scale,) * 3
    case(11.2, 9)
    light("spot", (6, -4, 15), (6, 4, 0), 5200, (0.92, 0.97, 1), 0.6, 66)
    light("spot", (6, 5, 14), (6, BACK, 3), 2200, (0.9, 0.96, 1), 0.6, 90)
    light("area", (6, -14, 10), (6, 5, 1), 700, WARM, 9)


def club():
    ground(planks("#3c3330", "#4a3f3a", "#2f2826", rough=0.3))
    wall(plain("#19161c", 0.85))
    curtain("#211c26", fold=0.8)
    shell, colours = m.powder("#141416"), ((1, 0.1, 0.35), (1, 0.55, 0.12), (0.12, 0.35, 1))
    p.tube([(-500, -640, 1000), (1700, -640, 1000)], 9, m.metal("#5d6167", 0.4))
    for i, x in enumerate((0.6, 6, 11.4)):
        can = p.turned(0, 0, [(34, -30), (42, 0), (42, 62), (38, 62), (36, 10)], shell, 48)
        can.location, can.rotation_euler = (x, 9.9, 5.75), (math.radians(28), 0, 0)
        lens = p.turned(0, 0, [(36, 40), (0.01, 40)], m.glow("#%02x%02x%02x" % tuple(round(255 * v**0.45) for v in colours[i]), 7), 48)
        lens.location, lens.rotation_euler = can.location, can.rotation_euler
        light("spot", (x, 8.0, 12), (x, BACK - 1, 1.2), 4200, colours[i], 0.3, 40)
        light("spot", (x, 6, 13), (x * 0.8 + 1.2, 1, 0), 1900, colours[i], 0.3, 34)
    stack(-1.2, 8.6, BLACK_CAB, 0.7)
    pool(2600, WHITE, 0)


def raking(power=6000, colour=WHITE):
    """A lamp low at the side, so folds and foam throw shadows."""
    light("spot", (-5, 5, 9), (6, BACK, 2.6), power, colour, 0.25, 75)


def hall():
    ground(planks("#a8713a", "#b57d44", "#9a6531", rough=0.16, width=0.42))
    curtain("#8a1b20", fold=1.05)
    raking(9000)
    pool(5600, WHITE, 500, (1, 0.8, 0.6))


def bathroom():
    ground(courses(("X", "Y"), (1.5, 1.5), ("#7f878a", "#8f979a", "#737b7e"), "#3c4042", 0.25, 0.02, 0.0, 0.4, coat=0.4))
    wall(courses(("X", "Z"), (1.5, 0.75), ("#dfe7e6", "#e9efee", "#d3dcdb"), "#8b9493", 0.12, 0.018, 0.5, 0.7, coat=0.8))
    trim = m.painted("#33504f", 0.2, 1, 0.8)
    box(-14, BACK - 0.06, 5.2, 40, 0.1, 0.22, trim, 0.02, 0.04)
    pipe = m.metal("#b98a5e", 0.25)
    for x in (12.3, 12.75):
        p.tube([(x * U, 0, 1280), (x * U, -1200, 1280)], 6, pipe)
    light("spot", (6, -5, 15), (6, 4, 0), 3600, (0.95, 1, 0.98), 1.2, 74)
    light("area", (6, 5, 11), (6, BACK, 2), 700, (0.93, 1, 0.98), 5)
    light("area", (6, -14, 10), (6, 5, 1), 500, COOL, 9)


def tunnel():
    s = m.Shader("wet", m.srgb("#4a443d"), 0.5)
    s.to("Base Color", s.ramp(s.noise(1.6, 9, (1, 0.3, 1), rough=0.72), (0.3, m.srgb("#26221e")), (0.68, m.srgb("#5d554b"))))
    s.to("Roughness", s.ramp(s.noise(0.9, 5, (1, 0.3, 1)), (0.42, 0.05), (0.56, 0.75)))
    s.bump(s.noise(7, 9, rough=0.75), 0.4, 0.03)
    ground(s.mat)
    wall(courses(("X", "Z"), (0.96, 0.34), ("#6d3f2e", "#83503a", "#55322a", "#8f5f45", "#4a2c26"), "#2a2420", 0.85, 0.03, bump=1.0))
    iron = m.metal("#54443a", 0.6)
    p.tube([(-500, -520, 1240), (1700, -520, 1240)], 16, iron)
    p.tube([(-500, -470, 1260), (1700, -470, 1260)], 6, m.rubber())
    for x in (1.5, 10.5):
        bulb = p.turned(x * U, -4.1 * U, [(20 * math.cos(a) + 0.01, 26 * math.sin(a)) for a in [math.pi / 2 * i / 12 for i in range(13)]], m.glow("#ffb765", 9), 48, 1270)
        bulb.name = "bulb"
        light("spot", (x, BACK - 0.9, 4.9), (x, BACK - 0.2, 0), 420, WARM, 0.15, 150)
    pool(4200, WHITE, 380, WARM)


# The engine's rooms in its order (room0 to room7), after the studio gear stands in otherwise.
ROOMS = [booth, live, big_studio, garage, club, hall, bathroom, tunnel]


def expose(stops):
    bpy.context.scene.view_settings.exposure = stops


def view(name):
    """Builds a room and points the camera at it; answers with the picture's size in pixels."""
    studio.world(0.03, 0.3)
    studio_room() if name == "studio" else ROOMS[int(name[4:])]()
    expose({"studio": 1.05, "room0": -0.2, "room4": 1.9, "room5": 0.4, "room6": 0.2, "room7": 1.1}.get(name, 0.9))
    studio.camera(0, -(HIGH - BELOW) * U, WIDE * U, BELOW * U, 5.5 - (HIGH / 2 - BELOW))
    return WIDE * U, HIGH * U


def boards():
    """The floor pedals stand on, from straight above."""
    w, h = 1200, 600
    size = (WIDE, h / U)
    floor = p.mesh("boards", lambda bm: bm.faces.new([bm.verts.new(v) for v in ((-2, 0, 2), (14, 0, 2), (14, 0, -8), (-2, 0, -8))]))
    floor.data.materials.append(courses(("Z", "X"), (4.1, 0.8), ("#5b452f", "#8a6a48", "#6d5138", "#a3835f", "#776250", "#8b7356"), "#0b0705", 0.5, 0.006, 0.37, 0.4, grain=0.95, coat=0.04))
    studio.world(0.12, 0.2)
    light("spot", (3.5, -13, 3), (6, 0, -2.6), 5200, (1, 0.88, 0.7), 1.0, 62)
    light("area", (14, -9, -4), (6, 0, -3), 200, COOL, 5)
    expose(0.5)
    studio.camera(0, 0, w, h, 0)
    return size[0] * U, size[1] * U
