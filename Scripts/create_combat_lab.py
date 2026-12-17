import unreal

MAP_PATH = "/Game/Maps/L_CombatLab"


def existing_actor(name):
    return next(
        (actor for actor in unreal.EditorLevelLibrary.get_all_level_actors()
         if actor.get_actor_label() == name),
        None,
    )


def spawn(name, actor_class, location, rotation=unreal.Rotator()):
    actor = existing_actor(name)
    if actor:
        return actor
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        actor_class, unreal.Vector(*location), rotation
    )
    actor.set_actor_label(name)
    return actor


def cube(name, location, scale, target=False):
    actor = spawn(name, unreal.StaticMeshActor, location)
    actor.static_mesh_component.set_static_mesh(
        unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    )
    actor.set_actor_scale3d(unreal.Vector(*scale))
    if target:
        actor.tags = ["CombatTarget"]
    return actor


def label(text, location):
    actor = spawn(text, unreal.TextRenderActor, location)
    actor.text_render.set_text(text)
    actor.text_render.set_text_render_color(unreal.Color(220, 230, 240, 255))
    actor.text_render.set_world_size(48.0)
    return actor


if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    unreal.EditorLevelLibrary.load_level(MAP_PATH)
else:
    unreal.EditorLevelLibrary.new_level(MAP_PATH)
cube("A_Input_Floor", (0, 0, -50), (24, 18, 0.5))
cube("B_Target", (650, 0, 100), (1.0, 1.0, 2.0), target=True)
cube("C_Wall", (-700, 0, 100), (0.2, 3.0, 2.0))
cube("C_Target_Behind_Wall", (-950, 0, 100), (1.0, 1.0, 2.0), target=True)
label("C - WALL CONTACT", (-1050, -250, 250))
label("A - INPUT", (-400, -650, 20))
label("B - TARGET", (550, -150, 250))
label("RIGHT", (400, 0, 20))
label("LEFT", (-650, 0, 20))
label("DOWN", (0, 450, 20))
label("UP", (0, -650, 20))

spawn("CombatLab_PlayerStart", unreal.PlayerStart, (0, 0, 112))
light = spawn(
    "CombatLab_Sun", unreal.DirectionalLight, (0, 0, 800), unreal.Rotator(-50, -35, 0)
)
light.light_component.set_intensity(5.0)
spawn("CombatLab_SkyAtmosphere", unreal.SkyAtmosphere, (0, 0, 0))
spawn("CombatLab_SkyLight", unreal.SkyLight, (0, 0, 500))

if not unreal.EditorLevelLibrary.save_current_level():
    raise RuntimeError("L_CombatLab was not saved")
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
unreal.log("AMDM: L_CombatLab updated and saved")
