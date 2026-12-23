"""The cab room's microphones, their floor stand and the pair hung from the ceiling.
Generic kinds of mic, no maker's. A mic points up the page with its capsule at
(0, 0); a measurement down the page is positive, as everywhere here."""
import math

import materials as m
import parts as p

STEEL, BLACK, BRASS = "#c3c7cc", "#26282b", "#caa25a"


def finish(name):
    return {
        "steel": lambda: m.brushed(STEEL, 0.3, 2),
        "black": lambda: m.satin(BLACK),
        "brass": lambda: m.brushed(BRASS, 0.3, 5),
        "chrome": lambda: m.metal("#dfe2e6", 0.12),
        "rubber": m.rubber,
    }[name]()


def gauze(colour, radius, pitch=2.4, rows=True, wire=0.36):
    """Woven wire over something round: strands along it and, with `rows`, around it, open between."""
    s = m.Shader("gauze", m.srgb(colour), 0.28, 1.0)
    coord, split = s.node("ShaderNodeTexCoord"), s.node("ShaderNodeSeparateXYZ")
    s.link(coord.outputs["Object"], split.inputs[0])

    def calc(kind, *values):
        n = s.node("ShaderNodeMath")
        n.operation = kind
        for i, v in enumerate(values):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                s.link(v, n.inputs[i])
        return n.outputs[0]

    def strand(value, step):
        """How near the middle of a strand this is: 1 in the middle, 0 at its edge and between strands."""
        off = calc("ABSOLUTE", calc("SUBTRACT", calc("FRACT", calc("DIVIDE", value, step)), 0.5))
        return calc("MAXIMUM", calc("SUBTRACT", 1, calc("DIVIDE", off, wire / 2 + 0.06)), 0)

    # A turned part lies on its back until it is stood up, so round it is x and z, and along it is y.
    angle = calc("ARCTAN2", split.outputs["Z"], split.outputs["X"])
    count = max(12, round(2 * math.pi * radius / pitch))
    height = strand(calc("ADD", angle, 4), 2 * math.pi / count)
    if rows:
        height = calc("MAXIMUM", height, strand(calc("ADD", split.outputs["Y"], 9), pitch * 0.01))
    s.to("Alpha", calc("GREATER_THAN", height, 0.02))
    s.bump(height, 0.9, 0.006)
    return s.mat


def barrel(profile, material, sides=96, x=0, depth=0):
    """A part turned about the mic's length: (radius, how far down the page)."""
    obj = p.turned(0, 0, [(r, -y) for r, y in profile], material, sides)
    obj.rotation_euler = (-math.pi / 2, 0, 0)
    obj.location = (x * 0.01, depth * 0.01, 0)
    return obj


def tube(r, top, bottom, material, soft=1.4, **more):
    """A plain cylinder, closed at both ends, its edges eased."""
    turn = [math.pi / 2 * i / 6 for i in range(7)]
    foot = [(r - soft + soft * math.sin(a), bottom - soft + soft * math.cos(a)) for a in turn]
    head = [(r - soft + soft * math.cos(a), top + soft - soft * math.sin(a)) for a in turn]
    return barrel([(0.01, bottom), *foot, *head, (0.01, top)], material, **more)


def ball(r, squash, y, material, top=90, bottom=-90, **more):
    line = [math.radians(bottom + (top - bottom) * i / 32) for i in range(33)]
    return barrel([(max(0.01, r * math.cos(a)), y - r * squash * math.sin(a)) for a in line], material, **more)


def capsule(y, r=11):
    """The gold diaphragm behind the wire, face on."""
    p.turned(0, y, [(r + 2.4, 0), (r + 2.4, 2), (r, 2.6), (r, 1.2)], m.metal("#b9964e", 0.25), 64)
    p.turned(0, y, [(r, 1), (r * 0.4, 1.3), (0.01, 1.4)], m.metal("#f0c86a", 0.2), 64)


