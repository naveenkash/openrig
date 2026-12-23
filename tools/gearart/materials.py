"""What the gear is made of. Every surface is procedural: no photographs."""
import bpy


def srgb(hex_colour):
    """'#rrggbb' as the linear colour the renderer wants."""
    v = [int(hex_colour[i : i + 2], 16) / 255 for i in (1, 3, 5)]
    return tuple(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in v) + (1,)


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


class Shader:
    """A principled material and short names for wiring nodes into it."""

    def __init__(self, name, colour, rough=0.5, metal=0.0, coat=0.0):
        self.mat = bpy.data.materials.new(name)
        self.mat.use_nodes = True
        self.tree = self.mat.node_tree
        self.bsdf = self.tree.nodes["Principled BSDF"]
        self.set("Base Color", colour)
        self.set("Roughness", rough)
        self.set("Metallic", metal)
        self.set("Coat Weight", coat)
        self.set("Coat Roughness", 0.06)
        self.normal = None

    @classmethod
    def over(cls, mat):
        """One made earlier, to add to."""
        s = cls.__new__(cls)
        s.mat, s.tree, s.normal = mat, mat.node_tree, None
        s.bsdf = s.tree.nodes["Principled BSDF"]
        return s

    def set(self, socket, value):
        self.bsdf.inputs[socket].default_value = value

    def node(self, kind, **inputs):
        n = self.tree.nodes.new(kind)
        for key, value in inputs.items():
            n.inputs[key.replace("_", " ")].default_value = value
        return n

    def link(self, a, b):
        self.tree.links.new(a, b)

    def coords(self, scale=(1, 1, 1), offset=0.0):
        coord = self.node("ShaderNodeTexCoord")
        mapping = self.node("ShaderNodeMapping")
        mapping.inputs["Scale"].default_value = scale
        mapping.inputs["Location"].default_value = (offset, offset * 1.7, offset * 0.6)
        self.link(coord.outputs["Object"], mapping.inputs[0])
        return mapping.outputs[0]

    def noise(self, scale, detail=4.0, stretch=(1, 1, 1), offset=0.0, rough=0.5):
        n = self.node("ShaderNodeTexNoise", Scale=scale, Detail=detail, Roughness=rough)
        self.link(self.coords(stretch, offset), n.inputs["Vector"])
        return n.outputs[0]

    def ramp(self, value, *stops):
        r = self.node("ShaderNodeValToRGB")
        elements = r.color_ramp.elements
        # The two it comes with stand at 0 and 1; the rest go in at their own places, as moving one past another reorders them.
        elements[0].position, elements[-1].position = stops[0][0], stops[-1][0]
        for at, _ in stops[1:-1]:
            elements.new(at)
        for element, (_, colour) in zip(elements, stops):
            element.color = colour if isinstance(colour, tuple) else (colour, colour, colour, 1)
        self.link(value, r.inputs[0])
        return r.outputs[0]

    def math(self, kind, a, b):
        n = self.node("ShaderNodeMath")
        n.operation = kind
        for i, v in enumerate((a, b)):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                self.link(v, n.inputs[i])
        return n.outputs[0]

    def blend(self, kind, a, b, factor):
        """Two colours put together; each argument is a colour, a number or another node's output."""
        n = self.node("ShaderNodeMix")
        n.data_type, n.blend_type = "RGBA", kind
        for socket, value in ((0, factor), (6, a), (7, b)):
            if isinstance(value, (int, float, tuple)):
                n.inputs[socket].default_value = value
            else:
                self.link(value, n.inputs[socket])
        return n.outputs[2]

    def to(self, socket, value):
        self.link(value, self.bsdf.inputs[socket])

    def bump(self, height, strength, distance=0.01):
        b = self.node("ShaderNodeBump", Strength=strength, Distance=distance)
        self.link(height, b.inputs["Height"])
        if self.normal:
            self.link(self.normal, b.inputs["Normal"])
        self.normal = b.outputs[0]
        self.link(self.normal, self.bsdf.inputs["Normal"])


