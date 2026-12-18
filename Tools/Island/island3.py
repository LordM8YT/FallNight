"""Sildholmen v3: the island as a dense, worn harbour town (Synty style) around the herring-oil factory.
Reuses the v2 POI meshes (factory, quay, boathouse, tank farm, bunker, lighthouse, edge) and adds:
paved town terrain, ~16 enterable 2-4 storey building variants placed on a block grid, roof walkways.
Writes out3/*.obj and out3/layout.json. Metres, X north, Y east, Z up."""
import json, math, os
import numpy as np
from geo import Mesh
import island2 as V2
from island2 import POI, ROADS, coast_r, seg_dist, poly_dist, pad_weight, hall

OUT = os.path.dirname(os.path.abspath(__file__)) + r"\out3"
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(31)
TOWN_R = 262.0


def town_weight(x, y):
    r = math.hypot(x, y); d = coast_r(math.atan2(y, x)) - r
    return float(np.clip((d - 16) / 22, 0, 1) * np.clip((TOWN_R - r) / 30, 0, 1))


def height(x, y):
    """v2 terrain (cliffs, beaches, POI pads) but the town interior is a gentle paved plateau. No ravine."""
    r = math.hypot(x, y); t = math.atan2(y, x); d = coast_r(t) - r
    base = 10.0 + 1.6 * math.sin(x / 41) + 1.3 * math.cos(y / 33) + 1.0 * math.sin((x + y) / 57)
    for (hx, hy), amp, wid in V2.HILLS:
        base += amp * math.exp(-((x - hx) ** 2 + (y - hy) ** 2) / (wid * wid))
    beach = max(math.exp(-(((t - b + math.pi) % (2 * math.pi) - math.pi) / .22) ** 2) for b in V2.BEACHES)
    band = 7 + 30 * beach
    if d < 0:
        return max(-2.0 - 0.5 * (-d) - 4 * (1 - beach), -28.0), "sea"
    w = min(1.0, d / band); w = w * w * (3 - 2 * w)
    low = 0.4 if beach > .3 else -1.0
    h = low + (base - low) * w
    kind = "cliff" if (beach < .3 and d < band) else ("beach" if d < band * .5 else "land")
    tw = town_weight(x, y)
    if tw > 0:
        town_h = 9.0 + 0.8 * math.sin(x / 70) + 0.7 * math.cos(y / 60) + 0.004 * (x + y)
        h = h * (1 - tw) + town_h * tw
        if tw > .55:
            kind = "town"
    for k in POI:
        pw = pad_weight(x, y, k)
        if pw > 0:
            h = h * (1 - pw) + POI[k]["h"] * pw
            if pw > .97:
                kind = k
    return h, kind


def terrain():
    m = Mesh("SM_FN_Oy3_Terreng")
    S = 4.0; xs = np.arange(-400, 400.1, S); N = len(xs)
    H = np.zeros((N, N)); K = np.empty((N, N), dtype=object)
    for i, x in enumerate(xs):
        for j, y in enumerate(xs):
            H[i, j], K[i, j] = height(x, y)
    padc = {"fabrikk": "CONC", "kai": "CONC", "fyr": "GRASS2", "leir": "DIRT", "bolig": "ASPH", "tank": "GRAVEL", "mast": "GRAVEL"}
    for i in range(N - 1):
        for j in range(N - 1):
            if H[i:i + 2, j:j + 2].max() < -27.5:
                continue
            for tri in (((0, 0), (1, 0), (1, 1)), ((0, 0), (1, 1), (0, 1))):
                pts = [(xs[i + a], xs[j + b], H[i + a, j + b]) for a, b in tri]
                P = np.array(pts); n = np.cross(P[1] - P[0], P[2] - P[0]); n /= np.linalg.norm(n) + 1e-9
                slope = 1 - abs(n[2]); zc = P[:, 2].mean()
                kinds = [K[i + a, j + b] for a, b in tri]
                x, y = xs[i], xs[j]
                if zc < -.4:
                    col = "SEABED" if zc < -3 else "SAND"
                elif slope > .38 or ("cliff" in kinds and slope > .2):
                    col = "ROCK"
                elif kinds[0] in padc and kinds[0] == kinds[1] == kinds[2]:
                    col = padc[kinds[0]]
                elif "town" in kinds:
                    v = math.sin(x / 13) * math.cos(y / 17) + .5 * math.sin((x - y) / 7)
                    col = "ASPH" if v > -.55 else ("ASPH2" if v > -1.1 else "DIRT")
                elif any(poly_dist((x, y), line) < 3.8 for line in ROADS) and slope < .3:
                    col = "ASPH2"
                elif zc < 1.5:
                    col = "SAND"
                else:
                    v = math.sin(x / 23) + math.cos(y / 19) + .6 * math.sin((x - y) / 11)
                    col = "MIL" if v > .9 else ("DIRT" if v < -1.7 else "GRASS2")
                m.poly(pts, col, outward=(0, 0, 1))
    np.save(OUT + r"\H.npy", H)
    return m


