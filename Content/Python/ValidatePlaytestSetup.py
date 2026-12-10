import unreal


MAP_PATH = "/Game/Maps/L_Playtest_20"
REQUIRED_UI_ASSETS = [
    "/Game/UI/Foundation/Fonts/NotoSans",
    "/Game/UI/Foundation/Fonts/Orbitron",
    "/Game/UI/Foundation/Materials/M_UI_AngledBox_Base",
]
IMPORTED_SAMPLE_ASSETS = [
    "/Game/Blueprints/SandboxCharacter_CMC_ABP",
    "/Game/Blueprints/SandboxCharacter_CMC",
    "/Game/Input/IMC_Sandbox",
]
PLAYTEST_INPUT_CONTEXTS = [
    "/Game/UE_Maler/Input/IMC_Default",
    "/Game/UE_Maler/Input/IMC_MouseLook",
]
GASP_SKELETON_PATH = "/Game/Characters/UEFN_Mannequin/Meshes/SK_UEFN_Mannequin.SK_UEFN_Mannequin"


def validate_assets():
    assets = {}
    for asset_path in REQUIRED_UI_ASSETS:
        asset = unreal.load_asset(asset_path)
        if not asset:
            raise RuntimeError("Missing migrated playtest asset: " + asset_path)
        assets[asset_path] = asset
        unreal.log("Verified asset: " + asset.get_path_name())
    return assets


def validate_sample_assets():
    for asset_path in IMPORTED_SAMPLE_ASSETS:
        if not unreal.EditorAssetLibrary.does_asset_exist(asset_path):
            raise RuntimeError("Missing imported sample asset: " + asset_path)
        unreal.log("Verified imported sample asset: " + asset_path)

    animation_blueprint = unreal.load_asset(IMPORTED_SAMPLE_ASSETS[0])
    character_blueprint = unreal.load_asset(IMPORTED_SAMPLE_ASSETS[1])
    mapping_context = unreal.load_asset(IMPORTED_SAMPLE_ASSETS[2])
    if not animation_blueprint or not character_blueprint or not mapping_context:
        raise RuntimeError("Could not load one or more GASP playtest assets.")

    if not unreal.BlueprintEditorLibrary.compile_blueprint(animation_blueprint):
        raise RuntimeError("GASP animation Blueprint did not compile.")
    if not unreal.BlueprintEditorLibrary.compile_blueprint(character_blueprint):
        raise RuntimeError("GASP character Blueprint did not compile.")

    skeleton = animation_blueprint.get_editor_property("target_skeleton")
    if not skeleton or skeleton.get_path_name() != GASP_SKELETON_PATH:
        raise RuntimeError("GASP animation Blueprint targets an unexpected skeleton.")

    mapping_data = mapping_context.get_editor_property("default_key_mappings")
    mappings = mapping_data.get_editor_property("mappings")
    if not mappings:
        raise RuntimeError("GASP input mapping context has no key mappings.")

    unreal.log("Verified GASP skeleton and %d input mappings." % len(mappings))


def validate_playtest_input_contexts():
    for asset_path in PLAYTEST_INPUT_CONTEXTS:
        mapping_context = unreal.load_asset(asset_path)
        if not mapping_context:
            raise RuntimeError("Missing playtest input context: " + asset_path)

        mapping_data = mapping_context.get_editor_property("default_key_mappings")
        mappings = mapping_data.get_editor_property("mappings")
        if not mappings:
            raise RuntimeError("Playtest input context has no key mappings: " + asset_path)

        unreal.log("Verified playtest input context: %s (%d mappings)." % (asset_path, len(mappings)))


def validate_map():
    if not unreal.EditorLoadingAndSavingUtils.load_map(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)

    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = editor.get_editor_world()
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    starts = [actor for actor in actors if actor.get_class().get_name() == "PlayerStart"]

    if len(starts) != 20:
        raise RuntimeError("Expected 20 player starts, found %d." % len(starts))

    game_mode = world.get_world_settings().get_editor_property("default_game_mode")
    if not game_mode or game_mode.get_name() != "FNPlaytestGameMode":
        raise RuntimeError("The playtest map is not using FNPlaytestGameMode.")

    unreal.log("Verified playtest map: %s (%d player starts)." % (MAP_PATH, len(starts)))


assets = validate_assets()
validate_sample_assets()
validate_playtest_input_contexts()
validate_map()
