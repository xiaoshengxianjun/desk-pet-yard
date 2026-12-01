"""Bake the Chinese village dog or ginger tabby using the same studio as the farm pets."""
import argparse
import math
import bpy
from pet_art import ROOT, bake, empty, loft, material, oval, rgb, shape, studio


def tabby_stripes(coat):
    tree = coat.node_tree
    wave = tree.nodes.new("ShaderNodeTexWave")
    wave.bands_direction = "X"
    wave.inputs["Scale"].default_value = 1.5
    wave.inputs["Distortion"].default_value = 3.2
    ramp = tree.nodes.new("ShaderNodeValToRGB")
    for stop, pos, color in zip(ramp.color_ramp.elements, (.72, .95), ("de9a57", "aa683c")):
        stop.position, stop.color = pos, rgb(color)
    tree.links.new(wave.outputs["Fac"], ramp.inputs["Fac"])
    tree.links.new(ramp.outputs["Color"], tree.nodes.get("Principled BSDF").inputs["Base Color"])


def make_pet(species):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    if species == "dog":
        from village_dog import make_dog
        return make_dog()
    fur = material("guard hairs", "df9c5a")
    back = material("tabby saddle", "de9a57")
    tabby_stripes(back)
    cream = material("cream fur", "fff1d7")
    dark = material("dark eye", "241b18", .17)
    lining = material("ear velvet", "ca887e")
    nose = material("nose leather", "b97371", .48)
    iris = material("iris", "96ab6e", .3)
    root = empty("body bounce", (0, 0, 0))
    height = .79
    oval("body", (-.13, 0, height), (.71, .265, .32), back, root)
    oval("bib", (.39, 0, height + .06), (.23, .245, .30), cream, root)
    head = empty("neck joint", (.43, 0, height + .24), root)
    head.rotation_euler.z = -.75
    oval("cheeks", (.08, 0, .18), (.29, .365, .275), fur, head)

    ears = []
    eyes = []
    for side in (-1, 1):
        ear = empty("ear joint", (.02, side * .22, .37), head)
        ear.rotation_euler.x = -side * .22
        tip = .32
        for title, x, width, thickness, start, end, mat in [
            ("outer ear", 0, .152, .103, 0, tip, fur),
            ("ear lining", .072, .099, .034, .06, tip * .84, lining),
        ]:
            shape(title, [(x, start, width, thickness), (x, start+.06, width, thickness),
                          (x-.024, end*.73, width*.52, thickness*.56),
                          (x-.04, end, .012, .012)], mat, ear)
        ears.append((ear, side))
        eye = empty("eyelid", (.288, side * (.222), .225), head)
        eye.rotation_euler.z = side * .61
        oval("iris", (0, 0, 0), (.044, .086, .063), iris, eye)
        oval("pupil", (.032, 0, 0), (.024, .022, .051), dark, eye)
        oval("catchlight", (.052, -.012, .026), (.009, .015, .015), cream, eye)
        eyes.append(eye)
        oval("muzzle", (.343, side*.076, .091),
             (.092, .119, .084), cream, head)
        for i in range(3):
            lift = (i-1)*.055
            loft("whisker", [(.37, side*.14, .088, .009, .009),
                 (.40, side*.28, .09+lift*.5, .008, .007),
                 (.38, side*.45, .085+lift, .003, .003)], cream, head)
    cinnamon = material("tabby pencil marks", "975e36")
    for side in (-1, 1):
        loft("brow marking", [(.205,side*.048,.430,.010,.010),
             (.273,side*.068,.388,.025,.017),(.316,side*.086,.333,.012,.009)], cinnamon, head)
        for i in range(2):
            loft("cheek stripe", [(.015,side*.346,.251-i*.062,.020,.015),
                 (.137,side*.357,.235-i*.058,.025,.016),
                 (.205,side*.326,.209-i*.058,.008,.006)], cinnamon, head)
    oval("nose", (.425, 0, .147), (.056, .049, .047), nose, head)
    tail = empty("tail joint", (-.76, 0, height+.07), root)
    shape("raised tail", [(0,0,.077,.078),(-.18,.09,.09,.095),(-.29,.35,.079,.086),
          (-.31,.59,.067,.071),(-.39,.72,.063,.064),(-.47,.72,.056,.054)], back, tail)
    shape("curled tail tip", [(-.43,.72,.058,.060),(-.51,.72,.059,.057),
          (-.57,.65,.053,.051),(-.55,.57,.025,.026)], fur, tail)
    legs = []
    for front in (False, True):
        for side in (-1, 1):
            hip = empty("shoulder or hip", (.34 if front else -.55, side*.211, height-.075), root)
            length = height*.47
            knee = -.065 if front else .09
            shape("upper leg", [(0,.10,.13,.15),(0,-.07,.136,.146),
                  (knee,-length,.092,.098)], fur, hip)
            ankle = empty("lower leg", (knee,0,-length+.024), hip)
            foot_z = -(height-.075-length+.024)+.10
            shape("sock", [(0,.07,.093,.096),(0,-.035,.091,.095),
                  (.012,foot_z,.069,.07)], cream, ankle)
            oval("paw", (.062,0,foot_z), (.132,.09,.078), cream, ankle)
            legs.append((front, side, hip, ankle))
    snack = empty("treat", (.465, -.02, .008), head)
    fish = material("silver fish", "809da1")
    oval("fish", (0,-.07,0), (.055,.15,.058), fish, snack)
    for tilt in (-.45,.45):
        fin = oval("tail fin", (0,-.217,tilt*.056), (.019,.060,.033), fish, snack)
        fin.rotation_euler.x = -tilt

    def pose(action, phase):
        t = math.tau*phase
        moving = action in ("walk","run")
        fast = action == "run"
        root.location.z = (.045 if fast else .014)*(1-math.cos(2*t)) if moving else .007*math.sin(t)
        head.rotation_euler.y = .035*math.sin(t)
        head.rotation_euler.x = 0
        if action == "eat":
            head.rotation_euler.y = .36+.18*math.cos(2*t)
        elif action == "alert":
            head.rotation_euler.x = (-.19)*math.sin(t)
            head.rotation_euler.y = -.10*(1-math.cos(t))
        tail.rotation_euler.z = (.37)*math.sin((1)*t)
        tail.rotation_euler.y = .12*math.sin(t+.4)
        for eye in eyes:
            eye.scale.z = 1 - (.92*max(0, 1-abs(phase-.5)*12) if action=="idle" else 0)
        for ear, side in ears:
            ear.rotation_euler.y = (.16 if moving else .095)*math.sin(t+side*.5)
        for front, side, hip, ankle in legs:
            stride = t + (math.pi if not front else 0) + (math.pi if side>0 else 0)
            if fast:
                stride = t + (.6 if side>0 else 0) + (math.pi if front else 0)
            hip.rotation_euler.y = (.63 if fast else .31)*math.sin(stride) if moving else 0
            ankle.rotation_euler.y = (.50 if front else -.56)*max(0,math.cos(stride)) if moving else 0

        snack.scale = (1,1,1) if action=="eat" else (0,0,0)
    return pose, studio((-.08,0,.91), 2.62)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("species", choices=("dog","cat"))
    parser.add_argument("--sample", action="store_true")
    species = parser.parse_args().species
    pose, scene = make_pet(species)
    bake(ROOT/"assets"/species, "village" if species=="dog" else "tabby", pose, scene)