def basket(shape, colour, r, seam=None):
    """A wire head: `shape` is its outline, dark inside, with a hoop at the seam."""
    barrel(shape, gauze(colour, r))
    barrel([(a * 0.93, y) for a, y in shape], gauze("#4a4c50", r, 3.1, wire=0.3))
    if seam is not None:
        tube(r + 1, seam - 1.6, seam + 1.6, m.metal(colour, 0.2), 0.8)


def dome(r, top, bottom, round_top):
    """The outline of a head with a rounded top, from its foot up."""
    line = [math.pi / 2 * i / 14 for i in range(15)]
    return [(r, bottom), *[(max(0.01, r * math.cos(a) ** 0.8), top + round_top * (1 - math.sin(a))) for a in line]]


def switches(y, spread=6):
    for x in (-spread, spread):
        p.slab(x - 3.5, y - 2, 7, 4, -20.6, -10, 1, m.plastic("#0b0b0c", 0.5), 0.4)
        p.slab(x - 0.5, y - 1.4, 3, 2.8, -21.8, -12, 0.6, m.metal(), 0.3)


def dynamic(tail):
    barrel([(0.01, tail), (8.5, tail), (12, 25), (12, 22), (0.01, 22)], finish("black"))
    tube(14, 18, 26, finish("rubber"))
    tube(12.6, -20, 19, m.plastic("#08080a", 0.8))
    barrel([(14.8, 18), (14.8, -20)], gauze("#aeb2b8", 14.8, 3.1, rows=False, wire=0.46))
    for y in (-3, 16):
        tube(15.2, y - 1.4, y + 1.4, finish("steel"), 0.7)
    tube(15.4, -25, -17, finish("black"), 2.6)


def broad(tail):
    tube(17, -32, tail, finish("black"), 12)
    for i in range(13):
        tube(17.3, -22 + i * 4, -19.6 + i * 4, finish("steel") if i in (0, 12) else m.metal("#7c8086", 0.35), 0.7)
    tube(17.8, 31, 36, finish("steel"), 1)
    switches(54, 5)


def condenser(tail):
    barrel([(0.01, tail), (13, tail), (18.6, tail - 7), (19, tail - 12), (19, 27), (0.01, 27)], finish("brass"))
    tube(20, 25, 29, m.metal(BRASS, 0.2), 0.8)
    capsule(-5)
    basket(dome(19.6, -37, 25, 15), "#d9b368", 19.6, -3)
    p.slab(-8, 40, 16, 8, -20, -10, 2, m.painted("#15110a", 0.3), 0.6)
    switches(64)


def ribbon(tail, metal="steel", rows=True):
    tube(6, 74, tail, finish("black"))
    tube(8, 72, 78, finish(metal), 1)
    tube(12.6, -38, 48, m.plastic("#060607", 0.8), 6)
    p.slab(-1.6, -34, 3.2, 78, -9, -8.4, 0.3, m.metal("#e9ebee", 0.3), 0)
    shape = [(15.6, 48), *dome(15.6, -46, 40, 15)[1:]]
    barrel(shape, gauze(BRASS if metal == "brass" else "#9da1a8", 15.6, 3.4, rows=rows, wire=0.42))
    barrel([(0.01, 76), (10, 76), (15.6, 71), (16.2, 60), (16.2, 48), (0.01, 48)], finish(metal))
    for x in (-15.4, 15.4):
        p.tube([(x, 48, -2), (x, -34, -2)], 1.3, m.metal(BRASS if metal == "brass" else STEEL, 0.2))
    tube(16.8, 49, 54, finish("black"), 1)


def pencil(tail):
    tube(8, 7, tail, finish("steel"), 1)
    tube(8.5, -17, 8, finish("chrome"), 1)
    for y in (-7, -3, 1):
        tube(8.6, y, y + 1.9, m.plastic("#050506", 0.8), 0.2)
    ball(7.4, 0.35, -17, gauze("#b9bdc3", 7.4, 1.8), 90, 0)
    for y in (30, 34):
        tube(8.1, y, y + 0.9, m.plastic("#17181a", 0.7), 0.1)


