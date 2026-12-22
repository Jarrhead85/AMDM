import unreal

MAP_PATH = "/Game/Maps/L_CombatLab"

# Weapon trace channel (DefaultEngine.ini: AMDM_Combat). Everything blocks it unless listed here.
COMBAT_CHANNEL = unreal.CollisionChannel.ECC_AMDM_COMBAT
DECOR_PROFILE = "AMDM_Decor"
LIGHT_FURNITURE_TAG = "AMDM.Hardness.Light"


def existing_actor(name):
    return next(
        (actor for actor in unreal.EditorLevelLibrary.get_all_level_actors()
         if actor.get_actor_label() == name),
        None,
    )


def spawn(name, actor_class, location, rotation=unreal.Rotator()):
    """Return the level actor with this label, creating it on first use.

    Declared placement is re-applied on every run, so the map converges to this file."""
    actor = existing_actor(name)
    if not actor:
        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
            actor_class, unreal.Vector(*location), rotation
        )
        actor.set_actor_label(name)
        return actor
    actor.set_actor_location(unreal.Vector(*location), False, False)
    actor.set_actor_rotation(rotation, False)
    return actor


def cube(name, location, scale, target=False, tags=(), ignore_combat=False):
    """Solid greybox block. `ignore_combat` keeps small decoration out of the weapon channel."""
    actor = spawn(name, unreal.StaticMeshActor, location)
    actor.static_mesh_component.set_static_mesh(
        unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    )
    actor.set_actor_scale3d(unreal.Vector(*scale))
    actor.tags = list(tags) + (["CombatTarget"] if target else [])
    if ignore_combat:
        # Per-channel responses do not survive save/load in the commandlet, so small
        # decoration gets a named collision profile (DefaultEngine.ini: AMDM_Decor).
        actor.static_mesh_component.set_collision_profile_name(DECOR_PROFILE)
    return actor


def label(text, location, rotation=unreal.Rotator()):
    actor = spawn(text, unreal.TextRenderActor, location, rotation)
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
# Sector C, world contacts. A horizontal swing carries the blade at roughly 175..225 units, so
# the 100-unit table is reached only by a down swing; the doorway, screen and decor are 200+.
# Doorway: two wall pieces leave a 120-unit gap; decor hanging in the gap ignores the channel.
cube("C_Doorway_Wall_A", (300, -560, 100), (0.2, 1.0, 2.0))
cube("C_Doorway_Wall_B", (300, -340, 100), (0.2, 1.0, 2.0))
cube("C_Doorway_Target", (390, -450, 100), (1.0, 1.0, 2.0), target=True)
cube("C_Decor", (300, -450, 195), (0.3, 0.3, 0.4), ignore_combat=True)
# Table (untagged = solid) stops the swing; the target behind it stays unreachable.
cube("C_Table", (-200, -450, 50), (0.6, 1.2, 1.0))
cube("C_Table_Target", (-280, -450, 100), (1.0, 1.0, 2.0), target=True)
# Light screen: contact is recorded, the swing goes on to the target behind it.
cube("C_Screen_Light", (-350, -450, 100), (0.1, 1.0, 2.0), tags=[LIGHT_FURNITURE_TAG])
cube("C_Light_Target", (-430, -450, 100), (1.0, 1.0, 2.0), target=True)
label("C - WALL CONTACT", (-1050, -250, 250))
label("A - INPUT", (-400, -650, 20))
label("B - TARGET", (550, -150, 250))
label("RIGHT", (400, 0, 20))
label("LEFT", (-650, 0, 20))
label("DOWN", (0, 450, 20))
label("UP", (0, -650, 20))
# Sector C labels face the arena centre (+Y) to stay readable on approach.
FACING_CENTRE = unreal.Rotator(0, 90, 0)
label("C - DOORWAY + DECOR", (390, -450, 290), FACING_CENTRE)
label("C - TABLE (DOWN SWING)", (-200, -450, 160), FACING_CENTRE)
label("C - LIGHT SCREEN", (-350, -450, 290), FACING_CENTRE)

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
