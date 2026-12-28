"""Renders the gear: blender -b -P tools/gearart/render.py -- <job.json>

make.mjs writes the job: which pieces, how each looks and what it measures.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy  # noqa: E402
import numpy as np  # noqa: E402

import amp  # noqa: E402
import cab  # noqa: E402
import controls  # noqa: E402
import mics  # noqa: E402
import pedal  # noqa: E402
import rack  # noqa: E402
import rooms  # noqa: E402
import studio  # noqa: E402

# For each shape: how high the camera stands, and who builds it.
SHAPES = {
    "amp": (3.2, amp.build),
    "cab": (3.2, cab.build),
    "pedal": (-7.5, pedal.build),
    "rocker": (-7.5, pedal.rocker),
    "rack": (0, rack.build),
}
# Parts with a size of their own: width, height, camera height, builder, and the margin at the left and top.
PARTS = {
    "lead": (48, 600, 0, lambda: pedal.lead(600)),
    "elbow": (48, 560, 0, lambda: pedal.elbow(560)),
    "box": (226, 338, -7.5, lambda: pedal.box((214, 314)), (6, 6)),
    "plate": (190, 500, 0, lambda: rack.plate((190, 500))),
    "end": (162, 532, 0, lambda: rack.end((162, 532))),
    "rail": (380, 16, 0, lambda: rack.rail((380, 16))),
    "bay": (190, 500, 0, lambda: rack.bay((190, 500))),
    # The mic stand and the room's pair.
    "stand": (152, 66, 0, mics.foot),
    "clamp": (40, 40, 0, mics.clamp),
    "weight": (20, 32, 0, mics.weight),
    "overheads": (340, 124, 0, mics.overheads),
}
SHEETS = {"toggle": controls.toggles, "footswitch": controls.footswitches, "jewel": controls.jewels, "rocker": controls.rockers}


def unit(u, job):
    rise, build = SHAPES[u["shape"]]
    left, top, right, bottom = u["margin"]
    _, _, w, h = u["geometry"]["size"]
    font = {k: bpy.data.fonts.load(v) for k, v in job["fonts"].items()}
    studio.world()
    studio.lights(w * studio.PX, h * studio.PX, 0.8 if u["shape"] in ("pedal", "rocker") else 1.0)
    studio.camera(-left, -top, w + right, h + bottom, rise)
    build(u["name"], u["look"], u["geometry"], font, u["seed"])
    return w + left + right, h + top + bottom


def part(name, job):
    if name.startswith("speaker"):
        w = h = 240
        rise, build, start = 0, lambda: cab.speaker(int(name[7:]), 240), (0, 0)
    elif name == "treadle":
        # Its front wall shows below the 262 of its face.
        w, h, rise, start = 174, 272, -7.5, (0, 0)
        build = lambda: pedal.mat((174, 262), bpy.data.fonts.load(job["fonts"]["block"]))  # noqa: E731
    else:
        w, h, rise, build, start = (*PARTS[name], (0, 0))[:5]
    studio.world()
    studio.lights(w * studio.PX, h * studio.PX)
    studio.camera(-start[0], -start[1], w - start[0], h - start[1], rise)
    build()
    return w, h


def mic(item):
    """A mic pointing up, its capsule 34 across and 52 down in a picture of 80 by 190."""
    studio.world()
    studio.lights(1.9, 1.9)
    studio.camera(-34, -52, 46, 138, 0)
    mics.mic(item["look"], item["clipWidth"], item["tail"])
    return 80, 190


def room(name):
    return rooms.boards() if name == "boards" else rooms.view(name)


def sheet(name):
    """Many copies of one control, so the light must not depend on where each stands."""
    tilt = 0
    if name.startswith("knob."):
        # An amp's knobs are seen from a little above, a pedal's from in front of it, a rack's straight on.
        kind, _, seat = name[5:].partition(".")
        tilt = 0 if kind == "rack" else -controls.SLANT if seat == "pedal" else controls.SLANT
        w, h = controls.strip(kind, tilt)
    else:
        w, h = SHEETS[name]()
    studio.world(0.5, 1.7)
    studio.sun()
    studio.flat_camera(w, h, tilt)
    return w, h


def round_alpha(path):
    """Sixteen steps of see-through instead of 256: WebP keeps them exactly, and in grille cloth that was most of the file."""
    image = bpy.data.images.load(path)
    data = np.empty(image.size[0] * image.size[1] * 4, dtype=np.float32)
    image.pixels.foreach_get(data)
    data[3::4] = np.round(data[3::4] * 15) / 15
    image.pixels.foreach_set(data)
    image.save(quality=80)


def small(path):
    """A third of the size beside it, for the chain and the browser: each pixel
    the mean of nine, so grille cloth doesn't shimmer as it would shrunk live."""
    image = bpy.data.images.load(path)
    w, h = image.size
    data = np.empty(w * h * 4, dtype=np.float32)
    image.pixels.foreach_get(data)
    data = data.reshape(h, w, 4)
    data = np.pad(data, ((0, -h % 3), (0, -w % 3), (0, 0)), mode="edge")
    data[..., :3] *= data[..., 3:]
    H, W = data.shape[0] // 3, data.shape[1] // 3
    data = data.reshape(H, 3, W, 3, 4).mean(axis=(1, 3))
    data[..., :3] /= np.maximum(data[..., 3:], 1e-4)
    out = bpy.data.images.new("small", W, H, alpha=True)
    out.pixels.foreach_set(data.ravel())
    out.file_format = "WEBP"
    out.filepath_raw = path.replace(".webp", ".small.webp")
    out.save(quality=80)


def lead(path, w, h, scale):
    """The guitar's lead alone, cut out of the picture just made: the interface lays it over the words it prints
    on the panel, so the lead hangs in front of them as it does in front of the panel."""
    if not any(o.get("lead") for o in bpy.data.objects):
        return
    for o in bpy.data.objects:
        if o.type == "MESH" or o.type == "CURVE":
            o.is_holdout = not o.get("lead")
    cut = path.replace(".webp", ".cut.png")
    studio.render(cut, w, h, scale, 24, 100, "PNG")
    whole, shape = bpy.data.images.load(path), bpy.data.images.load(cut)
    data, mask = (np.empty(whole.size[0] * whole.size[1] * 4, dtype=np.float32) for _ in range(2))
    whole.pixels.foreach_get(data)
    shape.pixels.foreach_get(mask)
    data[3::4] *= np.round(mask[3::4] * 15) / 15
    out = bpy.data.images.new("lead", whole.size[0], whole.size[1], alpha=True)
    out.pixels.foreach_set(data)
    out.file_format = "WEBP"
    out.filepath_raw = path.replace(".webp", ".lead.webp")
    out.save(quality=80)
    os.remove(cut)
    small(out.filepath_raw)


with open(sys.argv[sys.argv.index("--") + 1]) as file:
    job = json.load(file)
for item in job["items"]:
    studio.reset()
    kind = item["kind"]
    whole = {"unit": lambda: unit(item, job), "mic": lambda: mic(item), "part": lambda: part(item["type"], job)}
    w, h = whole[kind]() if kind in whole else {"room": room, "sheet": sheet}[kind](item["type"])
    path = os.path.join(job["out"], item["type"] + ".webp")
    studio.render(path, w, h, item["scale"], job["samples"], 74 if kind in ("unit", "room") else 88)
    if item.get("shape") == "cab":
        round_alpha(path)
    if kind == "unit" or (kind == "room" and item["type"] != "studio"):
        small(path)
    if kind == "unit":
        lead(path, w, h, item["scale"])
    print("done", item["type"], flush=True)
