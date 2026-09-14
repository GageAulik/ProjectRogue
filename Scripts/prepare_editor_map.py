"""Populate the editor map with the sanctuary and its runtime terrain manager."""
import unreal

path='/Game/Maps/ShoresOfStyx'
world=unreal.EditorLoadingAndSavingUtils.load_map(path)
assert world, 'The Shores of Styx map must exist first.'
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
arena_class=unreal.load_class(None,'/Script/ProjectRogue.RogueArena')
assert arena_class, 'Build ProjectRogueEditor before preparing the map.'
existing=[actor for actor in actors.get_all_level_actors() if actor.get_class()==arena_class]
if existing:
    arena=existing[0]
else:
    arena=actors.spawn_actor_from_class(arena_class,unreal.Vector(0,0,0))
arena.set_actor_label('Sanctuary and endless Shores of Styx')
arena.build_arena()
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(unreal.Vector(0,1000,1700),unreal.Rotator(-60,-90,0))
assert unreal.EditorLoadingAndSavingUtils.save_map(world,path)
unreal.log('PROJECTROGUE_EDITOR_MAP_READY')
