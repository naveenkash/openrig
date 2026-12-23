"""The pieces gear is assembled from. Positions and sizes are interface pixels,
measured from the unit's top left corner; depth runs away from the viewer."""
import math

import bmesh
import bpy

from studio import PX


def finish(obj, material=None, bevel=0.0, segments=3, smooth=True):
    if material:
        obj.data.materials.append(material)
    if bevel:
        m = obj.modifiers.new("bevel", "BEVEL")
        m.width, m.segments, m.limit_method, m.angle_limit = bevel * PX, segments, "ANGLE", math.radians(35)
        m.harden_normals = False
    if smooth and obj.type == "MESH":
        for p in obj.data.polygons:
            p.use_smooth = True
        obj.data.set_sharp_from_angle(angle=math.radians(40)) if hasattr(obj.data, "set_sharp_from_angle") else None
    return obj


def mesh(name, build):
    data = bpy.data.meshes.new(name)
    bm = bmesh.new()
    build(bm)
    bm.normal_update()
    bm.to_mesh(data)
    bm.free()
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    return obj


def rounded(x, y, w, h, r, steps=10):
    """The outline of a rounded rectangle as (x, z) points, clockwise from the top left."""
    r = min(r, w / 2, h / 2)
    points = []
    for cx, cy, start in ((x + r, y + r, 180), (x + w - r, y + r, 270), (x + w - r, y + h - r, 0), (x + r, y + h - r, 90)):
        for i in range(steps + 1):
            a = math.radians(start + 90 * i / steps)
            points.append(((cx + r * math.cos(a)) * PX, -(cy + r * math.sin(a)) * PX))
    return points


