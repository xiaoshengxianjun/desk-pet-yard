"""Shared meshes, studio lighting and atlas layout for the desk pets."""
import json
import math
import os
import sys
from pathlib import Path

import bpy
from mathutils import Vector
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
LAYOUT = json.loads((ROOT / "assets" / "animations.json").read_text(encoding="utf-8"))
SIZE = LAYOUT["width"], LAYOUT["height"]


def rgb(hex_value):
    def linear(c):
        x = int(c, 16) / 255
        return x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4
    return tuple(linear(hex_value[i:i + 2]) for i in (0, 2, 4)) + (1,)


def material(name, color, roughness=.8):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = rgb(color)
    shader.inputs["Roughness"].default_value = roughness
    return mat


def empty(name, at, parent=None):
    obj = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(obj)
    obj.parent = parent
    obj.location = at
    return obj


def finish(obj, mat, parent):
    obj.parent = parent
    obj.data.materials.append(mat)
    for face in obj.data.polygons:
        face.use_smooth = True
    return obj


def oval(name, at, scale, mat, parent, tilt=0):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=12)
    obj = bpy.context.object
    obj.name = name
    obj.location, obj.scale = at, scale
    obj.rotation_euler.y = tilt
    return finish(obj, mat, parent)


def loft(name, rings, mat, parent):
    """Cross-sections along an XZ centreline, with Y and profile radii."""
    sides = 16
    vertices, faces = [], []
    for i, (x, y, z, width, height) in enumerate(rings):
        a, b = rings[max(0, i-1)], rings[min(len(rings)-1, i+1)]
        dx, dz = b[0] - a[0], b[2] - a[2]
        norm = math.hypot(dx, dz) or 1
        for j in range(sides):
            angle = math.tau * j / sides
            h = height * math.sin(angle)
            vertices.append((x - h * dz/norm, y + width * math.cos(angle), z + h * dx/norm))
        if i:
            for j in range(sides):
                k, l = (i-1)*sides+j, (i-1)*sides+(j+1)%sides
                faces.append((k, l, l+sides, k+sides))
    faces.extend([tuple(reversed(range(sides))),
                  tuple(range(len(vertices)-sides, len(vertices)))])
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    sub = obj.modifiers.new("smooth profile", "SUBSURF")
    sub.levels = sub.render_levels = 1
    return finish(obj, mat, parent)


def shape(name, points, mat, parent):
    return loft(name, [(x, 0, z, w, h) for x, z, w, h in points], mat, parent)


def aim(obj, point):
    obj.rotation_euler = (Vector(point)-obj.location).to_track_quat("-Z","Y").to_euler()


def studio(target, camera_scale):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 8
    scene.cycles.use_denoising = True
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 5
    scene.render.film_transparent = True
    scene.render.resolution_x, scene.render.resolution_y = SIZE
    scene.render.resolution_percentage = 100
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"
    scene.world = bpy.data.worlds.new("Daylight")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes.get("Background").inputs[0].default_value = (.76,.81,.88,1)
    scene.world.node_tree.nodes.get("Background").inputs[1].default_value = .55


    bpy.ops.object.camera_add(location=(4.5,-12,3.3))
    camera = bpy.context.object
    aim(camera,target)
    camera.data.type, camera.data.ortho_scale = "ORTHO", camera_scale
    scene.camera = camera
    for at, power, size in [((3,-5,7),480,5),((-4,2,5),480,4),((3,4,3),100,3)]:
        bpy.ops.object.light_add(type="AREA",location=at)
        light = bpy.context.object
        light.data.energy, light.data.shape, light.data.size = power,"DISK",size
        aim(light,(0,0,1.4))


    return scene

def bake(directory, skin, pose, scene):
    import tempfile
    directory.mkdir(parents=True, exist_ok=True)
    columns, rows = LAYOUT["columns"], LAYOUT["rows"]
    atlas = Image.new("RGBA", (columns * SIZE[0], rows * SIZE[1]))
    with tempfile.TemporaryDirectory() as temp:
        for action, clip in LAYOUT["actions"].items():
            count = clip["count"]
            for frame in range(count):
                pose(action, frame / count)
                scene.render.filepath = os.path.join(temp, "frame.png")
                bpy.ops.render.render(write_still=True)
                with Image.open(scene.render.filepath) as tile:
                    if "--sample" in sys.argv:
                        tile.save(os.environ.get("PET_PREVIEW", str(Path(tempfile.gettempdir()) / "desk-pet-sample.png")))
                        return
                    index = clip["first"] + frame
                    atlas.paste(tile, (index % columns * SIZE[0], index // columns * SIZE[1]))
            print(f"Finished {skin} / {action}", flush=True)
    atlas.save(directory / (skin + ".png"), optimize=True)
    portrait = atlas.crop((0, 0, *SIZE))
    portrait.save(directory / (skin + "-portrait.png"), optimize=True)
    return portrait
