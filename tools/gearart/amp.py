"""An amp head: a covered box, a baffle behind grille cloth, a control panel, a strap."""
import bpy

import materials as m
import parts as p

FEET = 9  # how high the feet hold a head off the floor
PANELS = {
    "gold": lambda: m.brushed("#efc47e", 0.36),
    "silver": lambda: m.brushed("#c6cacf", 0.28),
    "black": lambda: m.painted("#141517", 0.42, coat=0.15),
    "red": lambda: m.painted("#a3161a", 0.3, coat=0.5),
    "display": lambda: m.painted("#17191c", 0.25, coat=0.6),
}


def corner(x, y, w, h, material, rivet):
    """A pressed steel corner, as an offset skin over the box's corner."""
    size, lift = 32, 2.2
    for cx, cy, sx, sy in ((x, y, 1, 1), (x + w, y, -1, 1), (x, y + h, 1, -1), (x + w, y + h, -1, -1)):
        left = cx - lift if sx > 0 else cx - size + lift
        top = cy - lift if sy > 0 else cy - size + lift
        plate = p.slab(left, top, size, size, -5.5, 70, 11, material, 2.6, 5)
        # The inner edge is scooped, so it reads as a corner and not a square.
        scoop = p.plug(cx + sx * (size + 4), cy + sy * (size + 4), 25, -90, 90)
        p.cut(plate, scoop)
        for ox, oy in ((7, 19), (19, 7)):
            p.turned(cx + sx * ox, cy + sy * oy, [(2.5, 0), (2.3, 0.7), (1.4, 1.2), (0.4, 1.35)], rivet, 24, -5.5)


def strap(cx, top, material, metal):
    """A moulded carry handle that rises out of two steel caps on the top of the box."""
    depth = 70
    line = []
    half, rise = 92, 21
    for i in range(41):
        t = i / 40 * 2 - 1
        lift = rise * (1 - abs(t) ** 6) ** 0.7
        line.append((cx + t * half, top - lift + 3, depth))
    for off in (-9, -4.5, 0, 4.5, 9):
        p.tube([(x, y, d + off) for x, y, d in line], 5.2, material)
    for side in (-1, 1):
        x = cx + side * 96
        p.slab(x - 19, top - 13, 38, 15, depth - 20, depth + 20, 4.5, metal, 2.2, 4)
        p.turned(x, top - 6, [(3.2, 0), (3, 0.9), (1.8, 1.7), (0.4, 1.9)], metal, 32, depth - 20)


def badge(name, look, x, y, font):
    style = look.get("logo", "block")
    chrome = m.metal("#f0b655" if look.get("panel") == "gold" else "#dfe2e6", 0.12)
    if style == "script":
        p.lettering(name, x, y, 62, font["script"], chrome, -7, 4.5, 4, bevel=0.9, wide=420)
    elif style == "block":
        p.lettering(name.upper(), x, y, 40, font["block"], chrome, -6, 4, spacing=1.18, bevel=0.7, wide=420)
    else:
        plate = m.painted(look["accent"], 0.3)
        p.lettering(name.upper(), x, y, 38, font["block"], plate, -5, 3, spacing=1.32, bevel=0.5, wide=420)


def shell(look, box, front, seed, depth=235):
    """The covered box itself, with its piping and corners: heads and cabs share it."""
    x, y, w, h = box
    fx, fy, fw, fh = front
    gold = look.get("panel") == "gold"
    steel, dark = m.metal(), m.metal("#5b5e63", 0.3)
    p.frame(box, (fx - 2, fy - 2, fw + 4, fh + 4), -3, depth, 13, 7, m.tolex(look["body"], seed), 7, 6)
    p.piping(fx - 1, fy - 1, fw + 2, fh + 2, 8, 2.6, -1.5, m.cord(look["piping"]))
    corner(x, y, w, h, m.metal("#e6b463", 0.2) if gold else steel, dark)
    return steel, dark


def panel(rect, finish, seed, steel):
    x, y, w, h = rect
    p.slab(x + 1, y + 1, w - 2, h - 2, 0, 5, 4, m.pooled(PANELS[finish](), rect, finish == "gold"), 1.2)
    for i, (sx, sy) in enumerate(((x + 24, y + 12), (x + w - 24, y + 12), (x + 24, y + h - 12), (x + w - 24, y + h - 12))):
        p.screw(sx, sy, 4.6, steel, 0, 17 + 41 * i + seed * 13)


