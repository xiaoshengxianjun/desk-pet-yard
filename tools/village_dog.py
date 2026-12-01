"""Blender model and poses for the yellow short-coated Chinese village dog."""
import math

import bpy
from pet_art import empty, loft, material, oval, rgb, shape, studio


def shaded_coat(name, low, high):
    mat = material(name, high, .79)
    nodes = mat.node_tree.nodes
    noise = nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 58
    noise.inputs["Detail"].default_value = 2
    ramp = nodes.new("ShaderNodeValToRGB")
    for stop, color in zip(ramp.color_ramp.elements, (low, high)):
        stop.color = rgb(color)
    shader = nodes.get("Principled BSDF")
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .16
    bump.inputs["Distance"].default_value = .006
    for source, dest in [(noise.outputs["Fac"], ramp.inputs["Fac"]),
                         (ramp.outputs["Color"], shader.inputs["Base Color"]),
                         (noise.outputs["Fac"], bump.inputs["Height"]),
                         (bump.outputs["Normal"], shader.inputs["Normal"])]:
        mat.node_tree.links.new(source, dest)
    return mat


def muzzle_coat():
    mat = shaded_coat("sand to charcoal muzzle", "b37f50", "c4925b")
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    coords = nodes.new("ShaderNodeTexCoord")
    axis = nodes.new("ShaderNodeSeparateXYZ")
    links.new(coords.outputs["Generated"], axis.inputs[0])
    fade = nodes.new("ShaderNodeValToRGB")
    fade.color_ramp.interpolation = "EASE"
    for stop, position in zip(fade.color_ramp.elements, (.54, .94)):
        stop.position = position
    links.new(axis.outputs["X"], fade.inputs[0])
    mix = nodes.new("ShaderNodeMixRGB")
    shader = nodes.get("Principled BSDF")
    links.new(shader.inputs["Base Color"].links[0].from_socket, mix.inputs[1])
    links.new(fade.outputs["Color"], mix.inputs[0])
    mix.inputs[2].default_value = rgb("665143")
    links.new(mix.outputs[0], shader.inputs["Base Color"])
    return mat


def nose_pad(head):
    skin = material("nose leather", "332c29", .53)
    pad = oval("tapered nose pad", (.491, 0, .058), (.055, .088, .052), skin, head)
    # A broad upper rim and narrower lower point follow the end of the snout.
    for vertex in pad.data.vertices:
        vertex.co.y *= .90 + .22 * vertex.co.z
    for side in (-1, 1):
        cutter = oval("nostril recess", (.529, side*.050, .070),
                      (.026, .025, .014), skin, head)
        cutter.rotation_euler.x = side*.28
        cavity = pad.modifiers.new("nostril", "BOOLEAN")
        cavity.operation = "DIFFERENCE"
        cavity.object = cutter
        bpy.context.view_layer.objects.active = pad
        bpy.ops.object.modifier_apply(modifier=cavity.name)
        bpy.data.objects.remove(cutter, do_unlink=True)


