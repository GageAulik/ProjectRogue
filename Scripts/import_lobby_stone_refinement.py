"""Import the reviewed stone textures and build coherent lobby surface materials.

Run as an Unreal Python commandlet. Original generated PNG bytes are preserved;
the existing floor collision and mosaic geometry are not modified by this script.
"""
from pathlib import Path
import hashlib
import json
import re
import shutil
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
surface_set = re.search(r'(?:^|\s)-RogueLobbySurfaceSet=([A-Za-z0-9_-]+)(?:\s|$)',
                        unreal.SystemLibrary.get_command_line())
surface_folder = surface_set.group(1) if surface_set else 'StoneRefinement-20261010'
ART = ROOT / 'ArtSource/LobbyRestart' / surface_folder
data = json.loads((ART / 'Manifest.json').read_text(encoding='utf-8'))
assert data['reviewed_for_integration']
if data.get('floor_only', False):
    assert [row['name'] for row in data['textures']] == ['PavingField']
    protected_before = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                        for p in (ROOT / 'Content/Art/LobbyRestart').rglob('*') if p.is_file()}
OUT = ROOT / 'Saved/Validation' / surface_folder / ('Import-' + data['revision'])
assert not OUT.exists(), 'Use a fresh revision to preserve import evidence'
OUT.mkdir(parents=True)
shutil.copytree(ROOT / 'Content/Art/LobbyRestart', OUT / 'PreviousAssets')
DEST = '/Game/Art/LobbyRestart/' + data.get('content_folder', 'StoneRefinement')
assert re.fullmatch(r'[A-Za-z0-9_]+', DEST.rsplit('/', 1)[1])
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
textures = {}
for row in data['textures']:
    source = ART / row['file']
    assert hashlib.sha256(source.read_bytes()).hexdigest() == row['sha256']
    task = unreal.AssetImportTask()
    for key, value in dict(filename=str(source), destination_path=DEST,
                           destination_name='T_' + row['name'], automated=True,
                           replace_existing=True, save=True).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(DEST + '/T_' + row['name'])
    assert texture
    for key, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, srgb=True, never_stream=True,
        address_x=unreal.TextureAddress.TA_WRAP, address_y=unreal.TextureAddress.TA_WRAP).items():
        texture.set_editor_property(key, value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    textures[row['name']] = texture


def graph(path):
    folder, name = path.rsplit('/', 1)
    mat = unreal.load_asset(path) or tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    assert mat
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided', True)
    return mat


def node(mat, cls):
    return lib.create_material_expression(mat, cls)


def wire(a, output, b, pin):
    assert lib.connect_material_expressions(a, output, b, pin)


def parameter(mat, name, value):
    cls = unreal.MaterialExpressionVectorParameter if isinstance(value, tuple) else unreal.MaterialExpressionScalarParameter
    n = node(mat, cls)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('default_value', unreal.LinearColor(*value) if isinstance(value, tuple) else value)
    return n


def custom(mat, code, inputs, kind):
    n = node(mat, unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    n.set_editor_property('inputs', pins)
    n.set_editor_property('code', code)
    n.set_editor_property('output_type', kind)
    for name, (expr, output) in inputs.items():
        wire(expr, output, n, name)
    return n


def sample(mat, name, texture, uv):
    n = node(mat, unreal.MaterialExpressionTextureSampleParameter2D)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('texture', texture)
    wire(uv, '', n, 'UVs')
    return n


def world_paving_uv(mat, position):
    return custom(mat, '''
float2 q=float2(dot(P.xy,float2(.70710678,.70710678)),dot(P.xy,float2(-.70710678,.70710678))*.766044443);
q=(floor(q/3.0)+.5)*3.0;
float2 w=float2(q.x-q.y/.766044443,q.x+q.y/.766044443)*.70710678;
return float2(w.x/RepeatX,-w.y/RepeatY);
''', {'P': (position, ''),
      'RepeatX': (parameter(mat, 'PavingRepeatWorldUnitsX', data['floor_repeat_world_units'][0]), ''),
      'RepeatY': (parameter(mat, 'PavingRepeatWorldUnitsY', data['floor_repeat_world_units'][1]), '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)


def local_lighting(mat, inputs, position):
    collection = unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting')
    assert collection
    def light_parameter(name):
        expr = node(mat, unreal.MaterialExpressionCollectionParameter)
        expr.set_editor_property('collection', collection)
        expr.set_editor_property('parameter_name', name)
        return expr
    inputs['LightingEnabled'] = (light_parameter('LightingEnabled'), '')
    inputs['Position'] = (position, '')
    code = '\nfloat3 illumination=0;\n'
    for index in range(36):
        for prefix, name in [('P', 'LightPosition'), ('C', 'LightColor')]:
            inputs[prefix + str(index)] = (light_parameter(name + str(index)), '')
        code += '[branch] if(C%d.a>.001){float2 delta=Position.xy-P%d.xy;[branch] if(all(abs(delta)<P%d.ww)){float f=saturate(1-length(delta)/max(1,P%d.w));illumination+=C%d.rgb*C%d.a*f*f;}}\n' % (index, index, index, index, index, index)
    return code + 'result+=min(illumination,float3(.65,.65,.65))*.035*saturate(LightingEnabled);\nreturn result;'


def save(mat, color):
    assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)


reports = []
for mosaic in [False, True]:
    name = 'M_ApprovedMosaic' if mosaic else 'M_ApprovedPaving'
    mat = graph('/Game/Art/LobbyRestart/ApprovedConcept/' + name)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    position = node(mat, unreal.MaterialExpressionWorldPosition)
    paving = sample(mat, 'PavingTexture' if mosaic else 'AtlasTexture', textures['PavingField'], world_paving_uv(mat, position))
    inputs = {'Paving': (paving, 'RGB'),
              'PavingTint': (parameter(mat, 'PavingTint', tuple(data.get('paving_tint', [.70, .72, .75, 1]))), 'RGB'),
              'PavingExposure': (parameter(mat, 'PavingExposureScale' if mosaic else 'EmissiveScale', data['floor_exposure']), ''),
              'PavingContrast': (parameter(mat, 'PavingContrast', data['floor_texture_contrast']), '')}
    code = 'float3 result=lerp(float3(.0159,.0235,.0396),Paving,PavingContrast)*PavingTint*PavingExposure;'
    if mosaic:
        uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
        inlay = sample(mat, 'AtlasTexture', unreal.load_asset('/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMosaic192'), uv)
        mask = sample(mat, 'InlayMaskTexture', unreal.load_asset('/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMosaicMask192'), uv)
        inputs.update(Base=(inlay, 'RGB'), InlayMask=(mask, 'R'),
            Tint=(parameter(mat, 'Tint', (1, 1, 1, 1)), 'RGB'),
            InlayExposure=(parameter(mat, 'EmissiveScale', .65), ''))
        code += '\nresult=lerp(result,Base*Tint*InlayExposure,InlayMask);'
    code += local_lighting(mat, inputs, position)
    save(mat, custom(mat, code, inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT3))
    reports.append(dict(material=mat.get_path_name(), paving_repeat_world_units=data['floor_repeat_world_units'],
                        sampling_world_units=3, inlay_uses_identical_ground_sampling=mosaic))

if not data.get('floor_only', False):
    # Real pillar/wall meshes retain their exact projection. Sample the new quiet
    # stone in coarse three-world-unit texture cells; geometry supplies carving.
    mat = graph(DEST + '/M_RefinedStone')
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
    uv = custom(mat, 'return (floor(UV*64.0)+.5)/64.0;', {'UV': (uv, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    stone = sample(mat, 'AtlasTexture', textures['StoneSurface'], uv)
    face = node(mat, unreal.MaterialExpressionVertexColor)
    color = custom(mat, 'return lerp(float3(.0273,.0369,.0578),Base,TextureContrast)*Tint*Face.rgb*Exposure;', {
        'Base': (stone, 'RGB'), 'Tint': (parameter(mat, 'Tint', (1, 1, 1, 1)), 'RGB'),
        'Face': (face, ''), 'Exposure': (parameter(mat, 'EmissiveScale', data['stone_exposure']), ''),
        'TextureContrast': (parameter(mat, 'TextureContrast', data['stone_texture_contrast']), '')},
        unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    screen = node(mat, unreal.MaterialExpressionScreenPosition)
    view = node(mat, unreal.MaterialExpressionViewSize)
    mask = custom(mat, '''
    float cell=max(1,Pixels.x/max(1,NativeColumns));
    int2 p=int2(floor(ScreenUV*Pixels.xy/cell));
    int2 k=int2((p.x%4+4)%4,(p.y%4+4)%4);
    static const float bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    return step((bayer[k.y*4+k.x]+.5)/16.,saturate(Fade));
    ''', {'ScreenUV': (screen, 'ViewportUV'), 'Pixels': (view, ''),
          'NativeColumns': (parameter(mat, 'RevealNativeColumns', 640), ''),
          'Fade': (parameter(mat, 'ForegroundVisibility', 1), '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    assert lib.connect_material_property(mask, '', unreal.MaterialProperty.MP_OPACITY_MASK)
    save(mat, color)
    reports.append(dict(material=mat.get_path_name(), native_texture_grid=64, world_repeat=192,
                        foreground_fade_preserved=True, geometry_supplies_perspective=True))
isolation = None
if data.get('floor_only', False):
    protected_after = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                       for p in (ROOT / 'Content/Art/LobbyRestart').rglob('*') if p.is_file()}
    changed = sorted(k for k in protected_before.keys() | protected_after.keys()
                     if protected_before.get(k) != protected_after.get(k))
    allowed = {str(Path('Content/Art/LobbyRestart/ApprovedConcept') / (name + '.uasset'))
               for name in ['M_ApprovedPaving', 'M_ApprovedMosaic']}
    allowed.add(str(Path('Content/Art/LobbyRestart') / data['content_folder'] / 'T_PavingField.uasset'))
    assert set(changed) <= allowed, 'Floor-only import changed an unrelated lobby asset: ' + str(set(changed) - allowed)
    isolation = dict(only_floor_assets_changed=True, changed_paths=changed,
                     preserved_existing_files=len(protected_before.keys() - set(changed)))
(OUT / 'Import-Report.json').write_text(json.dumps(dict(revision=data['revision'],
    source_pixels_modified=False, textures=data['textures'], materials=reports,
    floor_only_isolation=isolation), indent=2) + '\n', encoding='utf-8')
unreal.log('LOBBY_STONE_REFINEMENT_IMPORTED')