def aged(s, colour, dust=0.35, seed=0.0, clean=0.66):
    """What years do to any surface: grime in large soft patches, a haze of dust,
    and pale rubbed marks where it has been carried and leant on things.
    The lower `clean`, the darker the grime."""
    grime = s.ramp(s.noise(0.9, 6, offset=seed + 11, rough=0.6), (0.32, clean), (0.62, 1.0))
    dirty = s.blend("MULTIPLY", colour, grime, 1)
    rubs = s.ramp(s.noise(5.5, 9, (1, 1, 0.55), seed + 23, 0.72), (0.63, 0.0), (0.74, 1.0))
    where = s.ramp(s.noise(0.55, 2, offset=seed + 31), (0.46, 0.0), (0.66, 1.0))
    specks = s.ramp(s.noise(48, 1, offset=seed + 41), (0.735, 0.0), (0.78, 0.7))
    mark = s.blend("ADD", s.blend("MULTIPLY", rubs, where, 1), specks, 1)
    s.to("Base Color", s.blend("MIX", dirty, srgb("#a7a096"), s.blend("MULTIPLY", mark, (dust, dust, dust, 1), 1)))


def tolex(colour, seed=0.0, grain=17.0):
    """Leather-look vinyl: soft uneven pebbles that run together into folds, rubbed shiny in places."""
    base = srgb(colour)
    s = Shader("tolex", base, 0.5)
    vector = s.coords((1, 1, 1.35), seed)
    warp = s.node("ShaderNodeTexNoise", Scale=grain * 0.32, Detail=5.0)
    s.link(vector, warp.inputs["Vector"])
    bend = s.node("ShaderNodeMix")
    bend.data_type = "VECTOR"
    bend.inputs["Factor"].default_value = 0.3
    s.link(vector, bend.inputs[4])
    s.link(warp.outputs[1], bend.inputs[5])
    heights = []
    for scale, low, high in ((grain, 0.02, 0.34), (grain * 2.3, 0.0, 0.42)):
        cells = s.node("ShaderNodeTexVoronoi", Scale=scale)
        cells.feature = "DISTANCE_TO_EDGE"
        s.link(bend.outputs[1], cells.inputs["Vector"])
        heights.append(s.ramp(cells.outputs["Distance"], (low, 0.0), (high * 0.4, 0.66), (high, 1.0)))
    height = s.blend("MIX", heights[0], heights[1], 0.42)
    s.bump(s.noise(grain * 14, 3), 0.1, 0.003)
    s.bump(height, 0.62, 0.016)
    shade = s.ramp(height, (0.0, mix(base, (0, 0, 0, 1), 0.42)), (0.6, base), (1.0, mix(base, (1, 1, 1, 1), 0.05)))
    aged(s, shade, 0.4, seed)
    s.to("Roughness", s.ramp(s.noise(1.1, 6, offset=seed), (0.3, 0.34), (0.72, 0.6)))
    return s.mat


def cloth(colour, image, tile=0.5, sheer=False):
    """Woven grille cloth: `image` holds the threads' height in R, their shade in G.
    A sheer one lets what is behind it through, most of all between the threads."""
    base = srgb(colour)
    s = Shader("cloth", base, 0.82)
    s.set("Sheen Weight", 0.25)
    coord = s.node("ShaderNodeTexCoord")
    split = s.node("ShaderNodeSeparateXYZ")
    join = s.node("ShaderNodeCombineXYZ")
    s.link(coord.outputs["Object"], split.inputs[0])
    s.link(split.outputs["X"], join.inputs["X"])
    s.link(split.outputs["Z"], join.inputs["Y"])
    scale = s.node("ShaderNodeMapping")
    scale.inputs["Scale"].default_value = (1 / tile, 1 / tile, 1)
    s.link(join.outputs[0], scale.inputs[0])
    tex = s.node("ShaderNodeTexImage")
    tex.image = image
    s.link(scale.outputs[0], tex.inputs[0])
    rgb = s.node("ShaderNodeSeparateColor")
    s.link(tex.outputs[0], rgb.inputs[0])
    dark, light = mix(base, (0, 0, 0, 1), 0.72), mix(base, (1, 0.98, 0.92, 1), 0.34)
    # No two threads lie alike: fluff, slack and old smoke break the pattern up.
    threads = s.ramp(rgb.outputs[1], (0.0, dark), (0.5, base), (1.0, light))
    fluff = s.ramp(s.noise(30, 5, rough=0.75), (0.3, 0.62), (0.7, 1.12))
    aged(s, s.blend("MULTIPLY", threads, fluff, 1), 0.16, 3)
    s.bump(rgb.outputs[0], 0.9, 0.022)
    if sheer:
        s.to("Alpha", s.ramp(rgb.outputs[0], (0.0, 0.08), (0.35, 0.34), (0.9, 0.62)))
    return s.mat


