"""Replace the generated town houses (SM_FN_Oy3c_Bygg_*) with new OBJs, keeping every reference in the map.

Importing over the existing assets (replace_existing) loses the UVs and the material, so the OBJs are imported fresh
into DEST (same asset names, new folder), given the Synty material, and then consolidated: every reference to the old
asset (the map's actors) moves to the new one. FNBuildings looks houses up by mesh NAME, so the folder does not matter.
Run as a commandlet through a launcher that sets FN_HOUSES_DIR and FN_HOUSES_DEST:
UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<launcher> -unattended -nosplash -nullrhi
"""
import os
import unreal

SRC = os.environ["FN_HOUSES_DIR"]
DEST = os.environ.get("FN_HOUSES_DEST", "/Game/FallNight/Playtest/Island3d")
MAP = "/Game/FallNight/Playtest/L_FN_Sildholmen"
SYNTY = "/Game/Pakker/Polygon_BattleRoyale/Materials/M_PolygonBattleRoyale_01_A.M_PolygonBattleRoyale_01_A"
mat = unreal.load_asset(SYNTY)
lib = unreal.EditorAssetLibrary

tasks = []
for f in sorted(os.listdir(SRC)):
    if f.startswith("SM_FN_Oy3c_Bygg_") and f.endswith(".obj"):
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(SRC, f))
        t.set_editor_property("destination_path", DEST)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", True)
        t.set_editor_property("replace_existing", True)
        tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
n = 0
for t in tasks:
    for p in t.get_editor_property("imported_object_paths"):
        new = unreal.load_asset(p)
        if not isinstance(new, unreal.StaticMesh):
            continue
        # set_editor_property on the static_materials array did not stick in a commandlet; set_material does.
        for i in range(len(new.get_editor_property("static_materials"))):
            new.set_material(i, mat)
        body = new.get_editor_property("body_setup")
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        lib.save_loaded_asset(new, False)
        uv = unreal.EditorStaticMeshLibrary.get_num_uv_channels(new, 0)
        name = new.get_name()
        # Every older copy with this name (Island3 and any earlier run) is folded into the new one.
        for folder in ("/Game/FallNight/Playtest/Island3",):
            old_path = "%s/%s" % (folder, name)
            if folder != DEST and lib.does_asset_exist(old_path):
                old = unreal.load_asset(old_path)
                ok = lib.consolidate_assets(new, [old])
                unreal.log("FNHouses: %s -> %s consolidate=%s" % (old_path, p, ok))
        n += 1
        unreal.log("FNHouses: %s tris=%d uv=%d" % (p, new.get_num_triangles(0), uv))
unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.log("FNHouses: DONE %d meshes, map saved" % n)
