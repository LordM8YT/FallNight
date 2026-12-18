"""Import the four Meshy houses (non-enterable filler at the town fringe) and place them at the spots in FN_SPOTS_JSON.
Commandlet, editor closed. FN_HOUSES_SRC = folder with house1..house4/model.glb. Re-running replaces earlier placements."""
import json, os
import unreal

SRC = os.environ["FN_HOUSES_SRC"]
SPOTS = json.load(open(os.environ["FN_SPOTS_JSON"]))
DEST = "/Game/FallNight/Houses/Meshy"
MAP = "/Game/FallNight/Playtest/L_FN_Sildholmen"
HEIGHT = {1: 650.0, 2: 900.0, 3: 1200.0, 4: 750.0}   # target height in cm per variant
lib = unreal.EditorAssetLibrary

meshes = {}
for v in (1, 2, 3, 4):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", os.path.join(SRC, "house%d" % v, "model.glb"))
    t.set_editor_property("destination_path", "%s/House%d" % (DEST, v))
    t.set_editor_property("destination_name", "SM_FN_MeshyHouse_%d" % v)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    t.set_editor_property("replace_existing", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    for p in t.get_editor_property("imported_object_paths"):
        a = unreal.load_asset(p)
        if a:
            lib.set_metadata_tag(a, "AI_Generated", "Meshy 2026-12-18")
            lib.save_loaded_asset(a, False)
        if isinstance(a, unreal.StaticMesh):
            # Solid block for collision: these houses are not meant to be entered.
            unreal.EditorStaticMeshLibrary.remove_collisions(a)
            unreal.EditorStaticMeshLibrary.add_simple_collisions(a, unreal.ScriptCollisionShapeType.BOX)
            lib.save_loaded_asset(a, False)
            meshes[v] = a

world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if a.get_actor_label().startswith("FN_MeshyHouse_"):
        unreal.EditorLevelLibrary.destroy_actor(a)
n = 0
for i, s in enumerate(SPOTS):
    m = meshes.get(s["v"])
    if not m:
        continue
    b = m.get_bounding_box()
    h = b.max.z - b.min.z
    scale = HEIGHT[s["v"]] / max(h, 1.0)
    z = s["z"] - b.min.z * scale - 15.0   # sink a little so the base never floats on uneven ground
    act = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(s["x"], s["y"], z), unreal.Rotator(0, 0, s["yaw"]))
    act.static_mesh_component.set_static_mesh(m)
    act.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    act.set_actor_label("FN_MeshyHouse_%02d" % i)
    n += 1
unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.log("FNMeshyHouses: DONE %d placed" % n)
