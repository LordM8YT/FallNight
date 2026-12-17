"""Sildholmen v2. Same POIs and our own buildings, rebuilt after the small-island design rules:
one tall landmark, a ring of coastal POIs, cliffs and height differences, a ravine, dense cover, roof access.
Metres, X north, Y east, Z up; sea level 0. Writes out2/*.obj + out2/H.npy."""
import json, math, os
import numpy as np
from geo import Mesh

OUT = os.path.dirname(os.path.abspath(__file__)) + r"\out2"
os.makedirs(OUT, exist_ok=True)

POI = {
    "fabrikk": dict(c=(0, 0), h=10.0, rect=(-66, 62, -52, 60)),
    "kai":     dict(c=None, h=2.4, r=38),
    "fyr":     dict(c=(-236, 224), h=24.0, r=30),
    "leir":    dict(c=(-25, -236), h=18.0, r=50),
    "bolig":   dict(c=(206, -78), h=8.0, r=58),
    "tank":    dict(c=(-204, 18), h=5.0, r=50),
    "mast":    dict(c=(118, -228), h=28.0, r=22),
}
ROADS = [
    [(0, 60), (40, 100), (100, 140), (150, 162)],
    [(62, 0), (120, -40), (175, -70)],
    [(-66, 5), (-120, 12), (-158, 16)],
    [(0, -52), (-12, -120), (-22, -186)],
    [(-40, 60), (-110, 125), (-180, 182), (-215, 205)],
    [(250, -40), (238, 60), (205, 128)],
    [(150, -105), (128, -180), (120, -205)],
    [(-222, -20), (-160, -150), (-72, -222)],
]
RAVINE = [(78, 48), (120, 38), (170, 44), (215, 40), (262, 46), (320, 52)]   # creek gorge to the east coast
BRIDGE = (241, 44)                                                         # where the coast road crosses it
HILLS = [((120, 115), 9, 45), ((-115, -125), 10, 50), ((-125, 135), 8, 45), ((92, -145), 7, 40), ((40, -100), 5, 35), ((-80, 80), 6, 40)]


def coast_r(t):
    r = 290 + 18 * math.sin(3 * t + .7) + 10 * math.sin(7 * t + 1.3) + 6 * math.sin(11 * t + 2.1)
    for (px, py), amp, wid in (((-236, 224), 58, .17), ((118, -228), 22, .2), ((-204, 18), 14, .25)):
        tp = math.atan2(py, px); d = (t - tp + math.pi) % (2 * math.pi) - math.pi
        r += amp * math.exp(-(d / wid) ** 2)
    tq = math.atan2(1, 1); d = (t - tq + math.pi) % (2 * math.pi) - math.pi
    r -= 34 * math.exp(-(d / .16) ** 2)
    return r


tq = math.atan2(1, 1); rq = coast_r(tq) - 16
POI["kai"]["c"] = (round(rq * math.cos(tq), 1), round(rq * math.sin(tq), 1))
BEACHES = [math.atan2(18, -204), math.atan2(120, 230), math.atan2(-240, 200)]   # gentle shores; everything else is cliff


def seg_dist(p, a, b):
    p, a, b = np.array(p, float), np.array(a, float), np.array(b, float)
    ab = b - a; t = np.clip(np.dot(p - a, ab) / max(np.dot(ab, ab), 1e-6), 0, 1)
    return float(np.linalg.norm(p - (a + ab * t)))


def poly_dist(p, line):
    return min(seg_dist(p, a, b) for a, b in zip(line, line[1:]))


def pad_weight(x, y, k):
    P = POI[k]
    if P.get("rect"):
        x0, x1, y0, y1 = P["rect"]
        d = math.hypot(max(x0 - x, 0, x - x1), max(y0 - y, 0, y - y1))
    else:
        d = max(0.0, math.hypot(x - P["c"][0], y - P["c"][1]) - P["r"])
    return float(np.clip(1 - d / 26.0, 0, 1)) ** 1.6


