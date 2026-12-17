"""Rebuilds the Oy3b building meshes from out3/variants.json (same sizes as in the map).
Usage: regen3c.py <outdir> <name-prefix> [fix]"""
import sys, json, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import island3 as I
outdir, prefix = sys.argv[1], sys.argv[2]
os.makedirs(outdir, exist_ok=True)
V = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "out3", "variants.json")))
for nm, v in V.items():
    style = v["style"]; k = int(nm.rsplit("_", 1)[1]); S = I.STYLES[style]
    col = S["cols"][k % len(S["cols"])]
    m = I.building(nm.replace("SM_FN_Oy3b_", prefix), v["W"], v["D"], v["floors"], col, S["roof"], industrial=(style == "industri"))
    m.write(os.path.join(outdir, m.name + ".obj"))
print("ok", len(V))