def slab(x, y, w, h, near, far, r, material, bevel=1.5, segments=3):
    """A solid rounded rectangle from depth `near` to depth `far`."""

    def build(bm):
        front = [bm.verts.new((px, near * PX, pz)) for px, pz in rounded(x, y, w, h, r)]
        back = [bm.verts.new((v.co.x, far * PX, v.co.z)) for v in front]
        bm.faces.new(front)
        bm.faces.new(back[::-1])
        for i in range(len(front)):
            j = (i + 1) % len(front)
            bm.faces.new((front[j], front[i], back[i], back[j]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    return finish(mesh("slab", build), material, bevel, segments)


def frame(outer, inner, near, far, r_out, r_in, material, bevel=3.0, segments=4):
    """A box with a rectangular opening: `outer` and `inner` are (x, y, w, h)."""

    def build(bm):
        a, b = rounded(*outer, r_out), rounded(*inner, r_in)
        rings = [[bm.verts.new((px, d * PX, pz)) for px, pz in ring] for ring, d in ((a, far), (a, near), (b, near), (b, far))]
        n = len(a)
        for ring, following in zip(rings, rings[1:]):
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new((ring[i], ring[j], following[j], following[i]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    return finish(mesh("frame", build), material, bevel, segments)


def tube(points, radius, material, closed=False, flat=1.0):
    """A cord through (x, y, depth) points; `flat` below 1 squashes it into a strap."""
    curve = bpy.data.curves.new("tube", "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth, curve.bevel_resolution = radius * PX, 5
    spline = curve.splines.new("POLY")
    spline.points.add(len(points) - 1)
    for p, (x, y, d) in zip(spline.points, points):
        p.co = (x * PX, d * PX, -y * PX, 1)
    spline.use_cyclic_u = closed
    obj = bpy.data.objects.new("tube", curve)
    bpy.context.collection.objects.link(obj)
    curve.materials.append(material)
    curve.splines[0].use_smooth = True
    return obj


def piping(x, y, w, h, r, radius, depth, material):
    return tube([(px / PX, -pz / PX, depth) for px, pz in rounded(x, y, w, h, r, 14)], radius, material, closed=True)


def turned(x, y, profile, material, sides=64, depth=0.0, bevel=0.0):
    """A lathe-turned part facing the viewer: `profile` is (radius, height towards the viewer)."""

    def build(bm):
        rings = []
        for radius, height in profile:
            ring = [
                bm.verts.new(
                    (
                        (x + radius * math.cos(2 * math.pi * i / sides)) * PX,
                        (depth - height) * PX,
                        -(y + radius * math.sin(2 * math.pi * i / sides)) * PX,
                    )
                )
                for i in range(sides)
            ]
            rings.append(ring)
        for a, b in zip(rings, rings[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                bm.faces.new((a[i], a[j], b[j], b[i]))
        if profile[-1][0] < 0.3 * max(radius for radius, _ in profile):  # a tip, not the rim of an opening
            bm.faces.new(rings[-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    return finish(mesh("turned", build), material, bevel)


def smooth(points, steps=8):
    """A closed curve through the points (Catmull-Rom)."""
    n, line = len(points), []
    for i in range(n):
        a, b, c, d = (points[(i + k - 1) % n] for k in range(4))
        for s in range(steps):
            t = s / steps
            line.append(tuple(0.5 * (2 * q + (r - o) * t + (2 * o - 5 * q + 4 * r - u) * t * t + (3 * q - o - 3 * r + u) * t**3) for o, q, r, u in zip(a, b, c, d)))
    return line


def through(points, steps=10):
    """An open curve through (x, y, depth) points, for a cable that hangs."""
    line = [points[0]]
    ends = [points[0], *points, points[-1]]
    for a, b, c, d in zip(ends, ends[1:], ends[2:], ends[3:]):
        for s in range(1, steps + 1):
            t = s / steps
            line.append(tuple(0.5 * (2 * q + (r - o) * t + (2 * o - 5 * q + 4 * r - u) * t * t + (3 * q - o - 3 * r + u) * t**3) for o, q, r, u in zip(a, b, c, d)))
    return line


def shaped(x, y, rings, outline, material, depth=0.0, sides=240, bevel=0.0):
    """A turned part whose edge is not round: `outline(angle)` scales each
    ring's radius, by as much as the ring asks: rings are (radius, height, amount)."""

    def build(bm):
        made = []
        for radius, height, amount in rings:
            ring = []
            for i in range(sides):
                a = 2 * math.pi * i / sides
                r = radius * (1 + (outline(a) - 1) * amount)
                ring.append(bm.verts.new(((x + r * math.sin(a)) * PX, (depth - height) * PX, -(y - r * math.cos(a)) * PX)))
            made.append(ring)
        for a, b in zip(made, made[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                bm.faces.new((a[i], a[j], b[j], b[i]))
        bm.faces.new(made[-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    return finish(mesh("shaped", build), material, bevel)


def extruded(points, near, far, material, bevel=1.5, segments=4):
    """A flat outline given thickness."""

    def build(bm):
        front = [bm.verts.new((px * PX, near * PX, -py * PX)) for px, py in points]
        back = [bm.verts.new((v.co.x, far * PX, v.co.z)) for v in front]
        bm.faces.new(front)
        bm.faces.new(back[::-1])
        for i in range(len(front)):
            j = (i + 1) % len(front)
            bm.faces.new((front[j], front[i], back[i], back[j]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    return finish(mesh("extruded", build), material, bevel, segments)


def allen(x, y, radius, material, depth=0.0, turn=0.0):
    """A socket-head screw."""
    head = turned(x, y, [(radius, 0), (radius, radius * 0.3), (radius * 0.86, radius * 0.46), (0.01, radius * 0.46)], material, 40, depth)
    hexagon = [(radius * 0.52 * math.cos(math.radians(60 * i + turn)), radius * 0.52 * math.sin(math.radians(60 * i + turn))) for i in range(6)]
    socket = extruded([(x + a, y + b) for a, b in hexagon], depth - radius, depth - radius * 0.08, None, 0)
    cut(head, socket)
    return head


def plug(x, y, r, near, far):
    """A plain cylinder to cut holes with."""
    return slab(x - r, y - r, 2 * r, 2 * r, near, far, r, None, 0)


def cut(obj, cutter):
    m = obj.modifiers.new("cut", "BOOLEAN")
    m.operation, m.object, m.solver = "DIFFERENCE", cutter, "EXACT"
    cutter.hide_render = cutter.hide_viewport = True
    cutter.display_type = "WIRE"


def screw(x, y, radius, material, depth=0.0, turn=0.0, slot="cross"):
    """A domed machine screw with its slot cut in."""
    h = radius * 0.42
    head = turned(x, y, [(radius, 0), (radius, h * 0.35), (radius * 0.9, h * 0.72), (radius * 0.6, h * 0.94), (radius * 0.25, h)], material, 40, depth)
    for angle in (0, 90) if slot == "cross" else (0,):
        length, width = radius * (1.15 if slot == "cross" else 2.4), radius * 0.26
        blade = slab(-length / 2, -width / 2, length, width, -h * 1.6, -h * 0.3, 0.2, None, 0)
        blade.location = (x * PX, depth * PX, -y * PX)
        blade.rotation_euler = (0, math.radians(turn + angle), 0)
        cut(head, blade)
    return head


def lettering(body, x, y, height, font, material, near, thickness, slant=0.0, spacing=1.0, bevel=0.6, wide=None):
    """Raised letters centred on (x, y). `wide` limits the width, shrinking them to fit."""
    curve = bpy.data.curves.new("lettering", "FONT")
    curve.body, curve.font = body, font
    curve.align_x, curve.align_y = "CENTER", "CENTER"
    curve.size = height * PX
    curve.extrude, curve.bevel_depth, curve.bevel_resolution = thickness * PX / 2, bevel * PX, 3
    curve.space_character = spacing
    curve.materials.append(material)
    obj = bpy.data.objects.new("lettering", curve)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.update()
    if wide and obj.dimensions.x > wide * PX:
        curve.size *= wide * PX / obj.dimensions.x
    obj.location = (x * PX, (near + thickness / 2) * PX, -y * PX)
    obj.rotation_euler = (math.pi / 2, math.radians(-slant), 0)
    return obj