def height(x, y):
    r = math.hypot(x, y); t = math.atan2(y, x)
    d = coast_r(t) - r
    base = 11.0 + 2.0 * math.sin(x / 41) + 1.6 * math.cos(y / 33) + 1.2 * math.sin((x + y) / 57)
    for (hx, hy), amp, wid in HILLS:
        base += amp * math.exp(-((x - hx) ** 2 + (y - hy) ** 2) / (wid * wid))
    beach = max(math.exp(-(((t - b + math.pi) % (2 * math.pi) - math.pi) / .22) ** 2) for b in BEACHES)
    band = 7 + 30 * beach                                     # cliff band 7 m, beaches up to 37 m
    if d < 0:
        return max(-2.0 - 0.5 * (-d) - 4 * (1 - beach), -28.0), "sea"
    w = min(1.0, d / band); w = w * w * (3 - 2 * w)
    h = (0.4 if beach > .3 else -1.0) + (base - (0.4 if beach > .3 else -1.0)) * w
    kind = "cliff" if (beach < .3 and d < band) else ("beach" if d < band * .5 else "land")
    for k in POI:
        pw = pad_weight(x, y, k)
        if pw > 0:
            h = h * (1 - pw) + POI[k]["h"] * pw
            if pw > .97:
                kind = k
    rv = poly_dist((x, y), RAVINE)
    if rv < 16 and kind not in POI:
        depth = 8.0 * max(0.0, 1 - (rv / 16) ** 2)
        h -= depth
        if rv < 4:
            kind = "creek"
    return h, kind


def terrain():
    m = Mesh("SM_FN_Oy2_Terreng")
    S = 4.0; xs = np.arange(-400, 400.1, S); N = len(xs)
    H = np.zeros((N, N)); K = np.empty((N, N), dtype=object)
    for i, x in enumerate(xs):
        for j, y in enumerate(xs):
            H[i, j], K[i, j] = height(x, y)
    road = np.zeros((N, N), bool)
    for i, x in enumerate(xs):
        for j, y in enumerate(xs):
            if K[i, j] in ("sea",):
                continue
            if any(poly_dist((x, y), line) < 3.8 for line in ROADS):
                road[i, j] = True
    padc = {"fabrikk": "CONC", "kai": "CONC", "fyr": "GRASS2", "leir": "DIRT", "bolig": "GRASS", "tank": "GRAVEL", "mast": "GRAVEL"}
    for i in range(N - 1):
        for j in range(N - 1):
            if H[i:i + 2, j:j + 2].max() < -27.5:
                continue
            for tri in (((0, 0), (1, 0), (1, 1)), ((0, 0), (1, 1), (0, 1))):
                pts = [(xs[i + a], xs[j + b], H[i + a, j + b]) for a, b in tri]
                P = np.array(pts); n = np.cross(P[1] - P[0], P[2] - P[0]); n /= np.linalg.norm(n) + 1e-9
                slope = 1 - abs(n[2]); zc = P[:, 2].mean()
                kinds = [K[i + a, j + b] for a, b in tri]
                if zc < -.4:
                    col = "SEABED" if zc < -3 else "SAND"
                elif all(road[i + a, j + b] for a, b in tri) and slope < .3:
                    col = "DIRT"
                elif slope > .38 or "cliff" in kinds and slope > .2:
                    col = "ROCK"
                elif kinds[0] in padc and kinds[0] == kinds[1] == kinds[2]:
                    col = padc[kinds[0]]
                elif "creek" in kinds:
                    col = "GRAVEL"
                elif zc < 1.5:
                    col = "SAND"
                else:
                    v = math.sin(xs[i] / 23) + math.cos(xs[j] / 19) + .6 * math.sin((xs[i] - xs[j]) / 11)
                    col = "MIL" if v > .9 else ("GRASS2" if v > -.6 else "DIRT" if v < -1.7 else "GRASS2")
                m.poly(pts, col, outward=(0, 0, 1))
    np.save(OUT + r"\H.npy", H)
    return m


# ------------------------------------------------------------------ building kit
def window_list(L, fz, every=4.5, start=2.2, w=1.8):
    out = []; o = start
    while o + w < L - 1.0:
        out.append((o, w, fz + 1.1, fz + 2.6)); o += every
    return out