def side(tail):
    p.extruded([(-10, tail), (-17, 44), (-17, -32), (-13, -37), (13, -37), (17, -32), (17, 44), (10, tail)], -9, 9, finish("black"), 4, 6)
    p.slab(-13.5, -32, 27, 46, -9.6, -7, 4, m.plastic("#060607", 0.8), 0)
    steel = m.metal("#a9adb4", 0.3)
    for i in range(9):
        p.tube([(-12.5 + i * 3.12, -31, -10.4), (-12.5 + i * 3.12, 13, -10.4)], 0.62, steel)
    for i in range(14):
        p.tube([(-13, -30.4 + i * 3.35, -10.9), (13, -30.4 + i * 3.35, -10.9)], 0.62, steel)
    p.piping(-13.5, -32, 27, 46, 4, 1.4, -10.4, finish("steel"))


def kick(tail):
    barrel([(0.01, tail), (9.5, tail), (12, 44), (0.01, 40)], finish("black"))
    ball(26.5, 1.5, 8, gauze("#a9adb3", 26.5, 2.5), 90, 0)
    ball(24.6, 1.5, 8, m.plastic("#0b0b0c", 0.95), 90, 0)
    barrel([(0.01, 47), (12, 47), (21, 37), (26, 22), (27, 8), (0.01, 8)], finish("steel"))
    tube(27.8, 4, 11, finish("black"), 1.6)


def broadcast(tail):
    tube(15, 12, tail, finish("black"), 3)
    foam = m.Shader("foam", m.srgb("#1b1b1d"), 0.95)
    foam.bump(foam.noise(60, 5, rough=0.8), 0.9, 0.02)
    barrel([(0.01, 18), (15, 18), (18.6, 14), *dome(19, -38, 6, 16)[1:]], foam.mat)
    tube(15.6, 18, 21.5, finish("steel"), 0.8)
    p.slab(-6, 34, 12, 16, -15.8, -8, 2, m.painted("#0c0c0d", 0.3), 0.6)


def warm(tail):
    p.slab(-20, 24, 40, tail - 24, -14, 14, 5, finish("black"), 3, 5)
    capsule(-5, 10)
    wire = m.metal("#a6a9ae", 0.28)
    for i in range(15):
        t = i / 14
        half = 19.5 - 5 * t
        p.tube([(-half, 21 - 58 * t, -12), (half, 21 - 58 * t, -12)], 0.55, wire)
    for i in range(13):
        t = i / 6 - 1
        p.tube([(19 * t, 21, -12.6), (14.4 * t, -37, -12.6)], 0.55, wire)
    p.tube([(-19.6, 22, -12), (-14.6, -36, -12), (-11, -39, -12), (11, -39, -12), (14.6, -36, -12), (19.6, 22, -12)], 1.9, finish("steel"))
    p.extruded([(-19, 22), (-14, -38), (14, -38), (19, 22)], 6, 10, m.plastic("#0a0a0b", 0.9), 1)
    p.slab(-20.6, 20.5, 41.2, 4, -14.6, 14, 1.5, finish("steel"), 1)
    p.turned(0, 42, [(4.8, 0), (4.6, 0.8), (3.4, 0.8), (3, 0.2), (0.01, 0.2)], finish("chrome"), 48, -14)
    p.slab(-10, 56, 20, 1.6, -14.4, -12, 0.6, finish("chrome"), 0.2)


def valve(tail):
    tube(18, 16, tail, finish("chrome"), 2)
    capsule(-9, 10)
    basket(dome(18, -42, 15, 18), "#c9ccd1", 18, -6)
    for y in (14, 92):
        tube(19, y, y + 5, finish("brass"), 1)
    p.slab(-6, 34, 12, 24, -19, -10, 6, finish("brass"), 0.8)
    p.slab(-4.4, 35.6, 8.8, 20.8, -19.4, -12, 4.4, m.plastic("#1a0c04", 0.2), 0.2)
    p.slab(-1.8, 41, 3.6, 11, -20, -19, 1.8, m.glow("#ff8a30", 5), 0.2)