def cut_out():
    """Leaves a hole in the picture where it stands."""
    mat = bpy.data.materials.new("cut out")
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    links.new(nodes.new("ShaderNodeHoldout").outputs[0], nodes["Material Output"].inputs["Surface"])
    return mat


def brushed(colour, rough=0.3, seed=0.0, along="x", metal=1.0):
    """Brushed metal: long fine scratches along the panel, stray ones across it, tarnish and fingermarks."""
    s = Shader("brushed", srgb(colour), rough, metal)
    stretch = (0.3, 90, 90) if along == "x" else (90, 90, 0.3)
    lines = s.noise(9, 5, stretch, seed, 0.65)
    hands = s.noise(1.3, 7, offset=seed + 9, rough=0.62)
    grip = s.blend("MULTIPLY", s.ramp(lines, (0.25, rough * 0.75), (0.75, rough * 1.35)), s.ramp(hands, (0.35, 0.9), (0.7, 1.2)), 1)
    s.to("Roughness", grip)
    s.bump(lines, 0.2, 0.004)
    base = srgb(colour)
    grain = s.ramp(lines, (0.2, mix(base, (0, 0, 0, 1), 0.24)), (0.8, mix(base, (1, 1, 1, 1), 0.1)))
    tarnish = s.ramp(s.noise(1.7, 9, (0.5, 1, 1), seed + 17, 0.74), (0.26, mix((1, 1, 1, 1), (0.42, 0.3, 0.16, 1), 0.2)), (0.46, (1, 1, 1, 1)))
    s.to("Base Color", s.blend("MULTIPLY", s.blend("MULTIPLY", grain, tarnish, 1), s.ramp(s.noise(26, 3, (3, 1, 0.3), seed + 4, 0.7), (0.24, 0.55), (0.3, 1.0)), 1))
    return s.mat


def pooled(mat, rect, warm):
    """Lights a panel as a lamp over it would: full in the middle, falling away to the ends and the foot."""
    x, y, w, h = (v * 0.01 for v in rect)
    s = Shader.over(mat)
    coord, split = s.node("ShaderNodeTexCoord"), s.node("ShaderNodeSeparateXYZ")
    s.link(coord.outputs["Object"], split.inputs[0])

    def span(axis, low, high, *stops):
        n = s.node("ShaderNodeMapRange")
        s.link(split.outputs[axis], n.inputs[0])
        n.inputs[1].default_value, n.inputs[2].default_value = low, high
        return s.ramp(n.outputs[0], *stops)

    # Gold browns as it loses the light; steel and paint only darken.
    dark, dim = ((0.42, 0.25, 0.13, 1), (0.86, 0.76, 0.64, 1)) if warm else (0.24, 0.72)
    ends = span("X", x, x + w, (0.0, dark), (0.05, dim), (0.22, 1.0), (0.78, 1.0), (0.95, dim), (1.0, dark))
    foot = span("Z", -y - h, -y, (0.0, dark), (0.16, dim), (0.5, 1.12), (0.9, 1.04), (1.0, dim))
    paint = s.bsdf.inputs["Base Color"].links[0].from_socket
    s.to("Base Color", s.blend("MULTIPLY", s.blend("MULTIPLY", paint, ends, 1), foot, 1))
    return mat