def build(name, look, g, font, seed):
    """`g` holds the measurements taken from the interface (measure.mjs)."""
    gx, gy, gw, gh = g["grille"]
    steel, dark = shell(look, g["box"], g["front"], seed)
    # The baffle: cloth stretched over board, set back behind the edge.
    p.slab(gx - 4, gy - 4, gw + 8, gh + 10, 13, 24, 6, m.grille_cloth(look), 2)
    for rect in (g["panel"], g.get("strip")):
        if rect:
            panel(rect, look.get("panel", "black"), seed, steel)
            p.slab(rect[0] - 2, rect[1] - 3.5, rect[2] + 4, 4.5, -2.5, 14, 1, dark, 0.8)
    for jx, jy, jw, _ in g["jacks"]:
        jack(jx + jw / 2, jy + jw / 2, jw / 2, steel)
    if g["jacks"]:
        # The guitar is in the socket the picture is for, or else the lower of a head's pair.
        before = set(bpy.data.objects)
        cable(g["jacks"][g.get("plug", -1)], g["size"][3])
        # render.py cuts the lead out as a picture of its own, which the interface lays over the panel's print.
        for part in set(bpy.data.objects) - before:
            part["lead"] = True
    feet(g["box"])
    strap(g["box"][0] + g["box"][2] / 2, g["box"][1], m.rubber(), m.metal("#e6b463", 0.2) if look.get("panel") == "gold" else steel)
    if not g.get("strip"):  # a capture's name is a button, so the interface writes it
        combo = look.get("combo")  # its badge is at the cloth's top corner
        badge(name, look, gx + (200 if combo else gw / 2), gy + (76 if combo else gh / 2), font)


def jack(x, y, r, metal):
    """A quarter-inch socket: washer, hexagonal nut, threaded sleeve and the dark hole."""
    p.turned(x, y, [(r * 1.08, 0), (r * 1.08, 0.8), (r * 0.98, 1.2), (r * 0.6, 1.2)], metal, 48)
    p.turned(x, y, [(r * 0.92, 1), (r * 0.92, 3.6), (r * 0.82, 4.4), (r * 0.55, 4.4)], metal, 6)
    p.turned(x, y, [(r * 0.6, 4), (r * 0.6, 6), (r * 0.54, 6.5), (r * 0.44, 6.5), (r * 0.42, 5.6), (r * 0.42, 1)], metal, 48)
    p.turned(x, y, [(r * 0.42, 1.2), (0.01, 1.2)], m.plastic("#050505", 0.7), 32)


def feet(box):
    """Rubber feet: the box stands FEET above the floor. Only the front pair: the back one is out of sight."""
    x, y, w, h = box
    for fx in (x + 62, x + w - 62):
        p.slab(fx - 17, y + h - 2, 34, FEET + 1, 26, 60, 3, m.rubber("#0c0c0d"), 2)


def cable(at, bottom):
    """The guitar's lead: a plug in the socket, and the cable falling to the floor and off round the back."""
    x, y, w, _ = at
    x, y = x + w / 2, y + w / 2
    steel, black = m.metal("#d5d8dc", 0.14), m.plastic("#0e0e10", 0.42, 0.15)
    p.turned(x, y, [(8.4, 0), (8.4, 3), (10.4, 4), (10.4, 30), (9.6, 32), (7.8, 33), (0.01, 33)], steel, 96, -4)
    for i in range(3):
        p.turned(x, y, [(10.6, 0), (10.9, 0.6), (10.6, 1.2)], m.metal("#6d7076", 0.3), 96, -14 - i * 3)
    floor = bottom + FEET - 5
    fall = floor - y
    # It swings clear of the word under the socket within a head's height, however far it then hangs down a combo.
    swing = min(fall, 76)
    points = [(x, y, -34), (x, y, -46), (x - 1, y + 4, -60), (x - 9, y + swing * 0.24, -68), (x - 24, y + swing * 0.56, -64), (x - 33, y + swing * 0.86, -54)]
    if fall > swing:
        rest = fall - swing
        points += [(x - 37, y + swing + rest * 0.1, -52), (x - 40, y + swing + rest * 0.4, -51), (x - 42, y + swing + rest * 0.75, -50)]
    points += [(x - 44, floor - 1, -46), (22, floor, -36), (4, floor, -8), (2, floor, 50), (30, floor, 120)]
    p.tube(p.through(points), 5, black)
    p.tube(p.through([(x, y, -34), (x, y, -46), (x - 1, y + 4, -60)]), 6.8, m.rubber("#121213"))
