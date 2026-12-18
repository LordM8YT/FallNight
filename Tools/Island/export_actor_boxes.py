"""Write the 2D bounds of every static mesh actor in L_FN_Sildholmen to FN_BOXES_JSON (for placing new props in free space)."""
import json, os
import unreal

world = unreal.EditorLoadingAndSavingUtils.load_map("/Game/FallNight/Playtest/L_FN_Sildholmen")
out = []
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    sm = a.static_mesh_component.static_mesh
    if not sm:
        continue
    name = sm.get_name()
    if name in ("Plane", "SM_FN_Oy3_Pads", "SM_FN_Sea_Foam") or "Terreng" in name:
        continue
    origin, extent = a.get_actor_bounds(False)
    if extent.x > 20000 or extent.y > 20000:
        continue
    out.append([name, origin.x, origin.y, origin.z, extent.x, extent.y, extent.z])
json.dump(out, open(os.environ["FN_BOXES_JSON"], "w"))
unreal.log("FNBoxes: %d actors" % len(out))