def hall(m, X0, X1, Y0, Y1, FL, col="CONC", roof="DK", doors=(), stairs=True, parapet_gaps=(), columns=True, trim="DK", stair_col="ST", riser_col=None):
    """Multi-storey hall. FL = floor tops, last = roof. doors: (side, offset, width, floor_index, height).
    Interior switchback stairs run along the south wall (x = X0) in two lanes."""
    T = .3
    sides = {"W": ((X0, Y0), (X1, Y0)), "E": ((X0, Y1), (X1, Y1)), "S": ((X0, Y0), (X0, Y1)), "N": ((X1, Y0), (X1, Y1))}
    for s, (a, b) in sides.items():
        L = math.dist(a, b); holes = []
        for k, fz in enumerate(FL[:-1]):
            dz = [d for d in doors if d[0] == s and d[3] == k]
            for h_ in window_list(L, fz):
                if any(not (h_[0] + h_[1] < d[1] - .3 or h_[0] > d[1] + d[2] + .3) for d in dz):
                    continue
                if s == "S" and stairs:
                    continue
                holes.append(h_)
            for d in dz:
                holes.append((d[1], d[2], fz, fz + d[4]))
        m.wall(a, b, FL[0], FL[-1], T, col, holes, trim=trim)
    lanes = (X0 + 1.1, X0 + 2.5)
    holes_per = {}
    if stairs:
        for k in range(len(FL) - 1):
            r = FL[k + 1] - FL[k]; run = round(r / .2) * .3
            lane = lanes[k % 2]
            if k % 2 == 0:
                m.stairs((lane, Y0 + 1.5, FL[k]), (0, 1), r, 1.3, stair_col, riser_col=riser_col, rail_away=(X0, Y0 + 3) if riser_col else None, rail_col="WHITE")
            else:
                m.stairs((lane, Y0 + 1.5 + run, FL[k]), (0, -1), r, 1.3, stair_col, riser_col=riser_col, rail_away=(X0, Y0 + 3) if riser_col else None, rail_col="WHITE")
            holes_per[k + 1] = (lane - .7, lane + .7, Y0 + 1.5, Y0 + 1.5 + run)
    m.slab(X0, X1, Y0, Y1, FL[0] - .3, FL[0], "CONC")
    for k in range(1, len(FL)):
        hl = [holes_per[k]] if k in holes_per else []
        last = k == len(FL) - 1
        if last:
            m.slab(X0 - .2, X1 + .2, Y0 - .2, Y1 + .2, FL[k] - .25, FL[k], roof, hl)
        else:
            m.slab(X0 + .15, X1 - .15, Y0 + .15, Y1 - .15, FL[k] - .25, FL[k], "CONC", hl)
        if hl:
            hx0, hx1, hy0, hy1 = hl[0]
            m.rail_line((hx1 if hx0 < lanes[0] else hx0, hy0), (hx1 if hx0 < lanes[0] else hx0, hy1), FL[k])
            m.rail_line((hx0, hy1 + .05), (hx1, hy1 + .05), FL[k]) if k % 2 == 0 else None
    for s, (a, b) in sides.items():
        gaps = [(g[1], g[2], 0, 2) for g in parapet_gaps if g[0] == s]
        m.wall(a, b, FL[-1], FL[-1] + 1.0, .3, col, gaps)
    if columns:
        for x in np.arange(X0 + 8, X1 - 4, 8):
            for y in np.arange(Y0 + 6.5, Y1 - 4, 6.5):
                if stairs and x < X0 + 4:
                    continue
                m.box(np.array((x - .25, y - .25, FL[0])), np.array((x + .25, y + .25, FL[-1] - .25)), "CONC")


def ext_stairs(m, Xs, Ywall, FL, side=-1):
    """Zigzag steel stair on the outside of a wall at y=Ywall (side -1 = towards -y). Returns landing x ranges per floor."""
    l1, l2 = Ywall + side * 1.05, Ywall + side * 2.45
    out = {}
    for k in range(len(FL) - 1):
        r = FL[k + 1] - FL[k]; run = round(r / .2) * .3
        if k % 2 == 0:
            m.stairs((Xs, l1, FL[k]), (1, 0), r, 1.3, "ST")
            lx = (Xs + run, Xs + run + 2.2)
        else:
            m.stairs((Xs + run, l2, FL[k]), (-1, 0), r, 1.3, "ST")
            lx = (Xs - 2.2, Xs)
        ya, yb = sorted((Ywall + side * .15, Ywall + side * 3.2))
        m.box(np.array((lx[0], ya, FL[k + 1] - .2)), np.array((lx[1], yb, FL[k + 1])), "ST")
        out[k + 1] = lx
        m.rail_line((lx[0], Ywall + side * 3.2), (lx[1], Ywall + side * 3.2), FL[k + 1])
    x0 = Xs - 2.2; x1 = Xs + round((FL[1] - FL[0]) / .2) * .3 + 2.2
    for x in (x0, x1):
        m.box(np.array((x - .12, min(Ywall + side * 3.25, Ywall + side * 3.0), FL[0])), np.array((x + .12, max(Ywall + side * 3.25, Ywall + side * 3.0), FL[-1])), "DK")
    return out


