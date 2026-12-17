"""Tiny mesh kit: geometry in Unreal coordinates (metres, X north, Y east, Z up), written as OBJ in cm.

The UE OBJ importer mirrors Y, so vertices are stored as (X, -Y, Z) and faces are oriented
counter-clockwise from outside in that mirrored, right-handed space (same as the Blender crane).
Every face gets one UV that points at a flat colour cell in the Synty atlas.
"""
import json, math
import numpy as np

SW = json.load(open(r"C:\Users\Patri\Desktop\FallNight UE5\FallNight\SourceAssets\FallNight\Playtest\swatches.json"))
SW["OR"] = [0.1337890625, 0.2041015625]     # the crane's orange, already proven in game


class Mesh:
    def __init__(self, name):
        self.name = name
        self.V = []      # mirrored (x, -y, z) in metres
        self.F = []      # (indices, colour)

    # ---- low level
    def _v(self, p):
        self.V.append((p[0], -p[1], p[2]))
        return len(self.V) - 1

    def poly(self, pts, col, outward=None):
        """pts in UE coords. If outward is given the winding is fixed to face that way."""
        idx = [self._v(p) for p in pts]
        if outward is not None:
            P = [np.array(self.V[i]) for i in idx]
            n = np.cross(P[1] - P[0], P[2] - P[0])
            o = np.array((outward[0], -outward[1], outward[2]))
            if np.dot(n, o) < 0:
                idx = idx[::-1]
        self.F.append((idx, col))

    # ---- shapes
    def obox(self, c, ax, ay, az, hx, hy, hz, col, skip=()):
        """Oriented box: centre c, unit axes ax/ay/az, half sizes."""
        c, ax, ay, az = (np.array(v, float) for v in (c, ax, ay, az))
        for axis, h, others in ((ax, hx, (ay, hy, az, hz)), (ay, hy, (ax, hx, az, hz)), (az, hz, (ax, hx, ay, hy))):
            u, hu, w, hw = others
            for s in (1, -1):
                if (tuple(axis), s) in skip:
                    continue
                fc = c + axis * h * s
                pts = [fc + u * hu * a + w * hw * b for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                self.poly(pts, col, outward=axis * s)

    def box(self, a, b, col):
        a, b = np.minimum(a, b), np.maximum(a, b)
        c = (a + b) / 2; h = (b - a) / 2
        if min(h) <= 0:
            return
        self.obox(c, (1, 0, 0), (0, 1, 0), (0, 0, 1), h[0], h[1], h[2], col)

    def beam(self, p0, p1, w, h, col):
        p0, p1 = np.array(p0, float), np.array(p1, float)
        d = p1 - p0; L = np.linalg.norm(d)
        if L < 1e-4:
            return
        ax = d / L
        up = np.array((0, 0, 1.0)) if abs(ax[2]) < .95 else np.array((1.0, 0, 0))
        ay = np.cross(up, ax); ay /= np.linalg.norm(ay)
        az = np.cross(ax, ay)
        self.obox((p0 + p1) / 2, ax, ay, az, L / 2, w / 2, h / 2, col)

    def cyl(self, c, r, z0, z1, col, n=16, cap_top=True, cap_bot=False, col_top=None):
        cx, cy = c
        ring = [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]
        for i in range(n):
            a, b = ring[i], ring[(i + 1) % n]
            mid = ((a[0] + b[0]) / 2 - cx, (a[1] + b[1]) / 2 - cy, 0)
            self.poly([(a[0], a[1], z0), (b[0], b[1], z0), (b[0], b[1], z1), (a[0], a[1], z1)], col, outward=mid)
        if cap_top:
            self.poly([(p[0], p[1], z1) for p in ring], col_top or col, outward=(0, 0, 1))
        if cap_bot:
            self.poly([(p[0], p[1], z0) for p in ring], col, outward=(0, 0, -1))

    def ring_deck(self, c, r0, r1, z0, z1, col, n=24, skip=()):
        cx, cy = c
        for i in range(n):
            if i in skip:
                continue
            t0, t1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
            pts = lambda r, t: (cx + r * math.cos(t), cy + r * math.sin(t))
            a0, a1, b0, b1 = pts(r0, t0), pts(r0, t1), pts(r1, t0), pts(r1, t1)
            self.poly([(a0[0], a0[1], z1), (b0[0], b0[1], z1), (b1[0], b1[1], z1), (a1[0], a1[1], z1)], col, outward=(0, 0, 1))
            self.poly([(a0[0], a0[1], z0), (b0[0], b0[1], z0), (b1[0], b1[1], z0), (a1[0], a1[1], z0)], col, outward=(0, 0, -1))
            mo = ((b0[0] + b1[0]) / 2 - cx, (b0[1] + b1[1]) / 2 - cy, 0)
            self.poly([(b0[0], b0[1], z0), (b1[0], b1[1], z0), (b1[0], b1[1], z1), (b0[0], b0[1], z1)], col, outward=mo)

    def rail_line(self, p0, p1, z, col="DK", h=1.05):
        p0, p1 = np.array(p0, float), np.array(p1, float)
        self.beam((p0[0], p0[1], z + h), (p1[0], p1[1], z + h), .07, .07, col)
        self.beam((p0[0], p0[1], z + h * .5), (p1[0], p1[1], z + h * .5), .05, .05, col)
        L = np.linalg.norm(p1 - p0); k = max(1, int(L / 2.2))
        for i in range(k + 1):
            p = p0 + (p1 - p0) * i / k
            self.box(np.array((p[0] - .05, p[1] - .05, z)), np.array((p[0] + .05, p[1] + .05, z + h)), col)

    def stairs(self, start, direction, rise, width, col="ST", step_rise=.2, tread=.3, stringer=True,
               riser_col=None, rail_away=None, rail_col="DK"):
        """Straight flight from start (x, y, z) going along unit direction (dx, dy) and up by rise.
        Each step is a 20 cm tread (good collision). riser_col adds closed risers under each tread nose;
        rail_away=(x, y) puts a handrail with posts on the side away from that point (e.g. the wall)."""
        sx, sy, sz = start; dx, dy = direction
        n = max(1, int(round(abs(rise) / step_rise))); r = rise / n
        nx, ny = -dy, dx   # side vector
        for i in range(n):
            a = i * tread; b = a + tread
            z = sz + r * (i + 1)
            c0 = (sx + dx * a, sy + dy * a); c1 = (sx + dx * b, sy + dy * b)
            cx, cy = (c0[0] + c1[0]) / 2, (c0[1] + c1[1]) / 2
            # Tread with a 3 cm nosing over the riser below.
            self.obox((cx - dx * .015, cy - dy * .015, z - .1), (dx, dy, 0), (nx, ny, 0), (0, 0, 1), tread / 2 + .015, width / 2, .1, col)
            if riser_col:
                fx, fy = sx + dx * (a + .02), sy + dy * (a + .02)
                self.obox((fx, fy, z - .2 - r / 2), (dx, dy, 0), (nx, ny, 0), (0, 0, 1), .02, width / 2 - .02, r / 2, riser_col)
        if stringer:
            L = n * tread
            for s in (-1, 1):
                ox, oy = nx * (width / 2 + .05) * s, ny * (width / 2 + .05) * s
                self.beam((sx + ox, sy + oy, sz + .05), (sx + dx * L + ox, sy + dy * L + oy, sz + rise - .05), .1, .3, "DK" if riser_col is None else riser_col)
        if rail_away is not None:
            L = n * tread
            best = max((-1, 1), key=lambda s: (sx + nx * s - rail_away[0]) ** 2 + (sy + ny * s - rail_away[1]) ** 2)
            ox, oy = nx * (width / 2 + .05) * best, ny * (width / 2 + .05) * best
            p0 = (sx + ox, sy + oy, sz + .95); p1 = (sx + dx * L + ox, sy + dy * L + oy, sz + rise + .95)
            self.beam(p0, p1, .06, .06, rail_col)
            for k in range(0, n + 1, 3):
                px, py = sx + dx * k * tread + ox, sy + dy * k * tread + oy
                zb = sz + r * k
                self.box(np.array((px - .03, py - .03, zb)), np.array((px + .03, py + .03, zb + .95)), rail_col)
        return (sx + dx * n * tread, sy + dy * n * tread, sz + rise)

    def wall(self, p0, p1, z0, z1, t, col, holes=(), trim=None):
        """Straight wall from p0 to p1 (2D), thickness t, with rectangular holes (offset_m, width, bottom, top)."""
        p0, p1 = np.array(p0, float), np.array(p1, float)
        d = p1 - p0; L = np.linalg.norm(d); ax = d / L
        n = np.array((-ax[1], ax[0]))
        def seg(u0, u1, za, zb):
            if u1 - u0 < .01 or zb - za < .01:
                return
            c2 = p0 + ax * (u0 + u1) / 2
            self.obox((c2[0], c2[1], (za + zb) / 2), (ax[0], ax[1], 0), (n[0], n[1], 0), (0, 0, 1), (u1 - u0) / 2, t / 2, (zb - za) / 2, col)
        # Holes that share the same column (offset, width) are stacked floors; fill between them.
        cols = {}
        for (o, w, b, tp) in holes:
            cols.setdefault((round(o, 3), round(w, 3)), []).append((b, tp))
        u = 0.0
        for (o, w) in sorted(cols):
            seg(u, o, z0, z1)
            zs = sorted(cols[(o, w)])
            cur = z0
            for (b, tp) in zs:
                seg(o, o + w, cur, z0 + b)
                cur = max(cur, z0 + tp)
                if trim:
                    c2 = p0 + ax * (o + w / 2)
                    self.obox((c2[0], c2[1], z0 + b - .05), (ax[0], ax[1], 0), (n[0], n[1], 0), (0, 0, 1), w / 2 + .1, t / 2 + .06, .06, trim)
            seg(o, o + w, cur, z1)
            u = o + w
        seg(u, L, z0, z1)

    def slab(self, x0, x1, y0, y1, z0, z1, col, holes=()):
        """Horizontal slab with rectangular holes ((hx0, hx1, hy0, hy1), ...). Holes must not overlap."""
        rects = [(x0, x1, y0, y1)]
        for (hx0, hx1, hy0, hy1) in holes:
            nr = []
            for (a0, a1, b0, b1) in rects:
                if hx1 <= a0 or hx0 >= a1 or hy1 <= b0 or hy0 >= b1:
                    nr.append((a0, a1, b0, b1)); continue
                if hx0 > a0: nr.append((a0, hx0, b0, b1))
                if hx1 < a1: nr.append((hx1, a1, b0, b1))
                cx0, cx1 = max(a0, hx0), min(a1, hx1)
                if hy0 > b0: nr.append((cx0, cx1, b0, hy0))
                if hy1 < b1: nr.append((cx0, cx1, hy1, b1))
            rects = nr
        for (a0, a1, b0, b1) in rects:
            self.box(np.array((a0, b0, z0)), np.array((a1, b1, z1)), col)

    # ---- output
    def tris(self):
        return sum(len(f) - 2 for f, _ in self.F)

    def write(self, path):
        cols = sorted({c for _, c in self.F})
        with open(path, "w") as fo:
            fo.write(f"# {self.name}\n")
            for c in cols:
                fo.write(f"vt {SW[c][0]:.5f} {SW[c][1]:.5f}\n")
            fo.write("".join(f"v {x * 100:.2f} {y * 100:.2f} {z * 100:.2f}\n" for x, y, z in self.V))
            fo.write(f"usemtl {self.name}\n")
            for idx, c in self.F:
                t = cols.index(c) + 1
                fo.write("f " + " ".join(f"{i + 1}/{t}" for i in idx) + "\n")
        return path
