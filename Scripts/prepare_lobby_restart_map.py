"""Create or refresh the independently authored LobbyRestart startup level.

Run in one serialized Unreal Python commandlet after building ProjectRogueEditor
and importing the new lobby art. The first run creates a genuinely blank map;
the old ShoresOfStyx level is never copied, renamed, loaded or saved here.

The existing native GameMode keeps ownership of launch, profiles and run state.
Its Arena rebuilds only its own components when moving between this lobby and
the existing streamed expeditions, avoiding a world-travel reset of run state.
"""
from pathlib import Path
import hashlib
import json
import unreal


ROOT = Path(unreal.Paths.project_dir()).resolve()
MAP_PATH = "/Game/Maps/LobbyRestart"
OLD_MAP_FILE = ROOT / "Content/Maps/ShoresOfStyx.umap"
REPORT_FILE = ROOT / "Saved/LobbyRestartMapReport.json"


def file_digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None


old_map_hash = file_digest(OLD_MAP_FILE)
arena_class = unreal.load_class(None, "/Script/ProjectRogue.RogueArena")
game_mode_class = unreal.load_class(None, "/Script/ProjectRogue.RogueGameMode")
assert arena_class and game_mode_class, "Build ProjectRogueEditor before preparing the lobby level."

approved_rebuild = '-RogueApprovedConceptRebuild' in unreal.SystemLibrary.get_command_line()
created_from_blank = approved_rebuild or not unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH)
if created_from_blank:
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
else:
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP_PATH)
assert world, "Could not create or load the separate LobbyRestart map."

world.get_world_settings().set_editor_property("default_game_mode", game_mode_class)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
existing_arenas = [actor for actor in actors.get_all_level_actors() if actor.get_class() == arena_class]
assert len(existing_arenas) <= 1, "The lobby level must own exactly one native terrain manager."
arena = existing_arenas[0] if existing_arenas else actors.spawn_actor_from_class(arena_class, unreal.Vector(0, 0, 0))
assert arena, "Could not create the fresh lobby terrain owner."
arena.set_actor_label("LobbyRestart - authored lobby and existing expedition lifecycle")
arena.set_actor_location(unreal.Vector(0, 0, 0), False, False)
arena.build_arena()
assert unreal.Name("LobbyDimensionalNativeActive") in arena.tags, (
    "Refusing to save lobby scaffold placeholders. Run with -AllowCommandletRendering "
    "and a rendering RHI so the native artwork can finish loading."
)

starts = [actor for actor in actors.get_all_level_actors() if isinstance(actor, unreal.PlayerStart)]
assert len(starts) <= 1, "The fresh lobby level must not contain duplicate player starts."
start = starts[0] if starts else actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 0))
assert start, "Could not create the lobby player start."
start.set_actor_label("LobbyRestart arrival - runtime uses shared authored layout")
# GameMode places the selected existing hero at RogueLobbyLayout::Arrival before
# lobby input is enabled. This marker never changes a saved character identity.
start.set_actor_location(unreal.Vector(0, 0, 0), False, False)

# Editor framing only; runtime camera width, aspect and player tracking are
# independently applied by the lobby presentation helper on the existing hero.
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(
    unreal.Vector(-1800, 1800, 3000), unreal.Rotator(-50, -45, 0)
)
assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH), "The fresh lobby level could not be saved."
assert unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH), "The saved lobby asset is missing."
assert file_digest(OLD_MAP_FILE) == old_map_hash, "The old ShoresOfStyx map must remain unchanged."

report = {
    "map": MAP_PATH,
    "created_from_blank": created_from_blank,
    "approved_concept_rebuild": approved_rebuild,
    "source_map_copied": False,
    "old_map_unchanged": True,
    "old_map_sha256": old_map_hash,
    "game_mode": "/Script/ProjectRogue.RogueGameMode",
    "native_arena_count": 1,
    "native_artwork_active_before_save": True,
    "player_start_count": 1,
    "authored_mesh_component_count": len(arena.get_components_by_class(unreal.StaticMeshComponent)),
    "runtime_transition": "Existing guarded GameMode switches owned Arena geometry; no world travel or save migration.",
}
REPORT_FILE.parent.mkdir(parents=True, exist_ok=True)
REPORT_FILE.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
unreal.log("PROJECTROGUE_LOBBY_RESTART_MAP_READY " + json.dumps(report))
