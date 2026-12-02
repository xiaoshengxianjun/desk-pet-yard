"""Bake a jade Chinese dragon or an orange corn snake into the shared pet atlas."""
import argparse
import math

import bpy
from mathutils import Vector

from pet_art import ROOT, aim, bake, empty, finish, loft, material, oval, studio

TAU = math.tau


def stroke(name, points, mat, parent):
    return loft(name, [(x, y, z, r, r) for x, y, z, r in points], mat, parent)


def body_mesh(dragon, root, coat, belly, marking):
    """Continuous skin with dorsal markings. Update cross sections in place for each pose."""
    rings, sides = 65, 24
    mesh = bpy.data.meshes.new("spine skin")
    faces = []
    for i in range(rings - 1):
        for j in range(sides):
            a, b = i * sides + j, i * sides + (j + 1) % sides
            faces.append((a, b, b + sides, a + sides))
    faces += [tuple(reversed(range(sides))), tuple(range((rings - 1) * sides, rings * sides))]
    mesh.from_pydata([(0, 0, 0)] * (rings * sides), [], faces)
    obj = bpy.data.objects.new("sculpted body", mesh)
    bpy.context.collection.objects.link(obj)
    finish(obj, coat, root)
    mesh.materials.append(belly)
    mesh.materials.append(marking)
    for i in range(rings - 1):
        for j in range(sides):
            a = TAU * (j + .5) / sides
            z = math.sin(a)
            # Offset the saddle edges down the flanks of the corn snake.
            saddle = math.cos(TAU * (i / 7.8 + .10 * math.cos(a))) + z
            face = mesh.polygons[i * sides + j]
            if z < -.40:
                face.material_index = 1
            elif not dragon and saddle > .97:
                face.material_index = 2
    def bend(path):
        points = [path(i / (rings - 1)) for i in range(rings)]
        verts = []
        for i, p in enumerate(points):
            u = i / (rings - 1)
            tangent = (points[min(i+1, rings-1)] - points[max(0, i-1)]).normalized()
            side = Vector((0, 0, 1)).cross(tangent).normalized()
            top = tangent.cross(side)
            r = (.009 + (.22 if dragon else .145) * min(1., u * 2.6) ** .88)
            r *= 1 - (.42 if dragon else .54) * max(0, (u - .66) / .34)
            for j in range(sides):
                a = TAU * j / sides
                verts.extend(p + r * (math.cos(a) * side + .92 * math.sin(a) * top))
        mesh.vertices.foreach_set("co", verts)
        mesh.update()
    return bend