def fabrikk():
    m = Mesh("SM_FN_Oy2_Fabrikk")
    X0, X1, Y0, Y1 = -24.0, 24.0, -13.0, 13.0
    FL = [0.0, 5.0, 10.0, 15.0, 20.0]
    Xs = -6.0
    run = 7.5
    land = {1: (Xs + run, Xs + run + 2.2), 2: (Xs - 2.2, Xs), 3: (Xs + run, Xs + run + 2.2), 4: (Xs - 2.2, Xs)}
    doors = [("W", land[k][0] - X0 + .2, 1.8, k, 2.5) for k in (1, 2, 3)]
    doors += [("W", 20.0, 2.0, 0, 2.7), ("N", 9.0, 8.0, 0, 4.5), ("S", 18.0, 2.0, 0, 2.7) if False else ("E", 30.0, 2.0, 0, 2.7),
              ("E", 4.0, 3.0, 2, 3.0), ("E", 14.0, 2.4, 0, 2.7), ("N", 12.0, 2.0, 4 - 1, 2.5)]
    hall(m, X0, X1, Y0, Y1, FL, "CONC", "DK", doors,
         parapet_gaps=[("W", land[4][0] - X0 - .3, 2.8), ("N", 11.5, 3.0)])
    ext_stairs(m, Xs, Y0, FL, side=-1)
    # Kokeriet: the lower red-brick hall east of the main hall. Its roof is level with main floor 2 (10 m).
    hall(m, -24.0, 0.0, 14.0, 34.0, [0.0, 5.0, 10.0], "BRICK", "DK",
         [("E", 4.0, 3.5, 0, 3.5), ("N", 6.0, 2.0, 0, 2.7), ("N", 12.0, 2.0, 1, 2.5), ("W", 14.0, 2.4, 0, 2.7)],
         parapet_gaps=[("W", 3.6, 3.4), ("N", 11.6, 2.8)])
    m.box(np.array((-20.6, 12.85, 9.8)), np.array((-16.4, 14.15, 10.0)), "ST")      # bridge to main floor 2 door (E wall 4..7)
    # Outside stair to the Kokeri roof from the north yard.
    m.stairs((0.6, 25.0, 0.0), (0, -1), 5.0, 1.3, "ST")
    m.box(np.array((0.1, 15.0, 4.8)), np.array((2.6, 17.5, 5.0)), "ST")
    m.stairs((2.0, 15.0, 5.0), (0, 1), 5.0, 1.3, "ST") if False else m.stairs((2.0, 17.5, 5.0), (0, 1), 5.0, 1.3, "ST")
    m.box(np.array((0.0, 25.0, 9.8)), np.array((2.6, 27.5, 10.0)), "ST")
    m.box(np.array((-.2, 26.0, 9.8)), np.array((.2, 27.5, 10.0)), "ST")
    # Chimney: the landmark you see from everywhere.
    m.cyl((-19.5, -18.0), 2.3, 0, 46, "BRICK", n=14, col_top="DK")
    for z in (14.0, 30.0, 44.0):
        m.cyl((-19.5, -18.0), 2.5, z, z + 1.0, "WHITE", n=14)
    # Silos with a catwalk over their tops and a ladder on the outer one.
    for sy in (-12.0, -4.0, 4.0, 12.0):
        m.cyl((30.0, sy), 3.6, 0, 19.9, "ST", n=16, col_top="DK")
        for z in (5.0, 12.0):
            m.cyl((30.0, sy), 3.75, z, z + .4, "RUST", n=16, cap_top=False)
    m.box(np.array((24.0, -1.0, 19.75)), np.array((30.0, 1.0, 20.0)), "ST")
    m.box(np.array((29.3, -15.6, 19.9)), np.array((30.7, 15.6, 20.0)), "ST")
    for y0, y1 in ((-15.6, -.8), (.8, 15.6)):
        m.rail_line((31.2, y0), (31.2, y1), 19.9)
    for x in (25.5, 28.0):
        for y in (-1.0, 1.0):
            m.box(np.array((x - .12, y - .12, 0)), np.array((x + .12, y + .12, 19.75)), "DK")
    # Conveyor gantry from the silo tops down to the north yard hopper.
    m.beam((30.0, 14.0, 19.0), (44.0, 30.0, 6.0), 1.6, 1.6, "RUST")
    m.box(np.array((41.0, 27.0, 0)), np.array((47.0, 33.0, 6.5)), "RUST")
    # Pipes along the walls.
    for z in (3.6, 4.2):
        m.beam((-23.5, 13.6, z), (23.5, 13.6, z), .4, .4, "RUST")
        m.beam((-23.5, -13.6, z + 4.0), (23.5, -13.6, z + 4.0), .4, .4, "RUST")
    return m