def active_ribbon(tail):
    tube(13, -34, tail, finish("black"), 5)
    p.slab(-10, -28, 20, 54, -13.6, -6, 3.5, m.plastic("#040405", 0.8), 0)
    p.slab(-1.5, -25, 3, 48, -14, -13.6, 0.3, m.metal("#e9ebee", 0.3), 0)
    wire = m.metal("#8d9197", 0.3)
    for i in range(18):
        p.tube([(-10, -26.6 + i * 3, -14.4), (10, -26.6 + i * 3, -14.4)], 0.5, wire)
    p.piping(-10, -28, 20, 54, 3.5, 1.1, -14, finish("steel"))
    tube(13.6, 32, 35.4, finish("brass"), 0.8)
    p.turned(0, 46, [(2.4, 0), (0.01, 1.4)], m.glow("#5fd0ff", 3), 32, -12.8)


def bullet(tail):
    barrel([(0.01, tail), (7, tail), (11, 30), (10, 18), (0.01, 18)], finish("black"))
    shell = finish("chrome")
    p.turned(0, 2, [(12, -22), (20, -14), (25, 0), (25, 7), (22, 11), (19.4, 12), (18.6, 9)], shell, 96)
    p.turned(0, 2, [(19, 7), (0.01, 7)], m.plastic("#060607", 0.8), 64)
    for i in range(5):
        y = -11 + i * 6.5
        half = math.sqrt(19.4**2 - y**2)
        p.slab(-half, 2 + y - 1.6, 2 * half, 3.2, -13, -9, 1.5, shell, 1)
    p.turned(0, 32, [(3.8, 0), (3.6, 3), (3, 3.4), (0.01, 3.4)], finish("black"), 32, -14)


def wand(tail):
    barrel([(0.01, tail), (8, tail), (8, 58), (3, 41), (3, -13), (0.01, -13)], finish("black"))
    tube(3.1, -22, -12, finish("chrome"), 0.8)
    for y in (-19.5, -17.5, -15.5):
        tube(3.2, y, y + 0.8, m.plastic("#050506", 0.8), 0.1)
    for y in (64, 84):
        tube(8.3, y, y + 1.4, finish("steel"), 0.4)


BODIES = {
    "dynamic": dynamic,
    "condenser": condenser,
    "ribbon": ribbon,
    "broad": broad,
    "pencil": pencil,
    "vintage": lambda tail: ribbon(tail, "brass", False),
    "side": side,
    "kick": kick,
    "broadcast": broadcast,
    "warm": warm,
    "tube": valve,
    "activeRibbon": active_ribbon,
    "bullet": bullet,
    "wand": wand,
}


def connector(tail):
    tube(7.6, tail - 1, tail + 16, finish("steel"), 1)
    p.slab(-3, tail + 5, 6, 4.4, -8.2, -5, 1, finish("chrome"), 0.5)
    ribs = [(5.2, tail + 16)]
    for i in range(4):
        a, r = tail + 16 + i * 3, 5.2 - 0.45 * i
        ribs += [(r, a), (r, a + 1.8), (r - 1, a + 2), (r - 1, a + 2.8)]
    barrel(ribs[::-1], finish("rubber"))


def clip(width, tail):
    """The clip holding the mic, with its thumbscrew."""
    half, y = width / 2, tail - 30
    tube(half + 3.2, y - 9, y + 9, finish("rubber"), 3)
    p.slab(half + 1, y - 4.5, 12, 9, -4, 4, 2, finish("rubber"), 1)
    p.shaped(half + 15, y, [(6.8, 0, 1), (6.8, 5, 1), (5.6, 6.4, 0.4), (0.4, 6.8, 0)], lambda a: 1 - 0.1 * (0.5 + 0.5 * math.cos(16 * a)), finish("black"), -2, 160)
    p.turned(half + 15, y, [(2.4, 0), (2, 1), (0.01, 1.2)], finish("chrome"), 32, -8.6)


def mic(look, width, tail):
    BODIES[look](tail)
    connector(tail)
    clip(width, tail)


