"""Import the approved v6 artwork unchanged and assemble saved, movable actors.

Run after building ProjectRogueEditor, in one Unreal Python commandlet with
-AllowCommandletRendering. Later runs preserve all existing actor transforms.
The previous LobbyRestart map is backed up before its first replacement.
"""
from pathlib import Path
import datetime
import hashlib
import json
import math
import shutil
import sys
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
sys.path.insert(0, str(ROOT / 'Scripts'))
from import_lobby_pixel_background import (
    BACKGROUND_GRID, approved_background_source, configure_background_material)

ART = ROOT / 'ArtSource/LobbyRestart/Asymmetric-Layers-20261010'
DATA = json.loads((ART / 'Layout-v6.json').read_text())
DEST = '/Game/Art/LobbyRestart/AsymmetricV6'
MAP = '/Game/Maps/LobbyRestart'
OUT = ROOT / 'Saved/Validation/AsymmetricV6-20261011'
OUT.mkdir(parents=True, exist_ok=True)
STAMP = datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S%f')
BACKUP = OUT / ('BeforeImport-' + STAMP)
BACKUP.mkdir()

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

assert DATA['revision'].startswith('v6:')
# Layout-v6 and its original PNG hashes remain historical registration evidence.
assert sha(ART / DATA['background']) == DATA['background_sha256']
assert tuple(DATA['canvas']) == BACKGROUND_GRID
background_source = approved_background_source(ROOT)
for layer in DATA['layers']:
    assert sha(ART / layer['file']) == layer['source_sha256'], layer['id']
protected = [ROOT / 'Content/Maps/ShoresOfStyx.umap']
protected += list((ROOT / 'Content/Art/Characters').rglob('*.uasset'))
protected += list((ROOT / 'Content/Art/MainMenu').rglob('*.uasset'))
protected += list((ROOT / 'Content/Art/SanctuaryUpgrades').glob('*Golden*.uasset'))
before = {str(p): sha(p) for p in protected if p.is_file()}
old_map = ROOT / 'Content/Maps/LobbyRestart.umap'
if old_map.exists():
    shutil.copy2(old_map, BACKUP / old_map.name)
old_art = ROOT / 'Content/Art/LobbyRestart/AsymmetricV6'
if old_art.exists():
    shutil.copytree(old_art, BACKUP / 'AsymmetricV6')

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
unreal.EditorAssetLibrary.make_directory(DEST)
prop_class = unreal.load_class(None, '/Script/ProjectRogue.RogueLobbyProp')
arena_class = unreal.load_class(None, '/Script/ProjectRogue.RogueArena')
mode_class = unreal.load_class(None, '/Script/ProjectRogue.RogueGameMode')
assert prop_class and arena_class and mode_class, 'Build the editor target first.'

