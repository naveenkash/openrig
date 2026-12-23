"""Stomp boxes and rocker pedals, seen from above and a little in front."""
import math

import materials as m
import parts as p

PAINT = {
    "gloss": lambda c, s, size: m.painted(c, 0.24, s, 0.8, worn=size),
    "matte": lambda c, s, size: m.powder(c, s, worn=size),
    "metal": lambda c, s, size: m.brushed(c, 0.34, s, metal=0.9),
    "sparkle": lambda c, s, size: m.sparkle(c),
}
DEEP = 62  # how tall the box stands off the board


def board(w, h):
    """The floor under the pedal: the camera doesn't see it, the pedal's walls reflect it."""
    floor = p.slab(-400, -400, w + 800, h + 800, DEEP + 14, DEEP + 16, 1, m.plastic("#17150f", 0.8), 0)
    floor.visible_camera = False


def build(name, look, g, font, seed):
    _, _, w, h = g["size"]
    board(w, h)
    paint = PAINT[look.get("finish", "gloss")](look["body"], seed, (w, h))
    steel = m.metal()
    if look.get("finish") == "metal":
        # Folded sheet: crisp edges, and the lid's seam round the side.
        p.slab(0, 0, w, h, 0, 15, 7, paint, 2.4, 4)
        p.slab(1, 1, w - 2, h - 2, 16.5, DEEP, 7, paint, 1)
    elif look.get("finish") == "matte":
        # A cast box with a raised plate for the controls.
        p.slab(0, 0, w, h, 3, DEEP, 13, paint, 7, 7)
        p.slab(5, 5, w - 10, h - 10, 0, 6, 9, paint, 2, 4)
    else:
        # A die-cast box: soft shoulders all round.
        p.slab(0, 0, w, h, 0, DEEP, 14, paint, 6, 7)
    for i, (sx, sy) in enumerate(((11, 11), (w - 11, 11), (11, h - 11), (w - 11, h - 11))):
        p.turned(sx, sy, [(5, 0), (5, 0.25), (4.4, 0.3), (0.01, 0.3)], m.metal("#2a2b2d", 0.5), 32)
        p.screw(sx, sy, 3.9, steel, -0.3, 23 + 37 * i + seed * 29)


def box(size):
    """The plain box a rack effect stands in on the pedalboard."""
    look = {"body": "#1b1c1f", "finish": "matte"}
    build("", look, {"size": (0, 0, *size)}, None, 4)


def rocker(name, look, g, font, seed):
    """The cast body of a wah or volume pedal. Its treadle moves, so it is a part of its own."""
    x, y, w, h = g["rocker"]
    board(w, h)
    tx, ty, tw, th = g["treadle"]
    shell, steel = m.crinkle("#2b2c2f", seed, (w, h), x), m.metal()
    well = (tx - 3, ty - 3, tw + 6, th + 6)
    # The skirt flares out to the floor; the deck stands on it, round the well the treadle rocks in.
    p.frame((x, y, w, h), well, 13, 78, 26, 12, shell, 9, 8)
    p.frame((x + 8, y + 6, w - 16, h - 14), well, 0, 20, 20, 12, shell, 5, 6)
    p.slab(tx - 6, ty - 6, tw + 12, th + 12, 46, 50, 9, m.rubber("#070707"), 0)
    # The axle it rocks on, bolted through both cheeks.
    for cx in (x + 11, x + w - 11):
        p.turned(cx, ty + th / 2, [(6, -1), (6, 1.4), (5, 2.2), (0.01, 2.2)], m.metal("#54575c", 0.4), 48)
        p.allen(cx, ty + th / 2, 3.6, steel, -2.2, 25 if cx < w / 2 else 48)
    plate = (tx + 2, y + 15, tw - 4, ty - y - 27)
    p.slab(*plate, -1.6, 2, 7, m.brushed("#303237", 0.36, seed), 0.8)
    for i, sx in enumerate((x + 22, x + w - 22)):
        p.screw(sx, y + h - 20, 4.6, steel, 0, 31 * i + 12)


