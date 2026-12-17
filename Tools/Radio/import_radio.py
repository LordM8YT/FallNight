"""The Last Transmission: import the transmitter mesh and the radio sounds (run with the editor closed):

UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import os
import unreal

# The commandlet cannot take a script path with spaces; a tiny launcher elsewhere sets FN_RADIO_DIR and execs this file.
HERE = os.environ.get("FN_RADIO_DIR") or os.path.dirname(os.path.abspath(__file__))
SYNTY = "/Game/Pakker/Polygon_BattleRoyale/Materials/M_PolygonBattleRoyale_01_A.M_PolygonBattleRoyale_01_A"
MESH_DIR = "/Game/FallNight/Radio"
AUDIO_DIR = "/Game/FallNight/Audio/Radio"
tools = unreal.AssetToolsHelpers.get_asset_tools()


def task(src, dest):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", src)
    t.set_editor_property("destination_path", dest)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    t.set_editor_property("replace_existing", True)
    return t


# ---- mesh
obj = os.path.join(HERE, "model", "SM_FN_Radio_Kystradio.obj")
mt = task(obj, MESH_DIR)
tools.import_asset_tasks([mt])
paths = list(mt.get_editor_property("imported_object_paths"))
unreal.log("FNRadioImport mesh: %s" % paths)
mat = unreal.load_asset(SYNTY)
for p in paths:
    a = unreal.load_asset(p)
    if isinstance(a, unreal.StaticMesh):
        mats = a.get_editor_property("static_materials")
        for sm in mats:
            sm.set_editor_property("material_interface", mat)
        a.set_editor_property("static_materials", mats)
        body = a.get_editor_property("body_setup")
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        unreal.EditorAssetLibrary.save_loaded_asset(a, False)
        unreal.log("FNRadioImport mesh ok: %s tris=%d" % (p, a.get_num_triangles(0)))

# ---- sounds
wavs = [os.path.join(HERE, "audio", f) for f in sorted(os.listdir(os.path.join(HERE, "audio"))) if f.lower().endswith(".wav")]
tasks = [task(w, AUDIO_DIR) for w in wavs]
tools.import_asset_tasks(tasks)
for t in tasks:
    for p in t.get_editor_property("imported_object_paths"):
        a = unreal.load_asset(p)
        if isinstance(a, unreal.SoundWave) and "Loop" in p:
            a.set_editor_property("looping", True)
            unreal.EditorAssetLibrary.save_loaded_asset(a, False)
        unreal.log("FNRadioImport sound: %s" % p)
unreal.log("FNRadioImport: DONE")
