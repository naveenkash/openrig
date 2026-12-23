"""Speaker cabinets, and the speakers that show through their cloth."""
import math

import materials as m
import parts as p
from amp import feet, shell

# One per speaker the engine offers, in its order (CabParts.cpp): the basket's
# paint, the cone's paper, the dust cap, the cap's size, ribs, a metal dome.
SPEAKERS = [
    ("#3a3d43", "#3b3b3d", "#232325", 7.5, 2, False),
    ("#3f5a45", "#3a3835", "#b9a57a", 6, 3, False),
    ("#8e9299", "#2b2b2d", "#161617", 9.5, 1, False),
    ("#34558c", "#5a5148", "#c9ccd1", 6.5, 4, True),
    ("#17181a", "#9a8663", "#3a3226", 7, 3, False),
    ("#8c2f2a", "#34363a", "#26282b", 8, 2, False),
    ("#b9bcc2", "#1f2022", "#0f1011", 10.5, 5, False),
    ("#6b6a52", "#4a4030", "#8a7750", 6.5, 4, False),
    ("#b08a3a", "#5d5348", "#e4d3a0", 7.5, 3, True),
    ("#26282c", "#303236", "#1c1d20", 8.5, 4, False),
    ("#565b63", "#3e4044", "#2c2e32", 7, 1, False),
    ("#d8ccaa", "#3b3631", "#d8ccaa", 6.5, 2, False),
    ("#121316", "#1c1d20", "#0b0b0c", 9, 3, False),
    ("#c9ccd1", "#8d8778", "#e8eaee", 9.5, 2, True),
    ("#3f7f86", "#37393d", "#25272b", 7.5, 2, False),
    ("#a8512a", "#33302d", "#1b1918", 8, 5, False),
    ("#7c7f86", "#b7a684", "#94835f", 5.5, 5, False),
    ("#5a4028", "#7a684c", "#4c3d28", 6, 4, False),
    ("#2b3f5c", "#26282c", "#17191c", 11, 2, False),
    ("#e2e4e8", "#2f3135", "#d5d8dc", 5, 1, True),
]


def build(name, look, g, font, seed, badge=True):
    shell(look, g["box"], g["front"], seed, 260)
    gx, gy, gw, gh = g["grille"]
    p.slab(gx - 4, gy - 4, gw + 8, gh + 8, 14, 15, 6, m.grille_cloth(look, sheer=True), 0)
    # The cloth is sheer, and the app shows the speakers behind it. The inside of the box is cut out of the picture.
    p.slab(gx - 4, gy - 4, gw + 8, gh + 8, 16, 17, 6, m.cut_out(), 0)
    casters(g["box"]) if gh > 440 else feet(g["box"])
    if not badge:
        return
    x, y = gx + gw / 2, gy + gh - 30
    chrome = m.metal("#dfe2e6", 0.12)
    if look.get("logo") == "script":
        p.lettering("OpenRig", x, y, 34, font["script"], chrome, 5, 3.5, 4, bevel=0.6)
    else:
        p.slab(x - 44, y - 12, 88, 24, 10, 15, 4, m.painted("#111214", 0.3), 1)
        p.lettering("OPENRIG", x, y, 17, font["block"], chrome, 8.4, 2, spacing=1.2, bevel=0.3)


def speaker(index, size):
    """One speaker, face on, filling a square of `size` pixels."""
    frame, cone, cap, cap_size, ribs, dome = SPEAKERS[index]
    k, c = size / 48, size / 2
    rim = m.painted(frame, 0.35, index)
    p.turned(c, c, [(r * k, h * k) for r, h in ((23, -1), (23, 0.7), (22.6, 1), (19.6, 1), (19.2, 0.6), (19.2, -3))], rim, 128)
    for i in range(8):
        a = math.radians(45 * i + 22.5)
        p.allen(c + 21.2 * k * math.cos(a), c + 21.2 * k * math.sin(a), 1.05 * k, m.metal("#7b7f86", 0.3), -k, 20 * i)
    p.turned(c, c, [(r * k, h * k) for r, h in ((19.3, 0.2), (19, 0.5), (18, 0.5), (17.8, 0))], m.rubber("#0d0d0e"), 128)
    # The surround's two rolls, then the cone falling away to the voice coil.
    line = [(17.9 - 2.4 * i / 24, 0.45 * abs(math.sin(2 * math.pi * i / 24)) - 0.2) for i in range(25)]
    p.turned(c, c, [(r * k, h * k) for r, h in line], m.paper("#1d1c1b"), 160)
    fall = []
    for i in range(61):
        t = i / 60
        radius = 15.5 - (15.5 - cap_size) * t
        depth = -0.2 - 6.2 * t**0.85
        ring = (t * (ribs + 1)) % 1
        bump = 0.28 * math.exp(-(((ring - 0.5) / 0.07) ** 2)) if 0.02 < t < 0.98 else 0
        fall.append((radius * k, (depth + bump) * k))
    p.turned(c, c, fall, m.paper(cone), 160)
    top = [(cap_size * math.cos(a) * k, (-6.6 + cap_size * 0.46 * math.sin(a)) * k) for a in [math.pi / 2 * i / 20 for i in range(20)]] + [(0.01, (-6.6 + cap_size * 0.46) * k)]
    p.turned(c, c, top, m.metal(cap, 0.18) if dome else m.paper(cap), 96)


def casters(box):
    """A tall cab stands on wheels, each in its steel fork. Only the front pair: the back one is out of sight."""
    x, y, w, h = box
    bottom, r, depth = y + h, 15, 30
    steel, tyre = m.metal("#8d9197", 0.3), m.rubber("#101011")
    for side, cx in ((-1, x + 48), (1, x + w - 48)):
        p.slab(cx - 21, bottom - 2, 42, 5, depth - 18, depth + 24, 2, steel, 1)
        for lean in (-1, 1):
            fork = [(cx - 15, bottom + 2), (cx + 15, bottom + 2), (cx + side * 9 + 6, bottom + 20), (cx + side * 9 - 6, bottom + 20)]
            p.extruded(fork, depth + lean * 9 - 1.5, depth + lean * 9 + 1.5, steel, 0.8)
        wx, wy = cx + side * 9, bottom + 18
        p.turned(wx, wy, [(r - 2, -6), (r, -4), (r, 4), (r - 2, 6), (r - 5, 6.4), (r - 5.4, 5), (5, 5), (4.6, 7), (0.01, 7)], tyre, 64, depth)
        p.turned(wx, wy, [(3.6, 0), (3.4, 2), (0.01, 2.4)], steel, 6, depth - 10)