def rim(s, size, left=0):
    """How far a point is from the nearest edge of a face of `size` pixels that starts at `left`."""
    w, h = size[0] * 0.01, size[1] * 0.01
    coord, split = s.node("ShaderNodeTexCoord"), s.node("ShaderNodeSeparateXYZ")
    s.link(coord.outputs["Object"], split.inputs[0])
    across = s.math("SUBTRACT", w / 2, s.math("ABSOLUTE", s.math("SUBTRACT", split.outputs["X"], left * 0.01 + w / 2), 0))
    down = s.math("SUBTRACT", h / 2, s.math("ABSOLUTE", s.math("ADD", split.outputs["Z"], h / 2), 0))
    return s.math("MINIMUM", across, down)


def wear(s, size, seed, left=0):
    """Paint knocked off the edges by years of use: bare metal shows in small
    chips along the rim, none in the middle."""
    edge = s.math("MULTIPLY", rim(s, size, left), 1.9)
    bare = s.math("SUBTRACT", s.math("SUBTRACT", s.noise(9, 7, offset=seed + 5, rough=0.62), edge), 0.6)
    chip = s.ramp(s.math("MULTIPLY", bare, 30), (0.0, 0.0), (0.6, 1.0))
    paint = s.bsdf.inputs["Base Color"].links[0].from_socket
    s.to("Base Color", s.blend("MIX", paint, srgb("#8f9296"), chip))
    s.bump(s.ramp(chip, (0.0, 1.0), (1.0, 0.0)), 0.35, 0.01)


def weathered(colour, seed, size):
    """Black paint on steel that has stood in damp rooms for decades: rust creeping in from the
    edges in blotches, bare metal where it has flaked, and scuffs where things have been dragged along it."""
    s = Shader("weathered", srgb(colour), 0.46, 0.0, 0.08)
    aged(s, srgb(colour), 0.3, seed, 0.6)
    paint = s.bsdf.inputs["Base Color"].links[0].from_socket
    # High where the paint has gone, less so the further in from the edge.
    gone = s.math("SUBTRACT", s.noise(3.2, 12, offset=seed + 3, rough=0.74), s.math("MULTIPLY", rim(s, size), 0.42))
    stain = s.ramp(gone, (0.36, 0.0), (0.56, 0.8))
    rust = s.ramp(gone, (0.515, 0.0), (0.56, 0.9))
    flaked = s.ramp(s.math("SUBTRACT", gone, s.math("MULTIPLY", s.noise(14, 6, offset=seed + 8), 0.16)), (0.485, 0.0), (0.50, 1.0))
    browns = s.ramp(s.noise(26, 8, offset=seed, rough=0.75), (0.3, srgb("#1d110b")), (0.52, srgb("#38231a")), (0.75, srgb("#5e3c28")))
    steel = s.ramp(s.noise(18, 6, offset=seed + 6), (0.3, srgb("#4b463f")), (0.7, srgb("#7d756a")))
    # Scuffs run mostly downwards, a few together, and only here and there.
    lines = s.ramp(s.noise(1, 6, (55, 1, 2.6), seed + 13, 0.62), (0.62, 0.0), (0.68, 1.0))
    where = s.ramp(s.noise(0.7, 3, offset=seed + 19), (0.52, 0.0), (0.68, 0.6))
    worn = s.blend("MIX", paint, srgb("#2b1b13"), stain)
    worn = s.blend("MIX", worn, srgb("#6f685f"), s.blend("MULTIPLY", lines, where, 1))
    s.to("Base Color", s.blend("MIX", s.blend("MIX", worn, browns, rust), steel, flaked))
    s.to("Roughness", s.ramp(gone, (0.42, 0.44), (0.54, 0.88)))
    s.bump(s.ramp(gone, (0.5, 1.0), (0.54, 0.2)), 0.5, 0.012)
    s.bump(s.noise(60, 4, offset=seed), 0.12, 0.004)
    return s.mat


