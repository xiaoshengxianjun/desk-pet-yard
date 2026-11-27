"""Bake the chestnut pony. See docs/art.md."""
import bpy
import math
from mathutils import Vector
from PIL import Image
from pet_art import ROOT, rgb, material, empty, finish, oval, loft, shape, studio, bake

OUT = ROOT / "assets" / "pony"
bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)


coat, hair, warm = [material(n, c) for n, c in
                    zip(("coat", "mane", "muzzle"), ("ab5932", "412922", "bd7c54"))]
hoof = material("hooves", "443a33")
cream = material("white markings", "f7e7ce")
eye = material("eyes", "1d1717", .18)
ear = material("inner ear", "a57968")
carrot = material("carrot", "ed8137")
leaf = material("carrot fronds", "639050")
hair_glint = material("warm mane strands", "684633")
# A low-contrast coat pattern stays legible when viewed at desktop size.
noise = coat.node_tree.nodes.new("ShaderNodeTexNoise")
noise.inputs["Scale"].default_value = 6
noise.inputs["Detail"].default_value = 3
shade = coat.node_tree.nodes.new("ShaderNodeValToRGB")
coat.node_tree.links.new(noise.outputs["Fac"], shade.inputs["Fac"])
coat.node_tree.links.new(shade.outputs["Color"], coat.node_tree.nodes.get("Principled BSDF").inputs["Base Color"])


body = empty("body", (0, 0, 0))
shape("barrel and haunch", [(-1.12,1.57,.12,.22),(-1.05,1.58,.34,.46),
      (-.79,1.58,.44,.54),(-.42,1.56,.42,.48),(.03,1.57,.41,.44),
      (.35,1.63,.38,.50),(.56,1.67,.29,.43),(.66,1.67,.13,.27)], coat, body)
neck = empty("neck pivot", (.37,0,1.69), body)
shape("arched neck", [(0,-.14,.30,.31),(.14,.12,.32,.34),
      (.25,.43,.26,.31),(.40,.68,.22,.25),(.54,.84,.17,.17)], coat, neck)
head = empty("poll", (.51,0,.81), neck)
face = shape("cheeks and face", [(-.17,-.07,.12,.17),(-.05,-.11,.255,.265),
      (.12,-.13,.25,.235),(.28,-.22,.196,.176),(.44,-.31,.15,.14),
      (.54,-.35,.13,.115)], coat, head)
oval("soft muzzle", (.478,0,-.345),(.19,.178,.139), warm, head, .48)
for side in (-1, 1):
    oval("nostril",(.573,side*.137,-.324),(.058,.025,.033),hoof,head,-.44)
    oval("eye socket",(.102,side*.220,-.077),(.079,.036,.068),hair,head,.20)
    oval("eye",(.104,side*.239,-.079),(.065,.028,.055),eye,head,.19)
    oval("catchlight",(.126,side*.263,-.056),(.014,.007,.012),cream,head)
    e = empty("ear pivot",(-.058,side*.12,.057),head)
    e.rotation_euler.x = -side*.20
    shape("pointed ear",[(0,0,.075,.08),(-.01,.13,.078,.072),
          (.015,.245,.05,.047),(.058,.346,.008,.009)],coat,e)
    oval("ear cup",(.047,0,.17),(.025,.048,.113),ear,e,.10)
# Lay the irregular cream blaze on the actual sculpted surface.
bpy.context.view_layer.update()
evaluated = face.evaluated_get(bpy.context.evaluated_depsgraph_get())
verts, faces = [], []
for j in range(17):
    t = j / 16
    x = .145 + .335*t
    width = .012 + .046*math.sin(math.pi*t)**.7
    for k in range(3):
        y = -.044 + (k-1)*width + .009*math.sin(6*t)
        hit, point, _, _ = evaluated.ray_cast(Vector((x,y,.6)),Vector((0,0,-1)))
        verts.append((x,y,point.z+.004 if hit else -.22))
    if j:
        for k in range(2):
            n=(j-1)*3+k
            faces.append((n,n+3,n+4,n+1))
mesh=bpy.data.meshes.new("blaze")
mesh.from_pydata(verts,[],faces)
stripe=bpy.data.objects.new("forehead blaze",mesh)
bpy.context.collection.objects.link(stripe)
finish(stripe,cream,head)
for j in range(12):
    t = j / 11
    x, z = -.16 + .56*t, .16+.73*t
    loft("mane lock",[(x,0,z,.09,.12),(x-.04,-.105,z+.048,.093,.13),
         (x-.14,-.19,z-.02,.081,.10),(x-.22,-.22,z-.15,.046,.064),
         (x-.27,-.225,z-.24,.006,.01)],hair,neck)
    if j % 2 == 0:
        loft("mane streak",[(x-.03,-.165,z+.080,.020,.027),
             (x-.12,-.251,z+.012,.020,.022),(x-.205,-.273,z-.111,.014,.015),
             (x-.25,-.254,z-.196,.004,.004)],hair_glint,neck)
