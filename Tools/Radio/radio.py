"""The Last Transmission: the coastal radio transmitter, built in the Sildholmen mesh kit (Saved/Playtest/island/geo.py).

An old Norwegian coastal emergency radio post: a grey-blue steel cabinet on a concrete plinth, rain hood,
orange warning band, a front panel with a dial window, knobs and a handset on a hook, louvres, a cable
conduit into the ground, and a whip antenna on a ceramic insulator with a small top yard. Self-made, no AI.

Front faces +X (the actor's forward). Origin = ground under the cabinet centre. Writes SM_FN_Radio_Kystradio.obj.
Run: python radio.py
"""
import math, os, sys
sys.path.insert(0, r"C:\Users\Patri\Desktop\FallNight UE5\FallNight\Saved\Playtest\island")
from geo import Mesh

OUT = os.path.dirname(os.path.abspath(__file__))
m = Mesh("SM_FN_Radio_Kystradio")
B = m.box


def bx(x0, x1, y0, y1, z0, z1, c):
    B((x0, y0, z0), (x1, y1, z1), c)


# ---- plinth: cast concrete with a chamfer-like second step
bx(-.62, .62, -.72, .72, -.30, .10, "CONC")
bx(-.55, .55, -.65, .65, .10, .16, "CONC")

# ---- cabinet body
X0, X1, Y0, Y1, Z0, Z1 = -.34, .34, -.52, .52, .16, 1.62
bx(X0, X1, Y0, Y1, Z0, Z1, "BLUEGREY")
# kick plate and corner posts (darker steel)
bx(X0 - .015, X1 + .015, Y0 - .015, Y1 + .015, Z0, Z0 + .08, "DK")
for y in (Y0 - .02, Y1 + .02):
    for x in (X0 - .02, X1 + .02):
        bx(x - .025, x + .025, y - .025, y + .025, Z0, Z1, "ST")
# orange emergency band under the hood
bx(X0 - .012, X1 + .012, Y0 - .012, Y1 + .012, 1.50, 1.58, "OR")
# white label plate on the front (TextRender in the actor writes KYSTRADIO on it)
bx(X1, X1 + .012, -.36, .36, 1.40, 1.48, "WHITE")

# ---- rain hood: two sloped slabs meeting over the cabinet, overhanging all sides
HZ = Z1
ov = .12
def slope(xa, xb, za, zb):
    # a thin slab from (xa, za) to (xb, zb) across the full width, thickness .04
    m.obox(((xa + xb) / 2, 0, (za + zb) / 2 + .02),
           ((xb - xa) / math.hypot(xb - xa, zb - za), 0, (zb - za) / math.hypot(xb - xa, zb - za)),
           (0, 1, 0),
           (-(zb - za) / math.hypot(xb - xa, zb - za), 0, (xb - xa) / math.hypot(xb - xa, zb - za)),
           math.hypot(xb - xa, zb - za) / 2, (Y1 - Y0) / 2 + ov, .025, "DK")
slope(X1 + ov, 0, HZ + .02, HZ + .16)
slope(X0 - ov, 0, HZ + .02, HZ + .16)
bx(-.03, .03, Y0 - ov, Y1 + ov, HZ + .12, HZ + .20, "DK")   # ridge

# ---- front door: inset frame, hinges, handle
FX = X1
bx(FX, FX + .02, -.44, .44, .26, 1.36, "ST")            # door
bx(FX + .02, FX + .03, -.44, -.42, .26, 1.36, "DK")     # shadow gap left
bx(FX + .02, FX + .03, .42, .44, .26, 1.36, "DK")       # shadow gap right
for z in (.40, 1.20):
    bx(FX + .02, FX + .05, -.47, -.43, z, z + .10, "DK")   # hinges
bx(FX + .02, FX + .07, .36, .40, .70, .90, "DK")         # handle