# ------------------------------------------------------------------ building variants
FH = 3.5   # storey height
STYLES = {
    # Norwegian coastal palette: falu red, white, ochre, blue-grey wood (2026-12-17; was partly brick and plaster).
    "kai":    dict(cols=["RED", "OCHRE", "WHITE", "BLUEGREY", "RED", "YELLOW"], floors=(2, 3), roof="DK"),
    "bolig":  dict(cols=["WHITE", "RED", "YELLOW", "BLUEGREY", "WHITE", "OCHRE"], floors=(2, 3), roof="DK"),
    "sentrum": dict(cols=["WHITE", "PLASTER", "OCHRE", "BLUEGREY", "RED", "GREEN2"], floors=(2, 4), roof="DK"),
    "industri": dict(cols=["CONC", "RUST", "BLUEGREY", "GREEN2"], floors=(1, 2), roof="RUST"),
}

def gable_roof(m, X0, X1, Y0, Y1, zk, col, wallcol, pitch=36.0, over=.4):
    """Saddle roof over a 1 m knee wall that tops out at zk; ridge along Y at x = 0.
    The loft under it stays walkable (the stair still comes up through the top slab)."""
    t = math.tan(math.radians(pitch))
    half = (X1 - X0) / 2
    rise = (half + over) * t
    for sgn in (-1, 1):
        xa, xb = sgn * (half + over), 0.0
        za, zb = zk - over * t, zk + half * t
        L = math.hypot(xb - xa, zb - za)
        ax = ((xb - xa) / L, 0, (zb - za) / L)
        az = (-ax[2], 0, ax[0]) if sgn < 0 else (ax[2], 0, -ax[0])
        if az[2] < 0:
            az = (-az[0], 0, -az[2])
        m.obox(((xa + xb) / 2, (Y0 + Y1) / 2, (za + zb) / 2 + .08), ax, (0, 1, 0), az, L / 2, (Y1 - Y0) / 2 + over, .08, col)
    # Gable ends, both faces (seen from the loft too), with a small round-top vent window feel via a dark square.
    ridge = zk + half * t
    for y, n in ((Y0, -1), (Y1, 1)):
        tri = [(X0, y, zk), (X1, y, zk), (0.0, y, ridge)]
        m.poly(tri, wallcol, outward=(0, n, 0))
        m.poly(tri, wallcol, outward=(0, -n, 0))
        m.box(np.array((-.45, y - .02 * n - .02, zk + .5)), np.array((.45, y + .02 * n + .02, zk + 1.3)), "DK")
    return ridge


