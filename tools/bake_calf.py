"""Bake a young piebald calf with its own silhouette, gait and clover snack."""
import math
import bpy
from pet_art import ROOT, rgb, material, empty, oval, loft, shape, studio, bake

bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
ivory = material("warm milk", "f4eddd")
ink = material("soft black", "343134")
pink = material("nose velvet", "dc9f95")
ear_lining = material("ear velvet", "bd8b85")
horn = material("horn buds", "d5bd98")
hoof = material("cloven hoof", "524344")
eye = material("dark eyes", "211b1b", .22)
green = material("clover", "6d974f")
pelt = material("piebald hide", "f4eddd")
tree = pelt.node_tree
noise = tree.nodes.new("ShaderNodeTexNoise")
noise.inputs["Scale"].default_value = 2.65
noise.inputs["Detail"].default_value = 1.2
noise.inputs["Distortion"].default_value = .26
ramp = tree.nodes.new("ShaderNodeValToRGB")
for stop, pos, color in zip(ramp.color_ramp.elements, (.49, .508), ("343134","f4eddd")):
    stop.position, stop.color = pos, rgb(color)
tree.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
tree.links.new(ramp.outputs["Color"], tree.nodes.get("Principled BSDF").inputs["Base Color"])

body = empty("calf body", (0,0,0))
shape("round ribcage", [(-1.03,1.25,.12,.22),(-.94,1.29,.37,.44),(-.68,1.29,.47,.53),
      (-.22,1.24,.48,.52),(.22,1.27,.42,.48),(.53,1.33,.39,.46),(.65,1.35,.24,.29)],pelt,body)
neck = empty("neck",(.40,0,1.38),body)
shape("short neck",[(0,0,.30,.32),(.18,.15,.35,.38),(.37,.29,.29,.33),(.53,.35,.22,.25)],ivory,neck)
head = empty("poll",(.48,0,.36),neck)
head.rotation_euler.z = -.40
oval("forehead",(.10,0,.01),(.355,.332,.378),ivory,head)
oval("face",(.32,0,-.13),(.29,.265,.256),ivory,head,.32)
oval("broad muzzle",(.48,0,-.22),(.196,.272,.169),pink,head,.25)
ears=[]
for side in (-1,1):
    oval("nostril",(.629,side*.16,-.192),(.036,.045,.030),hoof,head)
    oval("eye patch",(.122,side*.271,.041),(.174,.072,.181),ink,head,-.16)
    oval("eye",(.202,side*.316,.071),(.073,.043,.067),eye,head)
    oval("glint",(.222,side*.354,.094),(.017,.009,.017),ivory,head)
    bud=empty("bud base",(-.005,side*.175,.285),head)
    bud.rotation_euler.x = -side*.31
    shape("small horn",[(0,0,.075,.084),(-.016,.082,.066,.069),(.009,.152,.029,.037),
                          (.028,.181,.005,.008)],horn,bud)
    ear=empty("ear joint",(-.095,side*.207,.162),head)
    ear.rotation_euler.z=side*1.94
    shape("wide ear",[(0,0,.053,.064),(.13,.006,.091,.112),(.28,.006,.087,.137),
                      (.43,.042,.052,.083),(.49,.069,.009,.018)],ink,ear)
    oval("ear cup",(.262,-side*.062,.026),(.146,.035,.080),ear_lining,ear,-.12)
    ears.append((side,ear))
for i in range(3):
    loft("crown curl", [(-.12,(i-1)*.073,.286,.064,.064),(-.018,(i-1)*.078,.358,.082,.066),
                        (.088,(i-1)*.068,.352,.064,.065),(.15,(i-1)*.052,.268,.014,.025)],ivory,head)

tail=empty("tail base",(-.92,0,1.48),body)
shape("slender tail",[(0,0,.068,.065),(-.155,-.065,.046,.045),(-.235,-.30,.030,.034),
                      (-.255,-.55,.032,.033),(-.29,-.70,.026,.031)],ivory,tail)
oval("tail brush",(-.30,0,-.71),(.081,.082,.168),ink,tail,.24)
legs=[]
for front in (False,True):
    for side in (-1,1):
        upper=empty("leg joint",((.45 if front else -.72)+side*.060,side*.273,1.24),body)
        knee=.005 if front else .114
        shape("upper limb",[(0,.07,.135,.180),(.01,-.16,.132,.163),(knee,-.40,.087,.105),
                           (knee,-.55,.080,.089)],ivory if front else pelt,upper)
        shin=empty("knee",(knee,0,-.515),upper)
        dx=-.025 if front else -.124
        shape("cannon",[(0,.045,.082,.090),(dx*.6,-.24,.073,.078),(dx,-.48,.060,.070),
                        (dx+.02,-.577,.066,.073)],ivory,shin)
        foot=empty("foot",(dx+.018,0,-.52),shin)
        for toe in (-1,1):
            oval("half hoof",(.034,toe*.047,-.082),(.114,.046,.082),hoof,foot,-.14)
        legs.append((front,side,upper,shin,foot))
snack=empty("clover sprig",(.59,-.12,-.293),head)
for i in range(4):
    y=(i-1.5)*.07
    loft("stem",[(0,0,0,.013,.012),(.12,y*.4,.022,.014,.013),
                 (.26,y,.08+.025*i,.008,.01)],green,snack)
    oval("leaf",(.23,y,.085+.024*i),(.085,.050,.018),green,snack,-.4)

scene=studio((.04,0,1.09),3.27)
def pose(action, phase):
    t=math.tau*phase
    moving=action in ("walk","run")
    fast=action=="run"
    body.location.z=(.056 if fast else .020)*(1-math.cos(2*t)) if moving else 0
    neck.rotation_euler.y=.028*math.sin(t)
    head.rotation_euler.y=.028*math.sin(t+.4)
    if action=="eat":
        neck.rotation_euler.y=.58+.39*(1-math.cos(t))
        head.rotation_euler.y=.10*math.sin(2*t)
    if action=="alert":
        neck.rotation_euler.y=-.14*(1-math.cos(t))
    snack.scale=(1,1,1) if action=="eat" else (0,0,0)
    tail.rotation_euler.x=.25*math.sin(t)
    tail.rotation_euler.y=.16*math.sin(t+.3)
    for side,ear in ears:
        ear.rotation_euler.x=side*.12*math.sin(t+side*.4)
    for front,side,upper,shin,foot in legs:
        phase=t+(0 if front else math.pi)+(math.pi if side==1 else 0)
        if fast and not front:
            phase-=.95
        stride=.47 if fast else .26
        upper.rotation_euler.y=stride*math.sin(phase) if moving else 0
        shin.rotation_euler.y=(.60 if front else -.68)*stride*max(0,-math.cos(phase))*1.9 if moving else 0
        foot.rotation_euler.y=-.52*shin.rotation_euler.y

if __name__=="__main__":
    bake(ROOT/"assets"/"calf", "piebald", pose, scene)
