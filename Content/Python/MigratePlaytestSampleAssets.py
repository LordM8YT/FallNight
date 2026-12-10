import os

import unreal


PROJECT_NAME = os.path.basename(unreal.Paths.project_dir().rstrip("\\/"))
DESTINATION_CONTENT = r"C:\Users\Patri\Desktop\FallNight UE5\FallNight\Content"

ASSET_PATHS = {
    "GameAnimationSample": [
        "/Game/Blueprints/SandboxCharacter_CMC_ABP",
        "/Game/Blueprints/SandboxCharacter_CMC",
    ],
    "LyraStarterGame": [
        "/Game/UI/Foundation/Fonts/NotoSans",
        "/Game/UI/Foundation/Fonts/Orbitron",
        "/Game/UI/Foundation/Materials/M_UI_AngledBox_Base",
    ],
}


def migrate_assets():
    asset_paths = ASSET_PATHS.get(PROJECT_NAME)
    if not asset_paths:
        raise RuntimeError("Run this script from LyraStarterGame or GameAnimationSample.")

    assets = []
    for asset_path in asset_paths:
        asset = unreal.load_asset(asset_path)
        if not asset:
            raise RuntimeError("Required sample asset was not found: " + asset_path)
        assets.append(asset)

    if PROJECT_NAME == "GameAnimationSample":
        for blueprint_path in (
            "/Game/IsolatedExamples/Locomotor/GM_Locomotor",
            "/Game/IsolatedExamples/Locomotor/PC_Locomotor",
        ):
            blueprint_class = unreal.EditorAssetLibrary.load_blueprint_class(blueprint_path)
            if blueprint_class:
                defaults = unreal.get_default_object(blueprint_class)
                unreal.log(
                    "%s default pawn=%s, controller=%s, mappings=%s"
                    % (
                        blueprint_path,
                        str(getattr(defaults, "default_pawn_class", None)),
                        str(getattr(defaults, "player_controller_class", None)),
                        str([name for name in dir(defaults) if "mapping" in name.lower()]),
                    )
                )

    package_names = [asset.get_outermost().get_name() for asset in assets]
    unreal.AssetToolsHelpers.get_asset_tools().migrate_packages(
        package_names,
        DESTINATION_CONTENT,
    )
    unreal.log("Requested sample asset migration into FallNight: " + str(package_names))


migrate_assets()
