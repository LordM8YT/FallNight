"""Import SM_FN_Oy3_Pads (smooth draped POI pads, Tools/Island/pads.py) and place it at the world origin in the map.
Commandlet, editor closed; a launcher sets FN_PADS_OBJ."""
import os
import unreal

OBJ = os.environ["FN_PADS_OBJ"]
DEST = "/Game/FallNight/Playtest/Island3d"
MAP = "/Game/FallNight/Playtest/L_FN_Sildholmen"
SYNTY = "/Game/Pakker/Polygon_BattleRoyale/Materials/M_PolygonBattleRoyale_01_A.M_PolygonBattleRoyale_01_A"

t = unreal.AssetImportTask()
t.set_editor_property("filename", OBJ)
t.set_editor_property("destination_path", DEST)
t.set_editor_property("automated", True)
t.set_editor_property("save", True)
t.set_editor_property("replace_existing", True)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
mesh = None
for p in t.get_editor_property("imported_object_paths"):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.StaticMesh):
        mesh = a
mat = unreal.load_asset(SYNTY)
for i in range(len(mesh.get_editor_property("static_materials"))):
    mesh.set_material(i, mat)
body = mesh.get_editor_property("body_setup")
if body:
    # Purely visual: the terrain underneath keeps the collision.
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)

world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
actor = None
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if isinstance(a, unreal.StaticMeshActor) and a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name() == "SM_FN_Oy3_Pads":
        actor = a
if not actor:
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    actor.set_actor_label("FN_Pads")
actor.static_mesh_component.set_static_mesh(mesh)
actor.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
actor.static_mesh_component.set_editor_property("cast_shadow", False)
unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.log("FNPads: DONE tris=%d" % mesh.get_num_triangles(0))