def foot():
    """The stand's tripod about its hub: 152 wide, the hub at the middle, the floor 38 below the top."""
    black, rubber = m.painted("#1a1b1d", 0.34, 2, 0.2), finish("rubber")
    for x, y, d in ((-60, 38, 10), (60, 38, 10), (14, 49, -60)):
        p.tube([(76, 14, 0), (76 + x, y - 3, d)], 3.2, black)
        for t in (0.9, 0.96, 1.0):
            p.turned(76 + x * t, 14 + (y - 17) * t, [(5 * math.cos(a) + 0.01, 5 * math.sin(a)) for a in [math.pi / 2 * i / 8 for i in range(9)]], rubber, 32, d * t)
    barrel([(0.01, 24), (7, 24), (9, 20), (9, 9), (7.4, 6), (0.01, 6)], black, x=76)
    barrel([(9.4, 16), (9.8, 15), (9.4, 14)], finish("chrome"), x=76)


def clamp():
    """Where the boom crosses the upright: a knurled boss and its T-handle, 40 square."""
    p.shaped(20, 22, [(10.5, 0, 1), (10.5, 7, 1), (9, 9, 0.3), (0.4, 9.4, 0)], lambda a: 1 - 0.09 * (0.5 + 0.5 * math.cos(24 * a)), finish("black"), -4, 240)
    p.turned(20, 22, [(4, 0), (3.8, 1.4), (0.01, 1.6)], finish("chrome"), 48, -13)
    p.tube([(20, 14, -10), (20, 5, -14)], 2, finish("steel"))
    p.slab(7, 1.5, 26, 6, -17, -11, 3, finish("rubber"), 2.4)


def weight():
    """The counterweight on the boom's tail, 20 by 32."""
    barrel([(0.01, 29), (6, 29), (7.6, 26), (7.6, 5), (6, 2), (0.01, 2)], finish("black"), x=10)
    for y in (6, 24):
        tube(8, y, y + 1.6, finish("steel"), 0.4, x=10)


def overheads():
    """Two small condensers on a stereo bar: 340 by 124, the bar's rail 16 down."""
    steel, black = finish("steel"), finish("black")
    p.slab(12, 11, 316, 10, -5, 5, 2, steel, 1.2)
    for x in (36, 196):
        p.slab(x, 14.6, 108, 3, -5.4, 0, 1.4, m.plastic("#070708", 0.8), 0)
    for x in (9, 324):
        p.slab(x, 9.5, 7, 13, -6.5, 6.5, 2, finish("rubber"), 1.4)
    p.slab(155, 3, 30, 26, -10, 8, 4, black, 2, 4)
    p.shaped(170, 16, [(7, 0, 1), (7, 5, 1), (5.6, 6.6, 0.3), (0.4, 7, 0)], lambda a: 1 - 0.1 * (0.5 + 0.5 * math.cos(16 * a)), finish("rubber"), -10, 160)
    p.turned(170, 16, [(2.6, 0), (0.01, 1)], finish("chrome"), 32, -17)
    import bpy

    for x, lean in ((81, 14), (259, -14)):
        p.slab(x - 10, 7, 20, 18, -8, 8, 2.5, black, 1.4)
        p.turned(x, 16, [(4.5, 0), (4.3, 3), (0.01, 3.4)], finish("chrome"), 6, -8)
        before = set(bpy.data.objects)
        tube(2.6, 0, 14, steel, 0.4)
        tube(6, 10, 26, black, 1)
        tube(8, 24, 76, steel, 1)
        tube(8.6, 73, 92, finish("chrome"), 1)
        for y in (77, 80.6, 84.2):
            tube(8.7, y, y + 1.9, m.plastic("#050506", 0.8), 0.2)
        ball(7.4, 0.35, 92, gauze("#b9bdc3", 7.4, 1.8), 0, -90)
        tube(10.6, 29, 42, finish("rubber"), 2.4)
        holder = bpy.data.objects.new("hung", None)
        bpy.context.collection.objects.link(holder)
        for obj in set(bpy.data.objects) - before - {holder}:
            obj.parent = holder
        holder.location = (x * 0.01, 0, -0.22)
        holder.rotation_euler = (0, math.radians(lean), 0)