def make_dog():
    tan = shaded_coat("wheat guard hairs", "a86c39", "d8a263")
    buff = shaded_coat("buff undercoat", "c99863", "efd3a4")
    sable = material("ear rims", "946236")
    leather = material("nose and lips", "302923", .37)
    amber = material("brown iris", "795331", .26)
    pupil = material("pupil", "231e19", .16)
    light = material("eye reflection", "fff7e6")
    pink = material("inner ear", "bd896a")
    tongue_mat = material("tongue", "bb807a")

    root = empty("spine", (0,0,0))
    # Continuous loin, tucked flank, deep brisket, and sloping withers.
    shape("trunk", [(-1.00,1.03,.07,.12),(-.91,1.07,.24,.30),(-.72,1.08,.30,.36),
          (-.46,1.09,.26,.30),(-.20,1.06,.26,.30),(.08,1.04,.32,.40),
          (.32,1.08,.33,.43),(.48,1.15,.28,.37),(.55,1.20,.18,.23)], tan, root)
    neck = empty("base of neck", (.30,0,1.17), root)
    shape("ruff", [(-.08,-.09,.265,.30),(.06,.04,.28,.31),(.16,.23,.245,.27),
          (.26,.41,.205,.215),(.33,.48,.17,.18)], tan, neck)
    head = empty("poll", (.26,0,.45), neck)
    head.rotation_euler.z = -.41
    shape("wedge shaped skull", [(-.21,.08,.07,.10),(-.15,.09,.20,.22),
          (.01,.095,.255,.255),(.17,.09,.238,.226),(.29,.064,.163,.142),
          (.36,.038,.140,.103),(.428,.018,.114,.081),
          (.490,.026,.085,.065),(.509,.029,.060,.045)], muzzle_coat(), head)
    shape("lower jaw", [(.20,-.040,.13,.075),(.30,-.065,.113,.059),
          (.43,-.044,.090,.041),(.505,-.018,.060,.028)], buff, head)
    nose_pad(head)
    ears, eyes = [], []
    for side in (-1,1):
        eye = empty("eye socket", (.184,side*.196,.161), head)
        eye.rotation_euler.z = side*.88
        oval("almond eyelid", (0,0,0), (.044,.068,.048), leather, eye, -.08)
        oval("iris", (.024,0,0), (.029,.048,.041), amber, eye)
        oval("pupil", (.045,0,0), (.014,.027,.032), pupil, eye)
        oval("catch light", (.058,-.009,.014), (.006,.010,.009), light, eye)
        eyes.append(eye)
        oval("brow", (.183,side*.189,.227), (.073,.043,.029), buff, head, -.13)
        loft("lip", [(.31,side*.134,-.025,.009,.008),
             (.40,side*.114,-.032,.008,.007),(.49,side*.080,-.016,.004,.005)], leather, head)
        ear = empty("ear root", (-.052,side*.158,.239), head)
        ear.rotation_euler.x = -side*(.21 if side<0 else .30)
        shape("triangular pinna", [(0,0,.109,.077),(-.01,.08,.127,.066),
              (-.043,.19,.085,.046),(-.068,.30,.026,.019),(-.071,.315,.007,.007)], sable, ear)
        shape("velvet lining", [(.065,.039,.069,.015),(.053,.095,.090,.019),
              (.005,.181,.051,.014),(-.046,.255,.010,.006)], pink, ear)
        ears.append((side,ear))
    tongue = oval("tongue tip", (.443,-.018,-.057), (.06,.050,.058), tongue_mat, head, -.5)

    tail = empty("tail root", (-.88,0,1.18), root)
    shape("curving brush", [(0,0,.086,.091),(-.13,.035,.096,.11),(-.24,.18,.112,.12),
          (-.28,.35,.113,.115),(-.235,.51,.096,.100),(-.12,.59,.083,.082),
          (.006,.58,.062,.064),(.086,.50,.034,.039),(.095,.45,.010,.009)], tan, tail)
    legs = []
    for front in (False,True):
        for side in (-1,1):
            hip = empty("scapula or hip", ((.33 if front else -.72)+side*.045,side*.201,1.08),root)
            dx = -.085 if front else .16
            shape("upper limb", [(0,.19,.09,.125),(0,.085,.128,.167),
                  (.03 if not front else -.034,-.13,.125,.153),(dx,-.39,.072,.083)],tan,hip)
            shin = empty("elbow or stifle",(dx,0,-.37),hip)
            hock = .023 if front else -.175
            shape("forearm or gaskin", [(0,.045,.073,.083),(.01,-.065,.077,.087),
                  (hock*.65,-.21,.058,.068),(hock,-.355,.047,.053)],tan,shin)
            foot = empty("wrist or hock",(hock,0,-.337),shin)
            shape("pastern", [(0,.043,.053,.057),(0,-.04,.056,.056),
                  (.043,-.228,.045,.046),(.063,-.276,.059,.061)],buff,foot)
            oval("paw",(.095,0,-.279),(.104,.068,.055),buff,foot)
            for toe in (-1,0,1):
                oval("toe",(.154-.014*abs(toe),toe*.038,-.292),(.044,.028,.032),buff,foot)
            legs.append((front,side,hip,shin,foot))
    biscuit = empty("biscuit",(.48,-.028,-.044),head)
    dough = material("baked biscuit","a37348")
    oval("biscuit centre",(0,0,0),(.035,.14,.037),dough,biscuit)
    for side in (-1,1):
        for x in (-.026,.026):
            oval("biscuit end",(x,side*.127,0),(.043,.042,.035),dough,biscuit)

    def pose(action, phase):
        t = math.tau * phase
        fast = action == "run"
        moving = fast or action == "walk"
        root.location.z = (.037 if fast else .014)*(1-math.cos(2*t)) if moving else .006*math.sin(t)
        root.rotation_euler.y = .06*math.sin(t) if fast else 0
        neck.rotation_euler.y = .43+.20*math.sin(t) if action=="eat" else .035*math.sin(t)
        head.rotation_euler.y = .105*math.sin(2*t) if action=="eat" else -.038*math.sin(t+.35)
        head.rotation_euler.x = .18*math.sin(t) if action=="alert" else 0
        head.rotation_euler.z = -.41 + (.16*math.sin(t) if action=="alert" else .038*math.sin(t))
        tail.rotation_euler.z = (.64 if action=="alert" else .40)*math.sin(2*t)
        tail.rotation_euler.y = .09*math.cos(t)
        for side, ear in ears:
            ear.rotation_euler.y = -.10+.13*math.sin(t+side*.7)
        for eye in eyes:
            eye.scale.z = 1-.90*max(0,1-abs(phase-.5)*12) if action=="idle" else 1
        for front,side,hip,shin,foot in legs:
            stride = t + (math.pi if not front else 0) + ((.85 if fast else math.pi) if side>0 else 0)
            hip.rotation_euler.y = (.54 if fast else .29)*math.sin(stride) if moving else 0
            shin.rotation_euler.y = (.53 if front else -.61)*max(0,math.cos(stride)) if moving else 0
            foot.rotation_euler.y = -.66*shin.rotation_euler.y
        tongue.hide_render = not fast
        biscuit.scale = (1,1,1) if action=="eat" else (0,0,0)
    return pose, studio((-.045,0,1.06),2.86)