for j in range(5):
    y = (j-2)*.046
    loft("forelock",[(-.08,y,.12,.07,.09),(.07,y-.012,.17,.085,.08),
         (.20,y-.025,.094,.061,.065),(.24,y-.056,-.03,.011,.018)],hair,head)
tail = empty("tail dock",(-1.02,0,1.75),body)
for j in range(7):
    y = (j-3)*.044
    loft("tail lock",[(0,y*.50,0,.09,.11),(-.19,y,-.08,.14,.17),
         (-.27,y*1.20,-.38,.13,.17),(-.32,y*1.20,-.65,.12,.14),
         (-.45,y,-.91,.071,.09),(-.55-.025*math.cos(j),y*.7,-1.02,.009,.012)],hair,tail)

legs = []
for front in (False, True):
    for side in (-1, 1):
        upper = empty("shoulder" if front else "hip",
                      ((.34 if front else -.80) + side*(.085 if front else .065),side*.246,1.55),body)
        knee_x = .035 if front else .155
        shape("forearm" if front else "thigh",[(0,.08,.18,.24),(.01,-.17,.175,.205),
              (knee_x,-.41,.12,.135),(knee_x,-.66,.071,.093)],coat,upper)
        shin = empty("knee" if front else "stifle",(knee_x,0,-.62),upper)
        dx = -.035 if front else -.225
        shape("lower limb",[(0,.045,.075,.092),(dx*.48,-.23,.064,.084),
              (dx,-.46,.06,.076)],coat,shin)
        pastern = empty("fetlock",(dx,0,-.445),shin)
        sock = cream if (front and side == -1) or (not front and side == 1) else coat
        shape("sock",[(0,.04,.062,.078),(-.015,-.15,.053,.061),
              (-.005,-.29,.068,.077),(.046,-.37,.071,.081)],sock,pastern)
        shape("hoof",[(.045,-.329,.056,.064),(.05,-.365,.084,.084),
              (.07,-.425,.098,.108),(.077,-.438,.092,.105)],hoof,pastern)
        legs.append((front,side,upper,shin,pastern))

snack = empty("snack",(.72,-.022,-.43),head)
shape("carrot", [(-.14,0,.012,.012),(.015,0,.045,.044),(.15,.004,.057,.056),
                (.19,.006,.028,.031)],carrot,snack)
for j in range(3):
    loft("frond",[(.15,0,.016,.016,.015),(.23,(j-1)*.035,.07,.029,.029),
                  (.29,(j-1)*.062,.10+j*.024,.004,.007)],leaf,snack)

scene = studio((-.06,0,1.46), 3.72)

def pose(action, phase):
    a = math.tau * phase
    gait = action in ("walk","run")
    speed = .50 if action == "run" else .29
    body.location.z = (.066 if action=="run" else .024)*(1-math.cos(2*a)) if gait else 0
    neck.rotation_euler.y = (.045*math.cos(2*a) if gait else .018*math.sin(a))
    head.rotation_euler.y = .025*math.sin(a)
    if action == "eat":
        neck.rotation_euler.y = .57 + .45 * (1-math.cos(a))
        head.rotation_euler.y = .11*math.sin(2*a)
    if action == "alert":
        neck.rotation_euler.y = -.10*(1-math.cos(a))
    snack.scale = (1,1,1) if action == "eat" else (0,0,0)
    tail.rotation_euler.x = .22*math.sin(a)
    tail.rotation_euler.y = -.09*(1-math.cos(a)) if gait else 0
    for front, side, upper, shin, foot in legs:
        p = a + (0 if front else math.pi) + (math.pi if side == 1 else 0)
        if action == "run" and not front:
            p -= .8
        lift = max(0, -math.cos(p))
        upper.rotation_euler.y = speed*math.sin(p) if gait else 0
        shin.rotation_euler.y = ((.76 if front else -.55)*speed*2*lift) if gait else 0
        foot.rotation_euler.y = -.55*shin.rotation_euler.y
        if action == "alert" and front and side == -1:
            upper.rotation_euler.y = -.32*(1-math.cos(a))
            shin.rotation_euler.y = .54*(1-math.cos(a))


if __name__ == "__main__":
    base = rgb("ab5932")
    for stop, factor in zip(shade.color_ramp.elements, (.75, 1.24)):
        stop.color = tuple(min(1, c * factor) for c in base[:3]) + (1,)
    hair_glint.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value = rgb("775641")
    portrait = bake(OUT, "chestnut", pose, scene)
    if portrait:
        square = Image.new("RGBA", (256, 256))
        portrait.thumbnail((250, 250), Image.Resampling.LANCZOS)
        square.alpha_composite(portrait, ((256 - portrait.width) // 2, (256 - portrait.height) // 2))
        square.resize((128, 128), Image.Resampling.LANCZOS).save(OUT / "icon.png")
        square.save(OUT / "pony.ico", sizes=[(16,16),(32,32),(48,48),(128,128),(256,256)])
        square.save(OUT / "pony.icns")