def mat(size, block):
    """The rocker's top: a thick cast plate, and set into it a moulded rubber grip
    worn grey where the foot goes. Its front wall shows below its face."""
    w, h = size
    p.slab(0, 0, w, h, 4, 44, 15, m.crinkle("#303135", 5, (w, h)), 5, 7)
    grip = m.grip("#333334")
    p.frame((7, 7, w - 14, h - 14), (13, 13, w - 26, h - 26), -1.5, 8, 11, 7, grip, 1.6, 4)
    p.slab(11, 11, w - 22, h - 22, 3, 8, 8, grip, 0)
    # Ribs the length of the foot, a toe plate with the name, and by each socket a plate that says which it is.
    ribs, pitch, plate = 13, (w - 38) / 13, (150, 78)
    for i in range(ribs):
        x = 19 + i * pitch
        spans = ((46, plate[0] - 4), (plate[0] + plate[1] + 4, h - 19)) if i in (0, 1, ribs - 2, ribs - 1) else ((46, h - 19),)
        for top, bottom in spans:
            p.slab(x + 1.6, top, pitch - 3.2, bottom - top, -2.6, 5, 2.4, grip, 1.6, 4)
    p.lettering("OPENRIG", w / 2, 30, 20, block, grip, 1.2, 4.6, spacing=1.35, bevel=0.6, wide=w - 60)
    for word, x, turn in (("OUTPUT", 19 + pitch, -90), ("INPUT", w - 19 - pitch, 90)):
        p.slab(x - pitch + 1.6, plate[0], 2 * pitch - 3.2, plate[1], -1.6, 5, 3, grip, 1.2, 4)
        letters = p.lettering(word, x, plate[0] + plate[1] / 2, 17, block, grip, -3.6, 3, spacing=1.25, bevel=0.5, wide=plate[1] - 12)
        letters.rotation_euler.rotate_axis("Z", math.radians(-turn))


def lead(length):
    """A patch lead standing in a socket, 48 px wide: nut, plug, then its cable up and away."""
    nut = p.turned(0, 0, [(0.01, 0), (14, 0), (14, 1), (13.2, 7), (11, 7.6), (0.01, 7.6)], m.metal("#a9a49b", 0.24), 6)
    nut.rotation_euler = (-math.pi / 2, 0, 0)
    nut.location = (0.24, 0.14, -length * 0.01)
    plug(24, length - 7, 1.0)
    p.tube([(24, y, 14) for y in (length - 200, length / 2, -30)], 7, m.rubber("#131314"))


def plug(x, y, size):
    """A steel plug pointing down, its foot at (x, y): collar, knurled sleeve, sprung strain relief."""

    def part(profile, material):
        obj = p.turned(0, 0, [(r * size, a * size) for r, a in profile], material, 96)
        obj.rotation_euler = (-math.pi / 2, 0, 0)
        obj.location = (x * 0.01, 0.14, -y * 0.01)

    steel = m.metal("#b9b3a8", 0.34)
    part([(9, 0), (11.4, 1), (11.4, 5), (9.6, 5.6), (9.6, 7)], m.rubber("#0f0f10"))
    part([(9.6, 7), (12.6, 7.6), (13, 8.4), (13, 22), (12.6, 22.8), (12.6, 23.8)], steel)
    part([(12.6, 23.6), (13.2, 24.4), (13.2, 112), (12.4, 113)], m.knurled("#b5ad9f"))
    part([(12.4, 113), (12.6, 113.6), (12.6, 122), (11, 124), (0.01, 124)], steel)
    coils = []
    for i in range(18):
        r, a = 10.2 - 0.09 * i, 124 + i * 3.8
        coils += [(r - 1.8, a), (r, a + 0.6), (r, a + 2), (r - 1.8, a + 2.6)]
    part([*coils, (7, 194), (0.01, 194)], m.metal("#55524c", 0.34))


def elbow(length):
    """A lead with a right-angle plug, 48 px wide, for a socket on the side: it comes down from above and enters from the left."""
    steel = m.metal("#c4c0b8", 0.2)
    y = length - 18
    p.turned(0, 0, [(9, 0), (9, 3), (0.01, 3)], steel, 6).location = (0.05, 0.14, -y * 0.01)
    p.slab(1, y - 11, 10, 22, 2, 26, 2, steel, 1)
    p.slab(10, y - 17, 28, 34, -2, 30, 4, m.brushed("#a39e94", 0.3, 3, "z"), 2, 5)
    plug(24, y - 14, 0.86)
    # The cable hangs a little away from the pedal, as a stiff lead does.
    line = [(24, y - 175), (24.5, y - 215), (28, y - 290), (31, y - 370), (30, -30)]
    p.tube(p.through([(a, b, 14) for a, b in line]), 7.6, m.rubber("#131314"))
