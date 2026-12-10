import unreal


ANIMATION_BLUEPRINT_PATHS = [
    "/Game/FallNight/Characters/Anims/ABP_Rifle_FN",
]


for asset_path in ANIMATION_BLUEPRINT_PATHS:
    blueprint = unreal.load_asset(asset_path)
    if not blueprint:
        raise RuntimeError("Could not load playtest animation Blueprint: " + asset_path)

    if not unreal.FNPlaytestEditorLibrary.refresh_and_compile_anim_blueprint(blueprint):
        raise RuntimeError("Playtest animation Blueprint did not compile: " + asset_path)

    if not unreal.EditorAssetLibrary.save_loaded_asset(blueprint, only_if_is_dirty=False):
        raise RuntimeError("Could not save playtest animation Blueprint: " + asset_path)

    unreal.log("Recompiled and saved playtest animation Blueprint: " + asset_path)
