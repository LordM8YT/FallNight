import unreal


HELPER_PATH = "/Game/Blueprints/Data/BFL_HelpfulFunctions"
ANIMATION_BLUEPRINT_PATH = "/Game/Blueprints/SandboxCharacter_CMC_ABP"
BROKEN_DEBUG_FUNCTIONS = [
    "DrawDebugAngleThresholds",
    "DrawDebugArrowWithCircle",
    "DrawDebugString",
    "DebugDraw_BoolStates",
    "DebugDraw_StringArray",
    "DebugDraw_MultiLineGraph",
    "MakeVisualLoggerDebugDrawer",
    "AddToFloatHistoryArray",
]


def load_blueprint(asset_path):
    blueprint = unreal.load_asset(asset_path)
    if not blueprint:
        raise RuntimeError("Could not load sample Blueprint: " + asset_path)
    return blueprint


def compile_and_save(blueprint, asset_path):
    unreal.BlueprintEditorLibrary.upgrade_operator_nodes(blueprint)
    if not unreal.BlueprintEditorLibrary.compile_blueprint(blueprint):
        raise RuntimeError("Sample Blueprint did not compile: " + asset_path)
    if not unreal.EditorAssetLibrary.save_loaded_asset(blueprint, only_if_is_dirty=False):
        raise RuntimeError("Could not save repaired sample Blueprint: " + asset_path)
    unreal.log("Repaired and saved sample Blueprint: " + asset_path)


helper_blueprint = load_blueprint(HELPER_PATH)
compile_and_save(helper_blueprint, HELPER_PATH)

animation_blueprint = load_blueprint(ANIMATION_BLUEPRINT_PATH)
if not unreal.FNPlaytestEditorLibrary.remove_function_calls_and_compile(
    animation_blueprint, BROKEN_DEBUG_FUNCTIONS
):
    raise RuntimeError("Sample Blueprint did not compile: " + ANIMATION_BLUEPRINT_PATH)
if not unreal.EditorAssetLibrary.save_loaded_asset(animation_blueprint, only_if_is_dirty=False):
    raise RuntimeError("Could not save repaired sample Blueprint: " + ANIMATION_BLUEPRINT_PATH)
unreal.log("Repaired and saved sample Blueprint: " + ANIMATION_BLUEPRINT_PATH)