def fyr():
    m = Mesh("SM_FN_Oy2_Fyr")
    R, HT = 3.2, 22.0
    m.cyl((0, 0), R, 0, HT, "WHITE", n=20, col_top="DK")
    for z0 in (6.0, 13.0):
        m.cyl((0, 0), R + .03, z0, z0 + 2.0, "RED", n=20, cap_top=False)
    m.cyl((0, 0), 2.1, HT, HT + 3.2, "GL", n=12, col_top="DK")
    m.cyl((0, 0), 2.5, HT + 3.2, HT + 3.8, "RED", n=12)
    steps = int(HT / .2)
    for i in range(steps):
        a = math.radians(i * 11.0); z = (i + 1) * .2
        m.obox((3.85 * math.cos(a), 3.85 * math.sin(a), z - .1), (math.cos(a), math.sin(a), 0), (-math.sin(a), math.cos(a), 0), (0, 0, 1), .68, .44, .1, "ST")
        if i % 3 == 0:
            p = (4.55 * math.cos(a), 4.55 * math.sin(a))
            m.box(np.array((p[0] - .04, p[1] - .04, z)), np.array((p[0] + .04, p[1] + .04, z + 1.0)), "DK")
    end_a = (steps - 1) * 11.0; n = 24
    gap = {int(((end_a - k * 15) % 360) / 15) for k in range(1, 5)}
    m.ring_deck((0, 0), R, 5.4, HT - .2, HT, "DK", n=n, skip=gap)
    for k in range(n):
        if k in gap:
            continue
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        m.rail_line((5.4 * math.cos(a0), 5.4 * math.sin(a0)), (5.4 * math.cos(a1), 5.4 * math.sin(a1)), HT)
    m.box(np.array((-.7, -3.6, 0)), np.array((.7, -3.1, 2.3)), "RED")
    return m


def tanker():
    m = Mesh("SM_FN_Oy2_Tankanlegg")
    TH = 11.0
    for sx in (-9, 9):
        for sy in (-9, 9):
            m.cyl((sx, sy), 6.0, 0, TH, "WHITE", n=20, col_top="ST")
            m.cyl((sx, sy), 6.05, 2.0, 2.6, "BLUE", n=20, cap_top=False)
            for k in range(20):
                if k % 5 == 0:
                    continue
                a0, a1 = 2 * math.pi * k / 20, 2 * math.pi * (k + 1) / 20
                m.rail_line((sx + 5.8 * math.cos(a0), sy + 5.8 * math.sin(a0)), (sx + 5.8 * math.cos(a1), sy + 5.8 * math.sin(a1)), TH)
    hall(m, -1.45, 1.45, -4.0, 4.0, [0.0, 5.5, 11.0], "ST", "ST", (), stairs=False, columns=False, trim=None) if False else None
    m.stairs((-.7, -4.1, 0.0), (0, 1), 5.5, 1.3, "ST")
    m.box(np.array((-1.45, 4.15, 5.3)), np.array((1.45, 6.0, 5.5)), "ST")
    m.stairs((.7, 4.15, 5.5), (0, -1), 5.5, 1.3, "ST")
    m.box(np.array((-4.0, -6.0, 10.8)), np.array((4.0, -4.1, 11.0)), "ST")
    m.box(np.array((-4.0, -4.1, 10.8)), np.array((-2.6, 4.0, 11.0)), "ST")
    m.box(np.array((2.6, -4.1, 10.8)), np.array((4.0, 4.0, 11.0)), "ST")
    m.rail_line((-2.6, -4.1), (-2.6, 4.0), 11.0); m.rail_line((2.6, -4.1), (2.6, 4.0), 11.0)
    for x in (-3.3, 3.3):
        for y in (-5.0, 3.6):
            m.box(np.array((x - .12, y - .12, 0)), np.array((x + .12, y + .12, 10.8)), "DK")
    # Pipe racks between the tanks and the pump house.
    for y in (-1.0, 1.0):
        m.beam((-16, y, 3.0), (16, y, 3.0), .5, .5, "RUST")
    for x in (-14, -6, 6, 14):
        m.box(np.array((x - .15, -1.6, 0)), np.array((x + .15, 1.6, 2.75)), "DK")
    hall(m, 18.0, 30.0, -6.0, 6.0, [0.0, 4.5], "BLUE", "DK", [("S", 4.0, 2.0, 0, 2.6), ("E", 5.0, 2.0, 0, 2.6)], stairs=False, columns=False, parapet_gaps=[])
    return m


