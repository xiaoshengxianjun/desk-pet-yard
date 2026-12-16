"""Bake a hopping cream rabbit and a rosy piglet."""
import math
import sys

import bpy
from pet_art import ROOT, bake, empty, loft, material, oval, shape, studio


def make_pet(rabbit):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    coat = material("cream" if rabbit else "rose", "f6dfbf" if rabbit else "f6a69b")
    pink = material("inner ear", "f5a098" if rabbit else "db7474")
    blush = material("cheeks", "ffc1ae" if rabbit else "ff9389")
    deep = material("nostrils", "793e47")
    dark = material("chestnut", "331e26", .16)
    white = material("glint", "ffffff")
    hoof = material("hoof", "834844")
    root = empty("rise", (0, 0, 0))
    body = empty("hips", (-.16, 0, .47), root)
    oval("rump", (0, 0, .045), (.49, .372, .43) if rabbit else (.63, .392, .40), coat, body)
    if rabbit:
        oval("chest", (.27, 0, .135), (.31, .29, .335), coat, body, -.36)
    tail = empty("tail", (-.43 if rabbit else -.565, 0, .134), body)
    if rabbit:
        oval("puff", (-.117, 0, .021), (.155, .147, .147), white, tail)
    else:
        curl = []
        for i in range(25):
            t = i * math.tau / 16
            r = .12 - .0035*i
            curl.append((-.13 + r*math.cos(t), -.008*i, r*math.sin(t), .026, .026))
        loft("corkscrew", curl, pink, tail)
    head = empty("neck", (.486, 0, .409) if rabbit else (.601, 0, .194), body)
    oval("head", (0, 0, 0), (.373, .351, .348), coat, head)
    snout = empty("sniff", (.368, 0, -.059), head)
    if rabbit:
        oval("button nose", (.05, 0, -.003), (.041, .052, .035), pink, snout)
    else:
        oval("nose pad", (.018, 0, -.022), (.116, .186, .134), pink, snout)
    eyes, ears, legs = [], [], []
    for side in (-1, 1):
        ear = empty("ear", (-.121, side*.167, .216), head)
        if rabbit:
            oval("ear", (0, 0, .263), (.078, .125, .363), coat, ear)
            oval("lining", (.044, 0, .287), (.043, .086, .293), pink, ear)
            oval("muzzle", (.328, side*.079, -.112), (.092, .13, .098), white, head)
            for i in (-1, 1):
                loft("whisker", [(.37, side*.12, -.1, .006, .006),
                     (.415, side*.23, -.1+i*.023, .005, .005),
                     (.43, side*.36, -.107+i*.048, .001, .001)], hoof, head)
        else:
            shape("floppy ear", [(0, 0, .113, .069), (-.04, .13, .163, .086),
                  (.017, .236, .116, .053), (.135, .215, .014, .013)], coat, ear)
            oval("lining", (.031, 0, .123), (.031, .096, .086), pink, ear)
            oval("nostril", (.121, side*.069, -.018), (.019, .033, .053), deep, snout)
        ears.append((side, ear))
        eye = empty("eye", (.252, side*.238, .038), head)
        oval("eye", (0, 0, 0), (.061, .053, .077) if rabbit else (.048, .041, .056), dark, eye)
        oval("spark", (.038, side*.014, .031), (.014, .014, .014), white, eye)
        eyes.append(eye)
        oval("blush", (.214, side*.264, -.065), (.057, .034, .038), blush, head)
        for front in (False, True):
            x = (.325 if front else -.147) if rabbit else (.387 if front else -.37)
            leg = empty("leg", (x, side*.219, .006), body)
            if rabbit:
                if not front:
                    oval("haunch", (0, 0, -.096), (.26, .205, .29), coat, leg, -.4)
                else:
                    oval("arm", (.048, 0, -.166), (.098, .094, .226), coat, leg, -.27)
                oval("paw", (.142, 0, -.369), (.129 if front else .223, .099, .083), coat, leg)
            else:
                shape("trotter", [(0, 0, .139, .158), (0, -.17, .159, .15),
                      (0, -.317, .089, .09), (.01, -.396, .072, .079)], coat, leg)
                for toe in (-1, 1):
                    oval("hoof", (.037, .038*toe, -.394), (.091, .044, .059), hoof, leg)
            legs.append((side, front, leg))
    snack = empty("snack", (.353, 0, -.144) if rabbit else (.432, 0, -.189), head)
    if rabbit:
        shape("carrot", [(0, 0, .042, .043), (.146, -.04, .084, .086),
              (.27, -.073, .089, .089)], material("carrot", "fa7626"), snack)
        leaf = material("leaf", "68a841")
        for i in (-1, 0, 1):
            oval("leaf", (.317, .05*i, -.079+.037*i), (.097, .028, .038),
                 leaf, snack, -.4*i)
    else:
        oval("apple", (.063, 0, -.061), (.122, .124, .117), material("apple", "ce3030"), snack)
        oval("leaf", (.17, 0, .047), (.065, .033, .033), material("leaf", "75a944"), snack, -.46)

    def pose(action, phase):
        t = math.tau * phase
        fast = action == "run"
        moving = fast or action == "walk"
        eat = action == "eat"
        alert = action == "alert"
        hop = (1-math.cos(t))*.5 if rabbit else abs(math.sin(t))
        root.location.z = hop*((.184 if fast else .089) if rabbit else .052) if moving else 0
        body.rotation_euler.y = (.135*math.sin(t) if rabbit and moving else
                                 -.31 if rabbit and alert else .018*math.sin(t))
        head.rotation_euler.z = -.61 + .138*math.sin(t)
        head.rotation_euler.y = (.31 + .12*math.cos(2*t) if eat else
                                 -.15 if rabbit and alert else -.43 if alert else .064*math.sin(2*t))
        head.rotation_euler.x = (.22 if alert else .04)*math.sin(t)
        snout.location.z = -.059 + .013*math.sin(3*t)
        tail.rotation_euler.y = .32*math.sin(2*t)
        for side, ear in ears:
            ear.rotation_euler.x = -side*((.29 if rabbit else .23 if alert else .67) + .1*math.sin(t+side))
            ear.rotation_euler.y = (-.29 if rabbit else -.09) + .135*math.sin(t+side) - (.62 if rabbit and fast else 0)
            ear.rotation_euler.z = side*.25
        for eye in eyes:
            eye.scale.z = .09 if action == "idle" and phase == .5 else 1
        for side, front, leg in legs:
            reach = (.72 if fast else .39)*(-1 if front else 1)
            if moving:
                leg.rotation_euler.y = reach*(math.sin(t) if rabbit else side*math.sin(t))
            else:
                leg.rotation_euler.y = -.86 if rabbit and front and alert else 0
        snack.scale = (1, 1, 1) if eat else (0, 0, 0)
        snack.rotation_euler.y = .18*math.sin(2*t)
    return pose, studio((.05, 0, .94), 2.38) if rabbit else studio((.04, 0, .82), 2.67)


if __name__ == "__main__":
    species = sys.argv[1]
    skin = {"rabbit": "cream", "pig": "rose"}[species]
    bake(ROOT / "assets" / species, skin, *make_pet(species == "rabbit"))
