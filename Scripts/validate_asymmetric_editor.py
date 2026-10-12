"""Fresh-editor verification of saved v6 actors and transform persistence.

First run validates the canonical map and saves a moved/scaled mirror in a
developer-only test map. Run again with -RogueVerifySavedPlacement to reopen
that map in a fresh editor process and verify the saved adjustment survived.
"""
from pathlib import Path
import hashlib
import json
import math
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
OUT = ROOT / 'Saved/Validation/AsymmetricV6-20261011'
ART = ROOT / 'ArtSource/LobbyRestart/Asymmetric-Layers-20261010'
DATA = json.loads((ART/'Layout-v6.json').read_text())
MAP = '/Game/Maps/LobbyRestart'
TEST_MAP = '/Game/Developers/Validation/AsymmetricV6PlacementCheck02'
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
cls = unreal.load_class(None,'/Script/ProjectRogue.RogueLobbyProp')
assert cls

def snapshot(actor):
    p=actor.get_actor_location();r=actor.get_actor_rotation();s=actor.get_actor_scale3d()
    return dict(location=[p.x,p.y,p.z],rotation=[r.pitch,r.yaw,r.roll],scale=[s.x,s.y,s.z])

def close(a,b):
    return all(abs(x-y)<0.001 for x,y in zip(a,b))

def verify_transform(actor,expected):
    actual=snapshot(actor)
    assert all(close(actual[key],expected[key]) for key in expected),(actual,expected)

def placed():
    return {str(a.get_editor_property('layer_id')):a for a in actors.get_all_level_actors() if a.get_class()==cls}

def native_world(point):
    x=(point[0]-482)*3;y=(point[1]-334)*3/math.sin(math.radians(50))
    return [(x-y)*math.sqrt(.5),(x+y)*math.sqrt(.5),0]

canonical = ROOT/'Content/Maps/LobbyRestart.umap'
original_hash=hashlib.sha256(canonical.read_bytes()).hexdigest()
reopen='-RogueVerifySavedPlacement' in unreal.SystemLibrary.get_command_line()
if reopen:
    expected=json.loads((OUT/'Placement-Persistence-Expected.json').read_text())
    assert unreal.EditorLoadingAndSavingUtils.load_map(TEST_MAP)
    props=placed()
    verify_transform(props['Quest'],expected['Quest'])
    props['Quest'].refresh_art()
    verify_transform(props['Quest'],expected['Quest'])
    verify_transform(props['Hearth'],expected['Hearth'])
    verify_transform(props['Flame'],expected['Flame'])
    assert props['Flame'].get_attach_parent_actor()==props['Hearth']
    assert original_hash==expected['canonical_map_sha256']
    report=dict(passed=True,fresh_process_reopen=True,construction_preserved_transform=True,
        parent_child_saved=True,canonical_map_unchanged=True,test_map=TEST_MAP)
    (OUT/'Placement-Persistence-Verified.json').write_text(json.dumps(report,indent=2))
    unreal.log('ASYMMETRIC_SAVED_TRANSFORMS_VERIFIED '+json.dumps(report))
else:
    assert unreal.EditorLoadingAndSavingUtils.load_map(MAP)
    props=placed()
    expected_ids={'Background','Portal','Quest','Canopy','Library','Rack','Forge','Chest','Hearth','Flame','GoldenLight','PlayerReference'}
    assert set(props)==expected_ids,set(props)
    rows=[r for r in DATA['layers'] if not r.get('source_material')]
    rows += [dict(next(r for r in DATA['layers'] if r['id']=='GoldenRay'),id='GoldenLight')]
    rows += [dict(DATA['character'],id='PlayerReference'),dict(id='Background',foot=[448,252],size=[896,504],pivot=[.5,.5])]
    measurements=[]
    for row in rows:
        actor=props[row['id']]
        assert close(snapshot(actor)['location'],native_world(row['foot'])),row['id']
        size=actor.get_editor_property('native_size');pivot=actor.get_editor_property('pivot')
        assert close([size.x,size.y],row['size']) and close([pivot.x,pivot.y],row['pivot']),row['id']
        body=actor.get_editor_property('body')
        assert body.get_material(0), 'Freshly reopened material missing: '+row['id']
        before=snapshot(actor);actor.refresh_art();verify_transform(actor,before)
        measurements.append(dict(id=row['id'],transform=before,native_size=row['size'],pivot=row['pivot']))
    assert props['PlayerReference'].get_editor_property('is_editor_only_actor')
    assert props['Flame'].get_attach_parent_actor()==props['Hearth']
    assert sum(bool(a.get_editor_property('interaction_owner')) for a in props.values())==9
    report=dict(passed=True,map=MAP,placed_prop_actors=12,service_owners=9,
        all_native_sizes_pivots_and_foot_anchors_match_v6=True,measurements=measurements)
    (OUT/'Saved-Scene-Verified.json').write_text(json.dumps(report,indent=2))
    assert unreal.EditorAssetLibrary.duplicate_asset(MAP,TEST_MAP)
    assert unreal.EditorLoadingAndSavingUtils.load_map(TEST_MAP)
    props=placed()
    mirror=props['Quest'];p=mirror.get_actor_location()
    mirror.set_actor_location(p+unreal.Vector(17,23,0),False,False)
    mirror.set_actor_scale3d(unreal.Vector(1.1,1.1,1.1))
    expected_mirror=snapshot(mirror)
    mirror.refresh_art();verify_transform(mirror,expected_mirror)
    hearth=props['Hearth'];hearth.set_actor_location(hearth.get_actor_location()+unreal.Vector(-13,9,0),False,False)
    expected={key:snapshot(props[key]) for key in ['Quest','Hearth','Flame']}
    expected['canonical_map_sha256']=original_hash
    assert unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    assert hashlib.sha256(canonical.read_bytes()).hexdigest()==original_hash
    (OUT/'Placement-Persistence-Expected.json').write_text(json.dumps(expected,indent=2))
    unreal.log('ASYMMETRIC_SCENE_VERIFIED '+json.dumps(report))
