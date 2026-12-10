import unreal


MAP_PATH = "/Game/Maps/L_Playtest_20"
GAME_MODE_PATH = "/Script/FallNight.FNPlaytestGameMode"


def spawn_cube(mesh, label, location, scale, rotation=None):
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor,
        location,
        rotation or unreal.Rotator(),
    )
    if not actor:
        raise RuntimeError("Could not create map geometry: " + label)

    actor.set_actor_label(label)
    actor.set_actor_scale3d(scale)
    actor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(mesh)
    return actor


def create_playtest_map():
    world = unreal.EditorLevelLibrary.new_level(MAP_PATH)
    if not world:
        raise RuntimeError("Could not create the playtest map.")

    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    if not cube:
        raise RuntimeError("Could not load Unreal's basic cube mesh.")

    spawn_cube(cube, "Arena floor - 180m x 140m", unreal.Vector(0, 0, -100), unreal.Vector(180, 140, 1))

    wall_specs = [
        ("North boundary", unreal.Vector(0, 13900, 300), unreal.Vector(180, 1, 7)),
        ("South boundary", unreal.Vector(0, -13900, 300), unreal.Vector(180, 1, 7)),
        ("East boundary", unreal.Vector(17900, 0, 300), unreal.Vector(1, 140, 7)),
        ("West boundary", unreal.Vector(-17900, 0, 300), unreal.Vector(1, 140, 7)),
    ]
    for label, location, scale in wall_specs:
        spawn_cube(cube, label, location, scale)

    cover_specs = [
        ("Cover - west", unreal.Vector(-3800, 0, 40), unreal.Vector(5, 2, 1.8)),
        ("Cover - east", unreal.Vector(3800, 0, 40), unreal.Vector(5, 2, 1.8)),
        ("Cover - north", unreal.Vector(0, 4200, 40), unreal.Vector(2, 5, 1.8)),
        ("Cover - south", unreal.Vector(0, -4200, 40), unreal.Vector(2, 5, 1.8)),
        ("High cover - northwest", unreal.Vector(-6300, 4700, 130), unreal.Vector(3, 3, 3.6)),
        ("High cover - northeast", unreal.Vector(6300, 4700, 130), unreal.Vector(3, 3, 3.6)),
        ("High cover - southwest", unreal.Vector(-6300, -4700, 130), unreal.Vector(3, 3, 3.6)),
        ("High cover - southeast", unreal.Vector(6300, -4700, 130), unreal.Vector(3, 3, 3.6)),
    ]
    for label, location, scale in cover_specs:
        spawn_cube(cube, label, location, scale)

    for index in range(20):
        column = index % 5
        row = index // 5
        location = unreal.Vector((column - 2) * 950, (row - 1.5) * 950, 60)
        start = unreal.EditorLevelLibrary.spawn_actor_from_class(
            unreal.PlayerStart,
            location,
            unreal.Rotator(0, (index * 47) % 360, 0),
        )
        if not start:
            raise RuntimeError("Could not create player start " + str(index + 1))
        start.set_actor_label("Playtest spawn %02d" % (index + 1))

    light = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0, 0, 800),
        unreal.Rotator(-42, -35, 0),
    )
    if not light:
        raise RuntimeError("Could not create the arena's directional light.")
    light.get_component_by_class(unreal.DirectionalLightComponent).set_editor_property("intensity", 35000.0)

    sky = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SkyLight,
        unreal.Vector(0, 0, 500),
        unreal.Rotator(),
    )
    if sky:
        sky_component = sky.get_component_by_class(unreal.SkyLightComponent)
        sky_component.set_editor_property("intensity", 1.2)
        sky_component.recapture_sky()

    settings = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
    settings.set_editor_property("default_game_mode", unreal.load_class(None, GAME_MODE_PATH))

    if not unreal.EditorLevelLibrary.save_current_level():
        raise RuntimeError("Could not save /Game/Maps/L_Playtest_20.")

    unreal.log("Created L_Playtest_20 with 20 player starts and dedicated playtest rules.")


create_playtest_map()