def import_texture(key, filename):
    task = unreal.AssetImportTask()
    for name, value in dict(filename=str(ART / filename), destination_path=DEST,
        destination_name='T_' + key, automated=True, replace_existing=True,
        save=True).items():
        task.set_editor_property(name, value)
    asset_tools.import_asset_tasks([task])
    texture = unreal.load_asset(DEST + '/T_' + key)
    assert texture
    for name, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, srgb=True,
        never_stream=True, address_x=unreal.TextureAddress.TA_CLAMP,
        address_y=unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(name, value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    return texture

textures = {'Background': import_texture('Background', background_source)}
for row in DATA['layers']:
    if not row.get('source_material'):
        textures[row['id']] = import_texture(row['id'], row['file'])
textures['PlayerReference'] = import_texture('PlayerReference', DATA['character']['file'])

def param(material, cls, name, value):
    node = lib.create_material_expression(material, cls)
    node.set_editor_property('parameter_name', name)
    node.set_editor_property('default_value', value)
    return node

def base_material(name, translucent):
    path = DEST + '/' + name
    material = unreal.load_asset(path) or asset_tools.create_asset(
        name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(material)
    for key, value in dict(shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
        two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT if translucent
        else unreal.BlendMode.BLEND_OPAQUE, disable_depth_test=False).items():
        material.set_editor_property(key, value)
    uv = lib.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate)
    crop = param(material, unreal.MaterialExpressionVectorParameter, 'Crop', unreal.LinearColor(0,0,1,1))
    grid = param(material, unreal.MaterialExpressionVectorParameter, 'NativeGrid', unreal.LinearColor(1,1,0,0))
    flip = param(material, unreal.MaterialExpressionScalarParameter, 'FlipX', 0.0)
    quantize = param(material, unreal.MaterialExpressionScalarParameter, 'Quantize', 1.0)
    custom = lib.create_material_expression(material, unreal.MaterialExpressionCustom)
    inputs = []
    for pin_name in ['UV', 'Crop', 'Grid', 'Flip', 'Quantize']:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', pin_name)
        inputs.append(pin)
    custom.set_editor_property('inputs', inputs)
    custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    custom.set_editor_property('code', '''
float2 p = saturate(UV);
float2 g = max(Grid.xy,float2(1,1));
p = lerp(p,(min(floor(p*g),g-1)+.5)/g,saturate(Quantize));
p.x = lerp(p.x,1-p.x,saturate(Flip));
return Crop.xy + p*Crop.zw;
''')
    for source, output, pin in [(uv,'','UV'), (crop,'RGBA','Crop'), (grid,'','Grid'),
                                (flip,'','Flip'), (quantize,'','Quantize')]:
        assert lib.connect_material_expressions(source, output, custom, pin)
    sample = lib.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D)
    sample.set_editor_property('parameter_name', 'AtlasTexture')
    sample.set_editor_property('texture', textures['Background'])
    assert lib.connect_material_expressions(custom, '', sample, 'UVs')
    assert lib.connect_material_property(sample, 'RGB', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if translucent:
        assert lib.connect_material_property(sample, 'A', unreal.MaterialProperty.MP_OPACITY)
    lib.layout_material_expressions(material)
    lib.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    return material

opaque = base_material('M_AsymmetricBackground', False)
sprite = base_material('M_AsymmetricProp', True)
inventory = {row['name']: row for row in json.loads((ART / 'Asset-Inventory.json').read_text())}

def instance(key, filename, bbox, size, flip=False, background=False):
    name = 'MI_' + key
    material = unreal.load_asset(DEST + '/' + name) or asset_tools.create_asset(
        name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(material, opaque if background else sprite)
    lib.set_material_instance_texture_parameter_value(material, 'AtlasTexture', textures[key])
    canvas = inventory[filename]['canvas'] if filename in inventory else [1024,1024]
    # Hero atlas is measured from the actual imported texture, not a guessed canvas.
    if key == 'PlayerReference':
        canvas = [textures[key].blueprint_get_size_x(), textures[key].blueprint_get_size_y()]
    crop = [bbox[0]/canvas[0], bbox[1]/canvas[1], bbox[2]/canvas[0], bbox[3]/canvas[1]]
    lib.set_material_instance_vector_parameter_value(material, 'Crop', unreal.LinearColor(*crop))
    lib.set_material_instance_vector_parameter_value(material, 'NativeGrid', unreal.LinearColor(round(size[0]),round(size[1]),0,0))
    lib.set_material_instance_scalar_parameter_value(material, 'FlipX', float(flip))
    lib.set_material_instance_scalar_parameter_value(material, 'Quantize', 1.0)
    if background:
        configure_background_material(unreal, material, textures[key])
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    return material

materials = {}
bg_canvas = inventory[DATA['background']]['canvas']
materials['Background'] = instance('Background', DATA['background'], [0,0,*bg_canvas], DATA['canvas'], background=True)
for row in DATA['layers']:
    if row['id'] in textures:
        materials[row['id']] = instance(row['id'],row['file'],row['bbox'],row['size'],row.get('flip_x',False))
char = DATA['character']
materials['PlayerReference'] = instance('PlayerReference',char['file'],char['crop'],char['size'])

world = unreal.EditorLoadingAndSavingUtils.load_map(MAP) if unreal.EditorAssetLibrary.does_asset_exist(MAP) else None
current_props = [a for a in actors.get_all_level_actors() if a.get_class() == prop_class] if world else []
first_assembly = not current_props
if first_assembly:
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
assert world
world.get_world_settings().set_editor_property('default_game_mode', mode_class)
existing = {str(a.get_editor_property('layer_id')): a for a in current_props}
records = []
origin = [482,334]

def native_world(point):
    right = (point[0]-origin[0])*3
    down = (point[1]-origin[1])*3/math.sin(math.radians(50))
    return unreal.Vector((right-down)*math.sqrt(.5),(right+down)*math.sqrt(.5),0)

registration = json.loads((ART / 'Editor-Registration.json').read_text())
stations = {r['id']: r for r in registration['stations']}

def vec(value):
    return [value.x, value.y, value.z]

def place(key, label, row, service='', background=False, golden=False, editor_only=False):
    actor = existing.get(key)
    created = actor is None
    if created:
        actor = actors.spawn_actor_from_class(prop_class, native_world(row['foot']))
        actor.set_actor_label(label)
        actor.set_editor_property('layer_id', unreal.Name(key))
        actor.set_folder_path(unreal.Name('Lobby/Reference' if editor_only or background else 'Lobby/Props'))
        actor.set_editor_property('native_size', unreal.Vector2D(*row['size']))
        actor.set_editor_property('pivot', unreal.Vector2D(*row['pivot']))
        actor.set_editor_property('service_id', unreal.Name(service))
        actor.set_editor_property('background', background)
        actor.set_editor_property('golden_light', golden)
        actor.set_editor_property('interaction_owner', bool(service))
        if service:
            station = stations[service]
            approach = native_world(station['native_approach'])
            foot = native_world(row['foot'])
            actor.set_editor_property('interaction_offset', approach-foot)
            actor.set_editor_property('blocker_radius', station.get('blocker_radius', 0.0))
            polygons = []
            for contact in station.get('contact_polygons', []):
                polygon = unreal.RogueLobbyContactPolygon()
                polygon.set_editor_property('points', [unreal.Vector2D(*p) for p in contact['points']])
                polygons.append(polygon)
            actor.set_editor_property('contact_polygons', polygons)
        if editor_only:
            actor.set_editor_property('is_editor_only_actor', True)
        actor.tags = [unreal.Name('LobbyAuthoredProp'), unreal.Name('AsymmetricLobbyV6'), unreal.Name('LobbyLayer_' + key)]
    if key in materials:
        actor.set_editor_property('material', materials[key])
    actor.refresh_art()
    records.append(dict(id=key, created=created, label=actor.get_actor_label(),
        location=vec(actor.get_actor_location()), scale=vec(actor.get_actor_scale3d()),
        native_size=list(row['size']), pivot=list(row['pivot']), service_id=service))
    existing[key] = actor
    return actor

place('Background','Lobby - approved room background',dict(foot=[448,252],size=DATA['canvas'],pivot=[.5,.5]),background=True)
for row in DATA['layers']:
    if row.get('source_material'):
        continue
    place(row['id'], 'Lobby - ' + row['name'], row, '' if row['id']=='Flame' else row['service_id'])
gold = next(row for row in DATA['layers'] if row['id']=='GoldenRay')
place('GoldenLight','Lobby - Golden Light difficulty',gold,'DifficultyLight',golden=True)
place('PlayerReference','Reference - player scale (editor only)',char,editor_only=True)
if first_assembly:
    existing['Flame'].attach_to_actor(existing['Hearth'],unreal.Name('None'),
        unreal.AttachmentRule.KEEP_WORLD,unreal.AttachmentRule.KEEP_WORLD,
        unreal.AttachmentRule.KEEP_WORLD,False)

all_actors = actors.get_all_level_actors()
arenas = [a for a in all_actors if a.get_class()==arena_class]
arena = arenas[0] if arenas else actors.spawn_actor_from_class(arena_class,unreal.Vector())
arena.set_actor_label('Lobby - navigation and expedition lifecycle')
arena.set_folder_path(unreal.Name('Lobby/System'))
arena.build_arena()
starts = [a for a in all_actors if isinstance(a,unreal.PlayerStart)]
start = starts[0] if starts else actors.spawn_actor_from_class(unreal.PlayerStart,native_world(char['foot']))
start.set_actor_label('Lobby - player arrival')
start.set_folder_path(unreal.Name('Lobby/System'))
cameras = [a for a in all_actors if isinstance(a,unreal.CameraActor) and unreal.Name('AsymmetricOverview') in a.tags]
center = native_world([448,252])+unreal.Vector(0,0,2)
direction = unreal.Rotator(-50,-45,0).get_forward_vector()
camera = cameras[0] if cameras else actors.spawn_actor_from_class(unreal.CameraActor,center-direction*5000,unreal.Rotator(-50,-45,0))
camera.set_actor_label('Lobby - approved composition camera (pilot this)')
camera.set_folder_path(unreal.Name('Lobby/Reference'))
camera.tags = [unreal.Name('AsymmetricOverview')]
component = camera.get_component_by_class(unreal.CameraComponent)
component.set_editor_property('projection_mode',unreal.CameraProjectionMode.ORTHOGRAPHIC)
component.set_editor_property('ortho_width',2688.0)
component.set_editor_property('aspect_ratio',16/9)
component.set_editor_property('constrain_aspect_ratio',True)
component.set_editor_property('auto_calculate_ortho_planes',False)
component.set_editor_property('update_ortho_planes',False)
component.set_editor_property('ortho_near_clip_plane',1.0)
component.set_editor_property('ortho_far_clip_plane',12000.0)
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(
    camera.get_actor_location(),camera.get_actor_rotation())
assert unreal.EditorLoadingAndSavingUtils.save_map(world,MAP)
assert all(sha(Path(p))==digest for p,digest in before.items()), 'Protected assets changed'
assert len(existing)==12, 'Expected background, nine sprite props, Golden Light and editor player reference'
report=dict(map=MAP,first_assembly=first_assembly,source='Layout-v6.json',
    source_sha256=sha(ART/'Layout-v6.json'),background_sha256=sha(background_source),
    background_source=str(background_source.relative_to(ROOT)),
    original_background_sha256=sha(ART/'Background.png'),
    source_pngs_unchanged=True,protected_assets_unchanged=True,
    backup=str(BACKUP),actors=records,actor_transforms_preserved_on_refresh=True,
    camera=dict(pitch=-50,yaw=-45,width=2688,aspect=16/9),
    fire='Approved separate Hearth and static Flame art; no substitute animation.',
    golden_light='Original M_GoldenDescent and M_GoldenGround materials under one movable actor.')
(OUT/'Import-Report.json').write_text(json.dumps(report,indent=2)+'\n')
unreal.log('ASYMMETRIC_V6_EDITOR_READY '+json.dumps(report))
