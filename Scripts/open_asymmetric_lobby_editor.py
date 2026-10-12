"""Open the saved approved scene and pilot its matching orthographic camera."""
from pathlib import Path
import unreal

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/LobbyRestart')
assert world
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
cameras=[a for a in actors.get_all_level_actors() if unreal.Name('AsymmetricOverview') in a.tags]
assert len(cameras)==1
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
level.pilot_level_actor(cameras[0])
level.editor_set_game_view(False)
actors.clear_actor_selection_set()
unreal.log('ASYMMETRIC_EDITOR_OPEN: independent props are under Lobby/Props; approved camera is piloted.')