def make_pet(dragon):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    root = empty("pose", (0, 0, 0))
    green = material("jade scales" if dragon else "apricot scales", "339e89" if dragon else "e89d54", .43)
    ivory = material("warm belly", "f5dfac")
    accent = material("gold crest" if dragon else "cinnamon saddles", "e3a443" if dragon else "ad4b34")
    dark = material("eye and nostril", "292324", .24)
    iris = material("amber iris", "e7ad57", .29)
    glint = material("catchlight", "fff6da")
    rose = material("tongue", "b45165")
    bend = body_mesh(dragon, root, green, ivory, accent)
    head = empty("head pivot", (0,0,0), root)
    width = .24 if dragon else .16
    oval("cheeks", (.085,0,.025), (.28 if dragon else .225,width,.205 if dragon else .125), green, head)
    oval("lower jaw", (.233,0,-.049), (.199,width*.85,.084 if dragon else .060), ivory, head)
    oval("snout", (.26,0,.018), (.205,width*.86,.116 if dragon else .079), green, head)
    eyes = []
    for s in (-1,1):
        eye = empty("eye socket", (.164,s*width*.91,.098 if dragon else .074), head)
        eye.rotation_euler.z = s*.65
        oval("iris", (0,0,0), (.056,.070,.073) if dragon else (.043,.052,.050), iris, eye)
        oval("pupil", (.035,0,.002), (.033,.043,.052) if dragon else (.020,.028,.036), dark, eye)
        oval("reflection", (.057 if dragon else .048,-.008,.022), (.010,.013,.012), glint, eye)
        eyes.append(eye)
        oval("nostril", (.414,s*width*.48,.06), (.023,.016,.012), dark, head)
    tongue = empty("forked tongue", (.422,0,-.012),head)
    stroke("tongue", [(0,0,0,.015),(.10,0,-.017,.012),(.16,0,-.026,.008)],rose,tongue)
    for s in (-1,1):
        stroke("fork", [(.13,0,-.021,.009),(.19,s*.028,-.024,.007),(.23,s*.047,-.02,.001)],rose,tongue)

    spines, legs = [], []
    if dragon:
        for s in (-1,1):
            stroke("antler", [(0,s*.12,.12,.060),(-.07,s*.14,.26,.052),
                   (-.14,s*.17,.36,.035),(-.20,s*.21,.45,.004)],accent,head)
            stroke("tine", [(-.085,s*.15,.28,.032),(-.055,s*.17,.36,.025),
                   (-.034,s*.18,.42,.004)],accent,head)
            stroke("leaf ear", [(-.03,s*.12,.12,.047),(-.11,s*.22,.18,.068),
                   (-.21,s*.27,.22,.004)],green,head)
            stroke("eyebrow", [(.235,s*.165,.15,.025),(.14,s*.206,.19,.034),
                   (.035,s*.19,.20,.006)],accent,head)
            stroke("whisker", [(.34,s*.14,.048,.018),(.41,s*.23,.01,.014),
                   (.39,s*.32,-.055,.012),(.24,s*.41,-.063,.010),
                   (.15,s*.44,.015,.006),(.17,s*.46,.075,.002)],ivory,head)
        for u in (.19,.30,.41,.52,.63,.74,.84,.92):
            tuft = empty("dorsal crest", (0,0,0),root)
            stroke("swept fin", [(0,0,0,.052),(-.045,0,.084,.044),(-.108,0,.13,.004)],accent,tuft)
            spines.append((u,tuft))
        for u in (.43,.72):
            for s in (-1,1):
                leg = empty("limb", (0,0,0), root)
                stroke("folded leg", [(0,0,.02,.076),(-.048,s*.09,-.105,.067),
                       (.025,s*.13,-.195,.043),(.09,s*.15,-.215,.042)],green,leg)
                for toe in (-1,0,1):
                    stroke("toe", [(.07,s*.15,-.210,.025),(.15,s*.15+toe*.032,-.22,.018),
                           (.182,s*.15+toe*.048,-.21,.004)],ivory,leg)
                legs.append((u,s,leg))
    food = oval("pearl fruit" if dragon else "egg", (.47,-.012,-.047),
                (.083,.072,.088), material("snack","dd7851" if dragon else "f1dfb5"),head)
    def pose(action, phase):
        t = phase * TAU
        moving = action in ("walk","run")
        fast = action == "run"
        def path(u):
            wave = math.sin(TAU * u * 1.18 - t)
            if dragon:
                x = -1.35 + 2.17*u
                y = (.19 if moving else .09)*wave
                z = .53 + .24*math.sin(2.4*math.pi*u+.65) + .54*u**4
                z += (.135 if fast else .065 if moving else .028)*math.sin(t-4*u)
            else:
                x = -1.32 + 2.11*u
                # u increases from tail to head; forward slithering sends bends toward the tail.
                phase_offset = t if moving else .12*math.sin(t)
                sway = .58 if fast else .48 if moving else .35
                y = sway*math.sin(TAU*1.45*u + phase_offset)
                z = .14 + .47*u**5 + .033*u*math.sin(t + 2*u)
            if action == "eat":
                z -= .24*u**4*(.58+.42*math.cos(t))
            if action == "alert":
                z += .21*u**4*(.65+.35*math.cos(t))
            return Vector((x,y,z))
        bend(path)
        head.location = path(1)
        head.rotation_euler = (.07*math.sin(t), .22*math.cos(t) if action=="eat" else -.06*math.sin(t),
                               -.52 + (.22 if action=="alert" else .12)*math.sin(t))
        for eye in eyes:
            eye.scale.z = 1 - (.88*max(0,1-abs(phase-.5)*10) if dragon and action=="idle" else 0)
        extension = max(0, math.sin(t)) if not dragon and action != "eat" else 0
        tongue.scale = (extension, extension, extension)
        food.hide_render = action != "eat"
        for u,tuft in spines:
            tuft.location = path(u) + Vector((0,0,.11 if u<.3 or u>.84 else .17))
        for u,s,leg in legs:
            leg.location = path(u) + Vector((0,s*.14,-.07))
            leg.rotation_euler.y = (.65 if fast else .39 if moving else .09)*math.sin(t+s*1.5+u*10)
    scene = studio((0,0,.85),3.25 if dragon else 3.1)
    if not dragon:
        scene.camera.location = (3,-10,6.5)
        aim(scene.camera,(0,0,.87))
    return pose,scene


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("species", choices=("dragon","snake"))
    parser.add_argument("--sample", action="store_true")
    species = parser.parse_args().species
    pose,scene = make_pet(species == "dragon")
    bake(ROOT/"assets"/species,"jade" if species=="dragon" else "corn",pose,scene)