def painted(colour, rough=0.34, seed=0.0, coat=0.35, worn=None):
    """Enamel over metal: slight orange peel under a clear coat."""
    s = Shader("painted", srgb(colour), rough, 0.0, coat)
    s.bump(s.noise(42, 2, offset=seed), 0.05, 0.004)
    s.to("Roughness", s.ramp(s.noise(1.6, 7, offset=seed + 3), (0.3, rough * 0.8), (0.75, rough * 1.35)))
    aged(s, srgb(colour), 0.2, seed, 0.84)
    if worn:
        wear(s, worn, seed)
    return s.mat


def sparkle(colour):
    """Metal-flake lacquer: tiny flakes lying at all angles under a deep clear coat."""
    s = Shader("sparkle", srgb(colour), 0.32, 0.55, 1.0)
    flakes = s.node("ShaderNodeTexVoronoi", Scale=95.0)
    s.link(s.coords(), flakes.inputs["Vector"])
    s.bump(flakes.outputs["Color"], 0.42, 0.006)
    base = srgb(colour)
    s.to("Base Color", s.ramp(flakes.outputs["Color"], (0.2, mix(base, (0, 0, 0, 1), 0.35)), (0.7, base), (0.95, mix(base, (1, 1, 1, 1), 0.34))))
    return s.mat


def powder(colour, seed=0.0, worn=None):
    """Powder coat: a fine even crackle, no gloss."""
    s = Shader("powder", srgb(colour), 0.58)
    s.bump(s.noise(34, 3, offset=seed), 0.42, 0.008)
    aged(s, srgb(colour), 0.24, seed)
    if worn:
        wear(s, worn, seed)
    return s.mat


def crinkle(colour, seed, worn, left=0):
    """Wrinkle paint on a rough casting: tight folds that catch the light, chipped along the edges."""
    s = Shader("crinkle", srgb(colour), 0.5, 0.0, 0.15)
    s.bump(s.noise(17, 5, offset=seed, rough=0.68), 0.75, 0.03)
    s.to("Roughness", s.ramp(s.noise(4, 6, offset=seed), (0.35, 0.38), (0.7, 0.66)))
    aged(s, srgb(colour), 0.42, seed)
    wear(s, worn, seed, left)
    return s.mat


def grip(colour):
    """Moulded rubber that has been stood on: fine pores, and dust ground into it."""
    s = Shader("grip", srgb(colour), 0.6)
    s.bump(s.noise(42, 6, rough=0.75), 0.4, 0.012)
    s.to("Roughness", s.ramp(s.noise(3, 6), (0.35, 0.46), (0.65, 0.78)))
    aged(s, srgb(colour), 0.5, 9)
    return s.mat


def knurled(colour):
    """Metal cut with a fine diamond grip."""
    s = Shader("knurled", srgb(colour), 0.5, 0.75)
    s.bump(s.node("ShaderNodeTexChecker", Scale=34.0).outputs[1], 0.5, 0.01)
    return s.mat


def satin(colour):
    """Fine satin enamel, for small parts."""
    s = Shader("satin", srgb(colour), 0.42, 0.25, 0.1)
    s.bump(s.noise(160, 2), 0.12, 0.002)
    s.to("Roughness", s.ramp(s.noise(6, 6), (0.3, 0.32), (0.7, 0.5)))
    return s.mat


def hammertone(colour, seed=0.0):
    """Hammered enamel: shallow pools with bright rims."""
    s = Shader("hammertone", srgb(colour), 0.3, 0.45, 0.5)
    pools = s.node("ShaderNodeTexVoronoi", Scale=9.0)
    pools.feature = "SMOOTH_F1"
    s.link(s.coords((1, 1, 1), seed), pools.inputs["Vector"])
    s.bump(pools.outputs["Distance"], 0.5, 0.03)
    return s.mat


def glass(colour):
    s = Shader("glass", srgb(colour), 0.12, 0.0, 1.0)
    s.set("Coat Roughness", 0.02)
    return s.mat


