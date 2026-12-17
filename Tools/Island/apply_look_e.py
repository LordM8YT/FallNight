"""Bake lighting look E (afternoon, chosen by Patrick 2026-12-17) into L_FN_Sildholmen. Commandlet, editor closed.
Same values as `FNLook 4 0.002 7 0.3 0 -24 4600` in the game.
"""
import unreal

MAP = "/Game/FallNight/Playtest/L_FN_Sildholmen"
world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if isinstance(a, unreal.DirectionalLight):
        r = a.get_actor_rotation()
        a.set_actor_rotation(unreal.Rotator(roll=r.roll, pitch=-24.0, yaw=r.yaw), False)
        c = a.light_component
        c.set_editor_property("intensity", 7.0)
        c.set_editor_property("light_color", unreal.Color(255, 255, 255, 255))
        c.set_editor_property("use_temperature", True)
        c.set_editor_property("temperature", 4600.0)
        unreal.log("FNLookE: sun %s" % a.get_actor_rotation())
    elif isinstance(a, unreal.SkyLight):
        c = a.light_component
        c.set_editor_property("intensity", 4.0)
        unreal.log("FNLookE: sky")
    elif isinstance(a, unreal.ExponentialHeightFog):
        c = a.component
        c.set_editor_property("fog_density", 0.002)
        unreal.log("FNLookE: fog")
    elif isinstance(a, unreal.PostProcessVolume):
        s = a.settings
        s.set_editor_property("override_auto_exposure_bias", True)
        s.set_editor_property("auto_exposure_bias", 0.3)
        a.set_editor_property("settings", s)
        unreal.log("FNLookE: pp")
unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.log("FNLookE: DONE")