def building(name, W, D, floors, col, roof, industrial=False):
    m = Mesh(name)
    X0, X1, Y0, Y1 = -W / 2, W / 2, -D / 2, D / 2
    fh = 5.5 if industrial else FH
    FL = [k * fh for k in range(floors + 1)]
    doors = [("N", W / 2 - 1.0, 2.0, 0, 2.6), ("E", 2.0, 1.6, 0, 2.5), ("W", D - 3.6, 1.6, 0, 2.5)]
    if industrial:
        doors = [("N", W / 2 - 2.5, 5.0, 0, 4.5), ("E", 2.0, 1.8, 0, 2.6), ("W", D - 3.8, 1.8, 0, 2.6)]
    mid = [("N", W / 2 - 1.2, 2.4), ("S", W / 2 - 1.2, 2.4), ("W", D / 2 - 1.2, 2.4), ("E", D / 2 - 1.2, 2.4)]
    wood = not industrial
    hall(m, X0, X1, Y0, Y1, FL, col, roof, doors, stairs=True, parapet_gaps=mid, columns=False, trim="WHITE" if wood else "DK",
         stair_col="WOOD" if wood else "ST", riser_col="WHITE" if wood else None)
    # Cornice / eave board as a ring round the outside of the walls (open in the middle, so the last flight reaches the top).
    zc0, zc1 = FL[-1] - .4, FL[-1] - .2
    rc = "WHITE" if wood else "DK"
    m.box(np.array((X0 - .25, Y0 - .25, zc0)), np.array((X0 + .15, Y1 + .25, zc1)), rc)
    m.box(np.array((X1 - .15, Y0 - .25, zc0)), np.array((X1 + .25, Y1 + .25, zc1)), rc)
    m.box(np.array((X0 + .15, Y0 - .25, zc0)), np.array((X1 - .15, Y0 + .15, zc1)), rc)
    m.box(np.array((X0 + .15, Y1 - .15, zc0)), np.array((X1 - .15, Y1 + .25, zc1)), rc)
    if wood:
        # White corner boards, the signature of Norwegian wooden houses.
        if col != "WHITE":
            for x in (X0, X1):
                for y in (Y0, Y1):
                    m.box(np.array((x - .2, y - .2, FL[0])), np.array((x + .2, y + .2, FL[-1] + 1.9)), "WHITE")
        # Saddle roof over the knee wall (the old flat roof is now a loft floor), red tiles on light walls.
        rcol = "RED" if col in ("WHITE", "YELLOW", "PLASTER") else roof
        # Raise the knee wall to 1.9 m so the last flight (which ends 1.1 m from the wall) has headroom in the loft
        # (FNStairTest 2026-12-17: 7 of 55 flights stopped under the slope with a 1.0 m knee wall).
        zk = FL[-1] + 1.9
        T = .3
        for (a, b) in (((X0, Y0), (X1, Y0)), ((X0, Y1), (X1, Y1)), ((X0, Y0), (X0, Y1)), ((X1, Y0), (X1, Y1))):
            L = math.dist(a, b)
            m.wall(a, b, FL[-1] + 1.0, zk, T, col, [(L / 2 - .6, 1.2, .1, .7)], trim="WHITE")   # hole heights are relative to the wall base
        ridge = gable_roof(m, X0, X1, Y0, Y1, zk, rcol, col)
        # Chimney just off the ridge (at the eave it stuck out metres above the roof like a pole).
        m.box(np.array((.35, Y1 - 2.2, FL[-1])), np.array((1.05, Y1 - 1.5, ridge + .8)), "DK")
    else:
        for k in range(3):
            m.cyl((X0 + 3 + k * 3.0, Y1 - 2.0), .5, FL[-1], FL[-1] + 1.2, "ST", n=8)
    # Balconies on the street side of houses (cover and an outside angle).
    if not industrial and floors >= 2:
        for k in range(1, floors):
            z = FL[k]
            m.box(np.array((X1, -2.5, z - .2)), np.array((X1 + 1.3, 2.5, z)), "WOOD")
            m.rail_line((X1 + 1.3, -2.5), (X1 + 1.3, 2.5), z, col="WHITE")
    return m


def gangbro():
    """Roof walkway, 1 m long along X (scaled in UE), 1.4 m wide, with rails."""
    m = Mesh("SM_FN_Oy3_Gangbro")
    m.box(np.array((-.5, -.7, -.12)), np.array((.5, .7, 0)), "WOOD")
    for y in (-.7, .7):
        m.box(np.array((-.5, y - .04, 0)), np.array((.5, y + .04, 1.0)), "DK")
    return m


def district(x, y):
    t = math.degrees(math.atan2(y, x))
    if x < -125 or (x < -60 and abs(y) > 150):
        return "industri"
    if 15 < t < 85 and math.hypot(x, y) > 90:
        return "kai"
    if x > 60:
        return "bolig"
    return "sentrum"


if __name__ == "__main__":
    import sys
    meshes = [gangbro()] if "noterrain" in sys.argv else [terrain(), gangbro()]
    variants = {}
    for style, S in STYLES.items():
        for k in range(6 if style != "industri" else 4):
            W = float(rng.choice([9.0, 10.0, 11.0, 12.0, 13.0])) if style != "industri" else float(rng.choice([22.0, 26.0]))
            D = float(rng.choice([9.0, 10.0, 11.0, 12.0, 13.0])) if style != "industri" else float(rng.choice([18.0, 20.0]))
            fl = int(rng.integers(S["floors"][0], S["floors"][1] + 1))
            col = S["cols"][k % len(S["cols"])]
            nm = f"SM_FN_Oy3b_Bygg_{style}_{k}"
            meshes.append(building(nm, W, D, fl, col, S["roof"], industrial=(style == "industri")))
            variants[nm] = dict(style=style, W=W, D=D, floors=fl, fh=(5.5 if style == "industri" else FH))
    for mm in meshes:
        mm.write(f"{OUT}\\{mm.name}.obj"); print(mm.name, mm.tris())
    json.dump(variants, open(OUT + r"\variants.json", "w"), indent=1)