def kai():
    m = Mesh("SM_FN_Oy2_Kai")
    m.box(np.array((-40, -6, -7.0)), np.array((40, 22, 0)), "CONC")
    for x in range(-40, 41, 6):
        m.box(np.array((x - .2, 21.8, -.4)), np.array((x + .2, 22.3, .5)), "DK")
    m.box(np.array((-40, 21.6, 0)), np.array((40, 22.0, .25)), "YELLOW")
    x0, x1, y0, y1 = -34.0, -12.0, -4.0, 6.0
    m.wall((x0, y1), (x1, y1), 0, 8.0, .25, "RED", [(4, 4, 0, 3.6), (14, 1.8, 1.1, 2.4), (15.5, 1.6, 5.1, 6.4)], trim="WHITE")
    m.wall((x0, y0), (x1, y0), 0, 8.0, .25, "RED", [(3, 1.8, 1.1, 2.4), (10, 1.8, 1.1, 2.4), (8, 1.6, 5.1, 6.4)], trim="WHITE")
    m.wall((x0, y0), (x0, y1), 0, 8.0, .25, "RED", [(4, 1.6, 5.1, 6.4)], trim="WHITE")
    m.wall((x1, y0), (x1, y1), 0, 8.0, .25, "RED", [(3.5, 1.8, 0, 2.5), (6.0, 1.4, 4.0, 6.4)], trim="WHITE")
    m.slab(x0 + .12, x1 - .12, y0 + .12, y1 - .12, 3.8, 4.0, "WOOD", [(x0 + .2, x0 + 1.6, y0 + 1.0, y0 + 7.0)])
    m.stairs((x0 + .9, y0 + 1.0, 0), (0, 1), 4.0, 1.2, "WOOD")
    for s in (-1, 1):
        a = (x0 - .4, (y0 + y1) / 2, 10.0); b = (x1 + .4, (y0 + y1) / 2, 10.0)
        c = (x1 + .4, (y0 if s < 0 else y1) + s * .5, 7.8); d = (x0 - .4, (y0 if s < 0 else y1) + s * .5, 7.8)
        m.poly([a, b, c, d], "DK", outward=(0, s, 1)); m.poly([a, b, c, d], "DK", outward=(0, -s, -1))
    for xx in (x0, x1):
        m.poly([(xx, y0, 8.0), (xx, y1, 8.0), (xx, (y0 + y1) / 2, 10.0)], "RED", outward=(1 if xx == x1 else -1, 0, 0))
    m.stairs((x1 + 1.0, y0 + 5.0 + 1.3, 0), (0, -1), 4.0, 1.2, "WOOD")
    m.box(np.array((x1 + .1, y0 - 1.8, 3.8)), np.array((x1 + 1.7, y0 + 1.6, 4.0)), "WOOD")
    m.rail_line((x1 + 1.7, y0 - 1.8), (x1 + 1.7, y0 + 1.6), 4.0)
    return m


