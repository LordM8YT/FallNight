"""Smooth POI pads: a draped disk over each round concrete/gravel pad, so the 4 m terrain grid's stair-stepped
colour edge (seen from the air and in the sky drop) is hidden under a round edge with a gravel rim.
Writes out3d/SM_FN_Oy3_Pads.obj. Origin = world origin (place the actor at 0,0,0)."""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import island3 as I
from island2 import POI
from geo import Mesh

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out3d")
m = Mesh("SM_FN_Oy3_Pads")
PADS = {"kai": ("CONC", "GRAVEL"), "tank": ("GRAVEL", "DIRT"), "mast": ("GRAVEL", "DIRT")}
SEG = 120
LIFT = 0.07
for k, (col, rim) in PADS.items():
    P = POI[k]; cx, cy = P["c"]; R = P["r"] + 3.0
    rings = [r for r in [0.5 * i for i in range(int(R / 0.5) + 1)]] + [R]
    def z(x, y):
        return I.height(x, y)[0] + LIFT
    pts = [[(cx + r * math.cos(2 * math.pi * s / SEG), cy + r * math.sin(2 * math.pi * s / SEG)) for s in range(SEG)] for r in rings]
    Z = [[z(x, y) for (x, y) in ring] for ring in pts]
    cz = z(cx, cy)
    for ri in range(len(rings) - 1):
        c = rim if rings[ri] >= R - 1.6 else col
        for s in range(SEG):
            s2 = (s + 1) % SEG
            a, b = pts[ri][s], pts[ri][s2]
            c2, d = pts[ri + 1][s2], pts[ri + 1][s]
            quad = [(a[0], a[1], Z[ri][s]), (b[0], b[1], Z[ri][s2]), (c2[0], c2[1], Z[ri + 1][s2]), (d[0], d[1], Z[ri + 1][s])]
            if ri == 0:
                m.poly([(cx, cy, cz), quad[3], quad[2]], c, outward=(0, 0, 1))
            m.poly(quad, c, outward=(0, 0, 1))
print(m.write(os.path.join(OUT, m.name + ".obj")), m.tris())
