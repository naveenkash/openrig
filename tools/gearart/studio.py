"""The studio every piece of gear is photographed in: camera, lights, render.

One Blender unit is 100 px of the interface. A unit's front plane is y = 0,
x runs right from its left edge and z down (negative) from its top edge, so
a measurement from the interface is a position here.
"""
import math

import bpy

PX = 0.01


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def use_gpu():
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for kind in ("METAL", "OPTIX", "CUDA", "HIP"):
        try:
            prefs.compute_device_type = kind
        except TypeError:
            continue
        prefs.get_devices()
        for device in prefs.devices:
            device.use = device.type == kind
        return True
    return False


def area(name, at, target, size, power, colour=(1, 1, 1)):
    data = bpy.data.lights.new(name, "AREA")
    data.shape = "RECTANGLE"
    data.size, data.size_y = size
    data.energy = power
    data.color = colour
    light = bpy.data.objects.new(name, data)
    light.location = at
    direction = [t - a for t, a in zip(target, at)]
    from mathutils import Vector

    light.rotation_euler = Vector(direction).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(light)
    return light


def world(ambient=0.36, sheen=1.0):
    """The room. Its walls light the gear a little (`ambient`); what shiny
    parts see in front of them is a white studio cove (`sheen`): bright above,
    falling away to a dark floor, with a soft window either side."""
    w = bpy.data.worlds.new("room")
    bpy.context.scene.world = w
    w.use_nodes = True
    tree = w.node_tree
    tree.nodes.clear()
    new, link = tree.nodes.new, tree.links.new
    split, coord = new("ShaderNodeSeparateXYZ"), new("ShaderNodeTexCoord")
    link(coord.outputs["Generated"], split.inputs[0])

    def ramp(socket, *stops):
        remap, r = new("ShaderNodeMapRange"), new("ShaderNodeValToRGB")
        remap.inputs["From Min"].default_value = -1
        link(socket, remap.inputs["Value"])
        link(remap.outputs[0], r.inputs[0])
        while len(r.color_ramp.elements) < len(stops):
            r.color_ramp.elements.new(0.5)
        for element, (at, v) in zip(r.color_ramp.elements, stops):
            element.position, element.color = at, (v, v, v, 1)
        return r.outputs[0]

    height = ramp(split.outputs["Z"], (0.0, 0.03), (0.38, 0.1), (0.47, 0.4), (0.56, 0.95), (0.72, 1.25), (1.0, 0.5))
    sides = ramp(split.outputs["X"], (0.0, 1.2), (0.2, 0.4), (0.36, 0.42), (0.47, 1.3), (0.55, 1.12), (0.68, 0.36), (0.85, 0.3), (1.0, 0.7))
    cove = new("ShaderNodeMix")
    cove.data_type, cove.blend_type = "RGBA", "MULTIPLY"
    cove.inputs["Factor"].default_value = 1
    link(height, cove.inputs[6])
    link(sides, cove.inputs[7])
    room, front = new("ShaderNodeBackground"), new("ShaderNodeBackground")
    room.inputs["Color"].default_value = (0.94, 0.96, 1.0, 1)
    room.inputs["Strength"].default_value = ambient
    front.inputs["Strength"].default_value = sheen
    warm = new("ShaderNodeMix")
    warm.data_type, warm.blend_type = "RGBA", "MULTIPLY"
    warm.inputs["Factor"].default_value = 1
    link(cove.outputs[2], warm.inputs[6])
    warm.inputs[7].default_value = (1, 0.95, 0.87, 1)
    link(warm.outputs[2], front.inputs["Color"])
    path, choose, out = new("ShaderNodeLightPath"), new("ShaderNodeMixShader"), new("ShaderNodeOutputWorld")
    link(path.outputs["Is Glossy Ray"], choose.inputs[0])
    link(room.outputs[0], choose.inputs[1])
    link(front.outputs[0], choose.inputs[2])
    link(choose.outputs[0], out.inputs[0])


def lights(width, height, strength=1.0):
    """A big soft key from the upper left, a cool fill on the right and a strip overhead."""
    cx, cz = width / 2, -height / 2
    reach = max(width, height)
    k = strength * (reach / 9) ** 2
    area("key", (cx - reach * 0.75, -reach * 1.15, cz + reach * 1.15), (cx, 0, cz), (reach * 0.8, reach * 0.55), 4000 * k, (1, 0.93, 0.82))
    area("fill", (cx + reach * 1.2, -reach * 1.0, cz + reach * 0.15), (cx, 0, cz), (reach * 0.5, reach * 0.9), 520 * k, (0.84, 0.91, 1))
    area("strip", (cx, reach * 0.12, cz + reach * 1.1), (cx, 0.6, cz), (reach * 1.3, reach * 0.18), 900 * k)


def camera(left, top, right, bottom, rise=3.2, away=34.0, target_y=0.0):
    """Looks straight at the front plane from a little above it.

    The lens is shifted, as an architect's is, so the front stays a true
    rectangle (the interface's controls lie on it) while the top shows.
    Arguments are interface pixels. `rise` below zero shows the underside.
    """
    x0, x1, z0, z1 = left * PX, right * PX, -bottom * PX, -top * PX
    w, h = x1 - x0, z1 - z0
    data = bpy.data.cameras.new("camera")
    data.sensor_fit = "HORIZONTAL"
    data.sensor_width = 36
    data.lens = 36 * away / w
    data.shift_y = -rise / w
    data.clip_end = 500
    cam = bpy.data.objects.new("camera", data)
    cam.location = ((x0 + x1) / 2, target_y - away, (z0 + z1) / 2 + rise)
    cam.rotation_euler = (math.pi / 2, 0, 0)
    bpy.context.collection.objects.link(cam)
    bpy.context.scene.camera = cam
    return w, h


def render(path, width_px, height_px, scale, samples, quality, file_format="WEBP"):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "GPU" if use_gpu() else "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 8
    scene.render.film_transparent = True
    scene.render.resolution_x = round(width_px * scale)
    scene.render.resolution_y = round(height_px * scale)
    scene.render.image_settings.file_format = file_format
    scene.render.image_settings.quality = quality
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Khronos PBR Neutral"
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def sun():
    data = bpy.data.lights.new("sun", "SUN")
    data.energy, data.angle, data.color = 3.6, math.radians(28), (1, 0.965, 0.91)
    light = bpy.data.objects.new("sun", data)
    light.rotation_euler = (math.radians(48), 0, math.radians(-38))
    bpy.context.collection.objects.link(light)


def flat_camera(width, height, tilt=0):
    """With no perspective, so every copy on a sheet looks the same. `tilt` is how many
    degrees above straight on it stands (below zero, beneath)."""
    data = bpy.data.cameras.new("camera")
    data.type, data.sensor_fit = "ORTHO", "HORIZONTAL"
    data.ortho_scale = width * PX
    cam = bpy.data.objects.new("camera", data)
    lean = math.radians(tilt)
    cam.location = (width * PX / 2, -30 * math.cos(lean), -height * PX / 2 / math.cos(lean) + 30 * math.sin(lean))
    cam.rotation_euler = (math.pi / 2 - lean, 0, 0)
    bpy.context.collection.objects.link(cam)
    bpy.context.scene.camera = cam
