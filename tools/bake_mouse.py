"""Bake a pearl-grey mouse with a curling tail and a sunflower seed."""
import math

import bpy
from pet_art import ROOT, bake, empty, loft, material, oval, shape, studio


def make_mouse():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    fur = material("dove grey", "908c92")
    cream = material("milk", "f4e3d4")
    pink = material("ear velvet", "e99f9f")
    paws = material("rose toes", "de9890")
    dark = material("blackberry eyes", "251e24", .16)
    white = material("reflection", "ffffff")
    root = empty("feet", (0, 0, 0))
    body = empty("hips", (-.15, 0, .41), root)
    oval("haunches", (0, 0, .015), (.46, .34, .375), fur, body)
    oval("chest", (.245, 0, .095), (.33, .295, .33), fur, body)
    oval("bib", (.35, 0, .035), (.25, .265, .29), cream, body)
    tail = empty("tail root", (-.48, 0, .29), root)
    curl = loft("tail", [(0,0,0,.048,.048),(-.18,-.04,-.17,.042,.042),
                  (-.46,-.12,-.22,.032,.032),(-.76,-.10,-.16,.028,.028),
                  (-.85,0,.06,.024,.024),(-.76,.08,.23,.020,.020),
                  (-.59,.11,.23,.014,.014),(-.55,.12,.13,.004,.004)], paws, tail)
    curl.modifiers[0].render_levels = 2
    head = empty("neck", (.46, 0, .35), body)
    oval("head", (0,0,0), (.355,.327,.32), fur, head)
    shape("muzzle", [(.12,0,.28,.23),(.30,-.037,.234,.17),
                     (.478,-.082,.11,.079),(.522,-.082,.063,.042)], fur, head)
    nose = oval("sniff", (.522,0,-.066), (.059,.073,.056),
                material("nose", "bf6873", .36), head)
    whiskers = material("whiskers", "675763")
    eyes, ears, legs, arms = [], [], [], []
    for side in (-1, 1):
        ear = empty("ear base", (-.132,side*.205,.183), head)
        ear.rotation_euler.z = side*.55
        oval("shell", (0,0,.115), (.077,.207,.218), fur, ear)
        oval("lining", (.041,0,.117), (.048,.165,.173), pink, ear)
        ears.append((side, ear))
        eye = empty("eye", (.235,side*.217,.057), head)
        oval("eye", (0,0,0), (.061,.059,.072), dark, eye)
        oval("spark", (.037,-.039,.034), (.014,.014,.015), white, eye)
        eyes.append(eye)
        oval("whisker pad", (.365,side*.091,-.124), (.125,.117,.094), cream, head)
        for level in (-1,0,1):
            loft("whisker", [(.398,side*.14,-.115,.007,.007),
                 (.45,side*.30,-.107+.04*level,.006,.006),
                 (.51,side*.46,-.135+.092*level,.002,.002)], whiskers, head)
        leg = empty("back leg", (-.19,side*.226,.302), root)
        oval("thigh", (0,0,0), (.193,.149,.213), fur, leg)
        oval("foot", (.103,0,-.204), (.178,.084,.062), paws, leg)
        legs.append((side, leg))
        arm = empty("shoulder", (.325,side*.201,.142), body)
        oval("arm", (.065,0,-.092), (.085,.081,.16), fur, arm, -.54)
        oval("hand", (.17,-side*.034,-.203), (.093,.068,.058), paws, arm)
        arms.append((side, arm))
    seed = empty("seed", (.661,-.122,.008), body)
    oval("husk", (0,0,0), (.098,.118,.16), material("seed", "564038"), seed, -.24)
    oval("stripe", (.01,-.114,0), (.022,.012,.114), cream, seed, -.24)

    def pose(action, phase):
        t = math.tau * phase
        fast = action == "run"
        moving = fast or action == "walk"
        eating = action == "eat"
        body.rotation_euler.y = .40 if moving else -.14 if action == "alert" else .03*math.sin(t)
        root.location.z = (.071 if fast else .021)*(1-math.cos(2*t)) if moving else 0
        head.rotation_euler.z = -.54 + .12*math.sin(t)
        head.rotation_euler.y = .23+.095*math.sin(2*t) if eating else -.06*math.sin(t)
        head.rotation_euler.x = .19*math.sin(t) if action == "alert" else 0
        nose.location.z = -.066 + .013*math.sin(3*t)
        tail.rotation_euler.z = (.40 if moving else .22)*math.sin(t)
        tail.rotation_euler.y = .12*math.sin(t+.5) + (.16 if moving else .01)
        for side, ear in ears:
            ear.rotation_euler.y = .13*math.sin(t + side)
        for eye in eyes:
            eye.scale.z = .09 if action == "idle" and phase == .5 else 1
        for side, leg in legs:
            leg.location.x = -.19 + (side*.166*math.sin(t) if moving else 0)
            leg.location.z = .302 + (.087*max(0,side*math.cos(t)) if moving else 0)
        for side, arm in arms:
            arm.rotation_euler.y = -.55 if eating else .48 + side*.58*math.sin(t) if moving else -.18
            arm.location.y = side*.201 - (.116 if eating else 0)
            arm.rotation_euler.x = -side*(.27 if eating else .10)
        seed.scale = (1,1,1) if eating else (0,0,0)
        seed.location.z = .008 + .024*math.sin(2*t)
    return pose, studio((-.13,0,.84), 2.48)


if __name__ == "__main__":
    bake(ROOT / "assets/mouse", "pearl", *make_mouse())
