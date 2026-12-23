"""Rack effects: an upright front panel one bay wide, its controls in a field milled into it."""
import math

import materials as m
import parts as p

FACES = {
    "steel": lambda c, s: m.brushed(c, 0.3, s),
    "black": lambda c, s: m.painted(c, 0.46, s, 0.1),
    "anodised": lambda c, s: m.brushed(c, 0.36, s, metal=0.85),
    "cream": lambda c, s: m.painted(c, 0.3, s, 0.55),
    "hammertone": lambda c, s: m.hammertone(c, s),
    "glass": lambda c, s: m.painted("#0c0d0f", 0.4, s, 0.2),
}


def build(name, look, g, font, seed):
    _, _, w, h = g["size"]
    bx, by, bw, bh = g["body"]
    face = look.get("face", "black")
    finish = FACES[face](look["body"], seed)
    p.frame((0.4, 0.4, w - 0.8, h - 0.8), (bx, by, bw, bh), 0, 16, 2.5, 5, finish, 1.6, 4)
    p.slab(bx - 1, by - 1, bw + 2, bh + 2, 3.2, 5, 5, m.glass("#0b0d10") if face == "glass" else finish, 0)
    if face == "glass":
        p.piping(bx, by, bw, bh, 5, 1.1, 0, m.metal("#8d9197", 0.25))
    screws(w, h, m.metal("#c4c8cd" if face != "steel" else "#8f949a", 0.2), seed)


def screws(w, h, steel, seed):
    for i, (sx, sy) in enumerate(((11, 11), (w - 11, 11), (11, h - 11), (w - 11, h - 11))):
        p.turned(sx, sy, [(7, 0), (7, 0.3), (6.4, 0.7), (0.01, 0.7)], m.metal("#3a3c40", 0.4), 48)
        p.allen(sx, sy, 5.6, steel, -0.7, 13 + 47 * i + seed * 23)


def plate(size):
    """A plain black panel: a pedal's carrier has its window in it."""
    w, h = size
    p.slab(0.4, 0.4, w - 0.8, h - 0.8, 0, 16, 2.5, m.weathered("#1b1c1e", 3, size), 1.6, 4)
    screws(w, h, m.metal("#8a837a", 0.3), 3)


def end(size):
    """The frame's left end: old paint gone to rust along its edges, louvres for the power supply, a plate for its switch."""
    w, h = size
    paint = m.weathered("#1f1f20", 9, size)
    x, y, slats, pitch = 28, 100, 8, 12
    p.frame((0.4, 0.4, w - 0.8, h - 0.8), (x, y, w - 2 * x, slats * pitch), 0, 16, 3, 2, paint, 1.6, 4)
    p.slab(x - 2, y - 2, w - 2 * x + 4, slats * pitch + 4, 14, 16, 1, m.rubber("#050505"), 0)
    for i in range(slats):
        # Each leans out at the foot, as a pressed louvre does.
        slat = p.slab(x - 1, y + i * pitch - 1, w - 2 * x + 2, 9, 1, 3, 1, paint, 0.8, 3)
        slat.rotation_euler.x += math.radians(-16)
        slat.location.y += (y + i * pitch) * 0.01 * math.sin(math.radians(16))
        slat.location.z -= (y + i * pitch) * 0.01 * (1 - math.cos(math.radians(16)))
    p.slab(40, 214, w - 80, 122, -1, 1, 5, m.painted("#17181a", 0.42, 6, 0.1), 0.7, 3)
    screws(w, h, m.metal("#8a837a", 0.3), 5)


def rail(size):
    """Two bays' worth of the steel rail units are screwed to, a pair of tapped holes at each bay's corners."""
    w, h = size
    p.slab(-20, 0.4, w + 40, h - 0.8, 0, 10, 1, m.weathered("#2f3033", 21, (w * 4, h * 5)), 1.2, 3)
    hole, lip = m.plastic("#010101", 0.9, 0.0), m.metal("#45413b", 0.4)
    for x in (14, 176, 204, 366):
        p.turned(x, h / 2, [(6, 0), (5.8, 0.5), (4.8, 0.3)], lip, 48)
        p.turned(x, h / 2, [(5, 0.4), (0.01, 0.4)], hole, 48)


def bay(size):
    """An empty bay: the frame's dark back plate and the connector a unit plugs into."""
    w, h = size
    p.slab(-20, -20, w + 40, h + 40, 60, 64, 1, m.painted("#232427", 0.5, 2, 0.05), 0)
    steel = m.metal()
    socket = m.plastic("#2b1d16", 0.45)
    p.slab(80, 92, 30, 316, 50, 61, 4, m.metal("#54575c", 0.35), 1.5)
    p.frame((84, 114, 22, 272), (90.5, 120, 9, 260), 38, 56, 3, 1, socket, 1.4)
    p.slab(88, 118, 14, 264, 48, 56, 1, m.plastic("#0d0806", 0.6), 0)
    gold = m.metal("#d9b45c", 0.2)
    for i in range(24):
        for x in (92.2, 96.4):
            p.slab(x, 126 + i * 10.5, 1.5, 5.5, 41, 49, 0.4, gold, 0.3)
    for y in (103, 397):
        p.screw(95, y, 6.5, steel, 50, 20 + y)
