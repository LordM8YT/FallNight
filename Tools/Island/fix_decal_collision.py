"""The pad and foam meshes are purely visual. Their auto-generated simple collision was one big box around the whole
island (the pads span the harbour, the tank farm and the mast), which trapped players in the town (FNStairTest
2026-12-18: 51 of 54 flights stuck). Remove all collision from both meshes and their actors. Commandlet."""
import unreal

MAP = "/Game/FallNight/Playtest/L_FN_Sildholmen"
for path in ("/Game/FallNight/Playtest/Island3d/SM_FN_Oy3_Pads", "/Game/FallNight/Sea/SM_FN_Sea_Foam"):
    m = unreal.load_asset(path)
    unreal.EditorStaticMeshLibrary.remove_collisions(m)
    body = m.get_editor_property("body_setup")
    if body:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
    unreal.EditorAssetLibrary.save_loaded_asset(m, False)
    unreal.log("FNDecalFix: %s simple shapes now %d" % (path, unreal.EditorStaticMeshLibrary.get_simple_collision_count(m)))
world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if isinstance(a, unreal.StaticMeshActor):
        sm = a.static_mesh_component.static_mesh
        if sm and sm.get_name() in ("SM_FN_Oy3_Pads", "SM_FN_Sea_Foam"):
            a.static_mesh_component.set_collision_profile_name("NoCollision")
            a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            unreal.log("FNDecalFix: actor %s no collision" % a.get_actor_label())
unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.log("FNDecalFix: DONE")