# radio face set into the door: dark panel, green dial window, knobs, meter, red key
bx(FX + .02, FX + .035, -.34, .34, .86, 1.30, "DK")
bx(FX + .035, FX + .045, -.28, .10, 1.10, 1.24, "GREEN2")   # backlit dial window
for i in range(7):                                         # dial graduations
    y = -.26 + i * .06
    bx(FX + .045, FX + .05, y - .004, y + .004, 1.16, 1.22, "DK")
bx(FX + .045, FX + .052, -.10, -.09, 1.11, 1.23, "OR")      # dial needle
bx(FX + .035, FX + .045, .15, .30, 1.10, 1.24, "WHITE")     # signal meter
bx(FX + .045, FX + .05, .17, .19, 1.12, 1.20, "DK")
for i, y in enumerate((-.24, -.08, .08)):                   # knobs
    m.obox((FX + .06, y, .96), (1, 0, 0), (0, 1, 0), (0, 0, 1), .025, .035, .035, "ST")
    m.obox((FX + .087, y, .96), (1, 0, 0), (0, 1, 0), (0, 0, 1), .003, .006, .03, "WHITE")
m.obox((FX + .06, .24, .96), (1, 0, 0), (0, 1, 0), (0, 0, 1), .03, .045, .045, "RED")   # transmit key

# ---- handset on a hook on the right side (+Y)
SY = Y1 + .02
bx(-.05, .05, SY, SY + .04, 1.02, 1.10, "DK")               # hook block
m.obox((0, SY + .07, 1.02), (0, 0, 1), (1, 0, 0), (0, 1, 0), .13, .035, .03, "DK")   # handset body
bx(-.04, .04, SY + .04, SY + .10, 1.13, 1.17, "DK")         # earpiece
bx(-.04, .04, SY + .04, SY + .10, .87, .91, "DK")           # mouthpiece
# coiled cord, as a few short beams zig-zagging down to the cabinet
pts = [(0, SY + .07, .86), (.03, SY + .05, .78), (-.03, SY + .05, .72), (.03, SY + .05, .66), (-.02, SY + .02, .60)]
for a, b in zip(pts, pts[1:]):
    m.beam(a, b, .015, .015, "DK")

# ---- louvres on the left side (-Y)
for i in range(6):
    z = .50 + i * .09
    m.obox((0, Y0 - .02, z), (1, 0, 0), (0, 1, 0), (0, .5, .866), .22, .015, .03, "ST")

# ---- conduit into the ground at the back, and a little junction box
bx(X0 - .10, X0 - .02, -.05, .05, -.05, .55, "DK")
bx(X0 - .16, X0 - .02, -.10, .10, .55, .75, "ST")

# ---- antenna: insulator, base plate, whip with a small top yard
AX, AY = -.12, -.30
AZ = HZ + .10
bx(AX - .07, AX + .07, AY - .07, AY + .07, AZ, AZ + .03, "ST")
m.cyl((AX, AY), .045, AZ + .03, AZ + .20, "WHITE", n=10)
m.cyl((AX, AY), .055, AZ + .08, AZ + .10, "WHITE", n=10)   # insulator rib
m.cyl((AX, AY), .055, AZ + .14, AZ + .16, "WHITE", n=10)
m.cyl((AX, AY), .016, AZ + .20, AZ + 4.0, "ST", n=6)
m.beam((AX, AY - .35, AZ + 3.55), (AX, AY + .35, AZ + 3.55), .02, .02, "ST")
m.beam((AX, AY - .25, AZ + 3.55), (AX, AY - .25, AZ + 3.35), .012, .012, "ST")
m.beam((AX, AY + .25, AZ + 3.55), (AX, AY + .25, AZ + 3.35), .012, .012, "ST")

path = m.write(os.path.join(OUT, m.name + ".obj"))
print(path, m.tris(), "tris")
print("lamp socket (cm):", round(AX * 100, 1), round(AY * 100, 1), round((AZ + 4.0) * 100, 1))
print("label plate centre (cm):", round((X1 + .013) * 100, 1), 0, round(1.44 * 100, 1))