def naust(name):
    """Small two-storey red boathouse with a loft door and an outside stair."""
    m = Mesh(name)
    x0, x1, y0, y1 = -4.0, 4.0, -5.0, 5.0
    m.wall((x0, y0), (x1, y0), 0, 6.0, .22, "RED", [(2.0, 1.4, 1.0, 2.2), (3.0, 1.4, 3.8, 5.0)], trim="WHITE")
    m.wall((x0, y1), (x1, y1), 0, 6.0, .22, "RED", [(2.5, 3.0, 0, 2.8)], trim="WHITE")
    m.wall((x0, y0), (x0, y1), 0, 6.0, .22, "RED", [(4.0, 1.2, 1.0, 2.2)], trim="WHITE")
    m.wall((x1, y0), (x1, y1), 0, 6.0, .22, "RED", [(1.5, 1.2, 3.0, 5.2), (6.5, 1.2, 1.0, 2.2)], trim="WHITE")
    m.slab(x0 + .1, x1 - .1, y0 + .1, y1 - .1, 2.85, 3.0, "WOOD", [(x0 + .2, x0 + 1.5, y0 + .5, y0 + 5.0)])
    m.stairs((x0 + .85, y0 + .5, 0), (0, 1), 3.0, 1.1, "WOOD")
    for s in (-1, 1):
        a = (x0 - .3, 0, 8.0); b = (x1 + .3, 0, 8.0)
        c = (x1 + .3, s * (y1 + .4), 5.8); d = (x0 - .3, s * (y1 + .4), 5.8)
        m.poly([a, b, c, d], "DK", outward=(0, s, 1)); m.poly([a, b, c, d], "DK", outward=(0, -s, -1))
    for xx in (x0, x1):
        m.poly([(xx, y0, 6.0), (xx, y1, 6.0), (xx, 0, 8.0)], "RED", outward=(1 if xx == x1 else -1, 0, 0))
    m.stairs((x1 + 1.0, y0 - .2, 0), (0, 1), 3.0, 1.0, "WOOD")
    m.box(np.array((x1 + .1, y0 + 4.3, 2.85)), np.array((x1 + 1.6, y0 + 6.3, 3.0)), "WOOD")
    return m


def bunker():
    m = Mesh("SM_FN_Oy2_Bunker")
    m.wall((-6, -4), (6, -4), -1.2, 2.2, .6, "CONC", [(3, 4, 1.0, 1.5), (8, 2.6, -1.2, 1.2)])
    m.wall((-6, 4), (6, 4), -1.2, 2.2, .6, "CONC", [(2, 4, 1.0, 1.5), (7, 4, 1.0, 1.5)])
    m.wall((-6, -4), (-6, 4), -1.2, 2.2, .6, "CONC", [(2.5, 3, 1.0, 1.5)])
    m.wall((6, -4), (6, 4), -1.2, 2.2, .6, "CONC", [(2.5, 3, 1.0, 1.5)])
    m.slab(-6.4, 6.4, -4.4, 4.4, 2.2, 2.7, "CONC")
    m.slab(-5.7, 5.7, -3.7, 3.7, -1.5, -1.2, "CONC")
    m.stairs((5.0, -6.2, -1.2), (-1, 0), 1.4, 1.3, "CONC", stringer=False)
    m.stairs((-4.0, 5.6, 0.0), (1, 0), 2.7, 1.2, "CONC")
    return m


def bru():
    m = Mesh("SM_FN_Oy2_Bru")
    m.box(np.array((-3.5, -14, -.6)), np.array((3.5, 14, 0)), "WOOD")
    for x in (-3.4, 3.4):
        m.rail_line((x, -14), (x, 14), 0, "RUST")
    for y in (-8, 0, 8):
        for x in (-3, 3):
            m.box(np.array((x - .3, y - .3, -10)), np.array((x + .3, y + .3, -.6)), "DK")
    return m


def kant():
    m = Mesh("SM_FN_Oy2_Kant")
    n = 72
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        p0 = (372 * math.cos(a0), 372 * math.sin(a0)); p1 = (372 * math.cos(a1), 372 * math.sin(a1))
        m.poly([(p0[0], p0[1], -30), (p1[0], p1[1], -30), (p1[0], p1[1], 70), (p0[0], p0[1], 70)], "DK", outward=(-(p0[0] + p1[0]), -(p0[1] + p1[1]), 0))
    return m


if __name__ == "__main__":
    ms = [terrain(), fabrikk(), fyr(), tanker(), kai(), naust("SM_FN_Oy2_Naust"), bunker(), bru(), kant()]
    for mm in ms:
        mm.write(f"{OUT}\\{mm.name}.obj"); print(mm.name, mm.tris())