def spun(colour="#d4d7db", rough=0.26):
    """Metal turned on a lathe: the light lies on it in two fans that stay put as it turns."""
    s = Shader("spun", srgb(colour), rough, 1.0)
    s.set("Anisotropic", 0.85)
    tangent = s.node("ShaderNodeTangent")
    tangent.direction_type, tangent.axis = "RADIAL", "Y"
    s.link(tangent.outputs[0], s.bsdf.inputs["Tangent"])
    return s.mat


def paper(colour):
    """Pressed paper pulp, as speaker cones are."""
    s = Shader("paper", srgb(colour), 0.85)
    s.bump(s.noise(38, 6), 0.35, 0.006)
    return s.mat


def metal(colour="#cfd2d6", rough=0.16):
    s = Shader("metal", srgb(colour), rough, 1.0)
    s.to("Roughness", s.ramp(s.noise(14, 6), (0.3, rough * 0.7), (0.8, rough * 1.8)))
    return s.mat


def plastic(colour, rough=0.38, coat=0.0):
    s = Shader("plastic", srgb(colour), rough, 0.0, coat)
    s.bump(s.noise(130, 2), 0.05, 0.002)
    return s.mat


def cord(colour):
    """The bead of piping round a grille: soft plastic gone a little yellow and grubby."""
    s = Shader("cord", srgb(colour), 0.45)
    aged(s, mix(srgb(colour), (0.32, 0.22, 0.1, 1), 0.22), 0.1, 5)
    return s.mat


def rubber(colour="#121213"):
    s = Shader("rubber", srgb(colour), 0.62)
    s.bump(s.noise(70, 3), 0.18, 0.004)
    return s.mat


def glow(colour, strength):
    s = Shader("glow", srgb(colour), 0.2)
    s.set("Emission Color", srgb(colour))
    s.set("Emission Strength", strength)
    return s.mat


def weave(kind="plain", threads=20, size=640, seed=7):
    """Cloth drawn thread by thread. R is height, G is each thread's shade.
    "plain" is one colour, "thread" has a bright thread every few, "tweed" runs in diagonal bands."""
    import numpy as np

    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:size, 0:size] / size * threads
    ix, iy = x.astype(int), y.astype(int)
    fx, fy = x - ix - 0.5, y - iy - 0.5
    over = ((ix + iy) % 2).astype(bool) if kind != "tweed" else ((ix + iy) % 4 < 2)
    across, along = np.where(over, fx, fy), np.where(over, fy, fx)
    height = np.sqrt(np.clip(1 - (across / 0.47) ** 2, 0, 1)) * (0.62 + 0.38 * np.cos(along * np.pi * 0.92))
    warp, weft = rng.uniform(0.36, 0.6, threads), rng.uniform(0.36, 0.6, threads)
    if kind == "thread":
        warp[:: threads // 4] = 0.8
    if kind == "tweed":
        warp, weft = warp + 0.2, weft - 0.2
    shade = np.where(over, warp[ix], weft[iy]) * rng.uniform(0.85, 1.15, (threads, threads))[iy, ix]
    twist = 0.5 + 0.5 * np.sin((along * 5 + across * 3) * 2 * np.pi)
    shade = np.clip(shade * (0.35 + 0.65 * height) + rng.normal(0, 0.02, shade.shape), 0, 1)
    data = np.ones((size, size, 4), dtype=np.float32)
    data[..., 0], data[..., 1], data[..., 2] = height * (0.9 + 0.1 * twist), shade, 0
    image = bpy.data.images.new("weave", size, size, float_buffer=True)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(data.ravel())
    image.pack()
    return image


def grille_cloth(look, sheer=False):
    """The cloth that goes with a unit's lettering: script on silver-thread or tweed, block on plain."""
    kind = "plain"
    if look.get("logo") == "script":
        kind = "tweed" if look.get("panel") == "gold" or look["body"] > "#4" else "thread"
    return cloth(look["grille"], weave(kind), sheer=sheer)
