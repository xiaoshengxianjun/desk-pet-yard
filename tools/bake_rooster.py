"""Bake a copper rooster with articulated wings, comb, wattles and sickle feathers."""
import math

import bpy
from pet_art import ROOT, bake, empty, loft, material, oval, shape, studio


def make_rooster():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    copper = material("copper", "bd5828")
    honey = material("hackles", "eb9631")
    teal = material("peacock", "165957", .38)
    navy = material("midnight", "20384b", .40)
    rust = material("saddle", "843627")
    red = material("comb", "d32d31")
    gold = material("bill and feet", "eda333")
    body = empty("breast bone", (0,0,.85))
    oval("breast", (0,0,0), (.643,.382,.447), rust, body, -.11)
    oval("mantle", (.26,0,.138), (.39,.36,.425), copper, body)
    tail = empty("tail fan", (-.41,0,.096), body)
    neck = empty("neck", (.32,0,.198), body)
    shape("ruff", [(-.015,-.20,.332,.285),(.032,.006,.33,.307),
                   (.098,.244,.236,.228),(.169,.49,.16,.165)], honey, neck)
    head = empty("head", (.162,0,.463), neck)
    head.rotation_euler.z = -.30
    oval("head", (0,0,0), (.272,.246,.25), honey, head)
    oval("comb base", (-.026,0,.221), (.249,.072,.095), red, head)
    for i, height in enumerate((.116,.169,.191,.158,.114)):
        oval("comb point", (-.211+.092*i,0,.208+height*.37), (.067,.056,height), red, head, -.34)
    shape("upper beak", [(.174,.015,.142,.082),(.30,.01,.104,.068),
                         (.412,-.018,.052,.038),(.458,-.056,.005,.006)], gold, head)
    jaw = empty("jaw", (.19,0,-.053), head)
    shape("lower beak", [(0,0,.108,.048),(.14,-.008,.077,.036),(.228,.002,.008,.005)], gold, jaw)
    black = material("pupil", "1e1b22", .18)
    white = material("eye shine", "fff6dd")
    amber = material("iris", "f3be52")
    eyes, wings, legs = [], [], []
    for side in (-1,1):
        oval("wattle", (.026,side*.069,-.116), (.092,.057,.152), red, jaw, -.13)
        oval("cheek", (.102,side*.192,-.009), (.145,.046,.13), red, head)
        eye = empty("eye", (.125,side*.211,.052), head)
        oval("amber eye", (0,0,0), (.075,.054,.076), amber, eye)
        oval("pupil", (.019,side*.026,.002), (.049,.042,.056), black, eye)
        oval("spark", (.04,side*.052,.029), (.013,.013,.013), white, eye)
        eyes.append(eye)
        for i in range(5):
            x = -.19 + .098*i
            oval("neck feather", (x,side*(.258-.025*abs(i-2)),.006+.027*i),
                 (.069,.050,.204), honey if i%2 else copper, neck, .48)
        for i in range(4):
            height = .42+.139*i
            length = .99-.125*i
            y = side*(.073+i*.038)
            feather = loft("curved sickle feather", [(0,0,0,.046,.065),(-.24,y,.16,.071,.154),
                 (-length*.58,y,height,.060,.135),(-length*.88,y,height*.92,.042,.088),
                 (-length,y,height*.5,.021,.031),(-length-.015,y,height*.12,.002,.003)],
                 teal if i%2 else navy, tail)
            feather.modifiers[0].render_levels = 2
        wing = empty("wing", (.178,side*.337,.062), body)
        oval("wing cover", (-.148,0,.006), (.37,.11,.217), copper, wing, -.22)
        for i, tint in enumerate((navy,teal,rust,copper)):
            oval("flight feather", (-.437+.052*i,side*.071,-.139+.079*i),
                 (.322,.071,.082), tint, wing, -.25-.042*i)
        wings.append((side,wing))
        leg = empty("leg", (-.05+.065*side,side*.157,.541))
        oval("thigh", (0,0,.011), (.147,.143,.196), rust, leg)
        shape("shank", [(0,-.07,.052,.055),(-.04,-.20,.047,.047),
              (.031,-.381,.035,.036),(.044,-.458,.042,.046)], gold, leg)
        for toe in (-1,0,1):
            loft("toe", [(.035,0,-.454,.033,.038),(.159,.082*toe,-.468,.024,.024),
                 (.301-.066*abs(toe),.144*toe,-.49,.008,.009)],gold,leg)
        legs.append((side,leg))
    grain = oval("corn", (.417,0,-.089), (.056,.052,.049), material("corn", "ffe382"), head)

    def pose(action, phase):
        t = math.tau*phase
        moving = action in ("walk","run")
        fast = action == "run"
        eating = action == "eat"
        crowing = action == "alert"
        bounce = (.044 if fast else .022)*(1-math.cos(2*t)) if moving else .009*math.sin(t)
        body.location.z = .85+bounce
        body.rotation_euler.y = .21 if fast else .38+.15*math.cos(t) if eating else .032*math.sin(t)
        neck.rotation_euler.y = .69+.34*math.cos(t) if eating else -.28 if crowing else .112*math.sin(2*t)
        head.rotation_euler.y = -.33+.10*math.sin(t) if crowing else .06*math.sin(t)
        jaw.rotation_euler.y = .17*(1-math.cos(t)) if crowing or eating else 0
        grain.hide_render = not eating
        tail.rotation_euler.y = .088*math.sin(t+.54)
        tail.rotation_euler.z = .15*math.sin(t)
        for eye in eyes:
            eye.scale.z = .1 if action=="idle" and phase==.5 else 1
        for side, wing in wings:
            wing.rotation_euler.y = .58*(1-math.cos(2*t)) if crowing else 0
            wing.rotation_euler.x = side*((.67 if crowing else .34 if fast else .05)*(1-math.cos(2*t)))
        for side, leg in legs:
            stride = side*math.sin(t) if moving else 0
            leg.location.x = -.05+.065*side + (.24 if fast else .138)*stride
            leg.location.z = .541 + (.125*max(0,side*math.cos(t)) if moving else 0)
    return pose, studio((-.143,0,1.056), 3.12)


if __name__ == "__main__":
    bake(ROOT / "assets/rooster", "copper", *make_rooster())
