"""The Last Transmission: import the Meshy transmitter (GLB with PBR textures) into /Game/FallNight/Radio/Meshy.
Run as a commandlet (editor closed) through a launcher in a path without spaces that sets FN_RADIO_GLB:
UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<launcher> -unattended -nosplash -nullrhi
"""
import os
import unreal

GLB = os.environ["FN_RADIO_GLB"]
DEST = "/Game/FallNight/Radio/Meshy"

t = unreal.AssetImportTask()
t.set_editor_property("filename", GLB)
t.set_editor_property("destination_path", DEST)
t.set_editor_property("destination_name", "SM_FN_Radio_Meshy")
t.set_editor_property("automated", True)
t.set_editor_property("save", True)
t.set_editor_property("replace_existing", True)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
paths = list(t.get_editor_property("imported_object_paths"))
unreal.log("FNRadioImport meshy: %s" % paths)
for p in paths:
    a = unreal.load_asset(p)
    if isinstance(a, unreal.StaticMesh):
        nanite = a.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", True)
        a.set_editor_property("nanite_settings", nanite)
        body = a.get_editor_property("body_setup")
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        unreal.EditorStaticMeshLibrary.remove_collisions(a)
        unreal.EditorStaticMeshLibrary.add_simple_collisions(a, unreal.ScriptCollisionShapeType.BOX)
        b = a.get_bounding_box()
        unreal.EditorAssetLibrary.save_loaded_asset(a, False)
        unreal.log("FNRadioImport meshy mesh: %s tris=%d bounds=%s..%s" % (p, a.get_num_triangles(0), b.min, b.max))
    # Tag as AI generated (Docs/AI_Assets.md).
    if a:
        unreal.EditorAssetLibrary.set_metadata_tag(a, "AI_Generated", "Meshy 2026-12-17")
        unreal.EditorAssetLibrary.save_loaded_asset(a, False)
unreal.log("FNRadioImport meshy: DONE")
