"""Restore the original Styx material family within the current lobby only.

Source images are imported unchanged. Shared original game assets are read-only.
Each revision records a backup, source hashes and a scoped protection check.
"""
from pathlib import Path
import hashlib
import json
import re
import shutil
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT / 'ArtSource/LobbyRestart/OriginalStyle-20261010'
data = json.loads((ART / 'Manifest.json').read_text(encoding='utf-8'))
assert data['reviewed_for_integration']
revision = data['revision']
assert re.fullmatch(r'[A-Za-z0-9_-]+', revision)
# Preflight every source and project-owned graph patch before any mutation.
for row in data['textures']:
    assert hashlib.sha256((ART / row['file']).read_bytes()).hexdigest()==row['sha256']
native_graph_source=(ROOT/'Scripts/import_dimensional_native_material.py').read_text(encoding='utf-8')
for needle in [
    'return float2(UOffset+UV.x*UScale,VOffset+UV.y*VScale);',
    "{'UV':(uv,''),'UOffset':", "{'ScreenUV':(screen,'ViewportUV')",
    'return step(AlphaClip,Alpha)*',
    'Saved/Validation/DimensionalPass-20261009/NativeRenderedImport/Native-Material-Report.json']:
    assert native_graph_source.count(needle)==1, needle
OUT = ROOT / 'Saved/Validation/OriginalStyle-20261010' / ('Import-' + revision)
assert not OUT.exists(), 'Use a fresh revision, preserving earlier evidence'
OUT.mkdir(parents=True)
shutil.copytree(ROOT / 'Content/Art/LobbyRestart', OUT / 'PreviousAssets')
protected_roots = ['Content/Art/Environment', 'Content/Art/MainMenu', 'Content/Art/Characters']
protected_files = [ROOT / 'Content/Maps/ShoresOfStyx.umap',
                   ROOT / 'Content/Art/LobbyRestart/T_Restart_Campfire.uasset']
def protected_hashes():
    paths = protected_files + [p for folder in protected_roots
                              for p in (ROOT / folder).rglob('*') if p.is_file()]
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in paths if p.is_file()}
before = protected_hashes()
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
textures = {}
for row in data['textures']:
    source = ART / row['file']
    assert hashlib.sha256(source.read_bytes()).hexdigest() == row['sha256']
    folder, name = row['asset'].rsplit('/', 1)
    unreal.EditorAssetLibrary.make_directory(folder)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=str(source), destination_path=folder,
                           destination_name=name, automated=True, replace_existing=True,
                           save=True).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(row['asset'])
    assert texture
    address = unreal.TextureAddress.TA_WRAP if row.get('wrap') else unreal.TextureAddress.TA_CLAMP
    for key, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, srgb=True, never_stream=True,
        address_x=address, address_y=address).items():
        texture.set_editor_property(key, value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    textures[row['name']] = texture

def graph(path, masked=False):
    folder, name = path.rsplit('/', 1)
    unreal.EditorAssetLibrary.make_directory(folder)
    mat = unreal.load_asset(path) or tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    for key, value in dict(shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
        two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED if masked else unreal.BlendMode.BLEND_OPAQUE,
        disable_depth_test=False).items():
        mat.set_editor_property(key, value)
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

def custom(mat, code, inputs, kind=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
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

def finish(mat, color):
    assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)

def light_code(mat, inputs, position):
    collection = unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting')
    assert collection
    def value(name):
        n = node(mat, unreal.MaterialExpressionCollectionParameter)
        n.set_editor_property('collection', collection)
        n.set_editor_property('parameter_name', name)
        return n
    inputs['LightingEnabled'] = (value('LightingEnabled'), '')
    inputs['Position'] = (position, '')
    code = '\nfloat3 illumination=0;\n'
    for i in range(36):
        for prefix, name in [('P', 'LightPosition'), ('C', 'LightColor')]:
            inputs[prefix + str(i)] = (value(name + str(i)), '')
        code += ('[branch] if(C%d.a>.001){float2 d=Position.xy-P%d.xy;'
                 '[branch] if(all(abs(d)<P%d.ww)){float f=saturate(1-length(d)/max(1,P%d.w));'
                 'illumination+=C%d.rgb*C%d.a*f*f;}}\n') % (i,i,i,i,i,i)
    return code + 'result+=min(illumination,float3(.65,.65,.65))*.035*saturate(LightingEnabled);\nreturn result;'

# This is the actual original production paving texture, not a new imitation.
paving_texture = unreal.load_asset('/Game/Art/Environment/T_Paving')
assert paving_texture
for mosaic in [False, True]:
    name = 'M_ApprovedMosaic' if mosaic else 'M_ApprovedPaving'
    mat = graph('/Game/Art/LobbyRestart/ApprovedConcept/' + name)
    position = node(mat, unreal.MaterialExpressionWorldPosition)
    uv = custom(mat, 'return P.xy/384.0;', {'P': (position, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    paving = sample(mat, 'PavingTexture' if mosaic else 'AtlasTexture', paving_texture, uv)
    inputs = {'Paving': (paving, 'RGB'),
              'PavingExposure': (parameter(mat, 'PavingExposureScale' if mosaic else 'EmissiveScale', data.get('floor_exposure', .70)), '')}
    code = 'float3 result=Paving*PavingExposure;'
    if mosaic:
        local_uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
        mask = sample(mat, 'InlayMaskTexture', unreal.load_asset('/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMosaicMask192'), local_uv)
        inlay = sample(mat, 'AtlasTexture', unreal.load_asset('/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMosaic192'), local_uv)
        inputs.update(Inlay=(inlay,'RGB'), InlayMask=(mask,'R'))
        # Keep the exact Greek motif in the same dark paving, in a quiet bronze
        # ramp. The inherited blue artwork no longer imposes a second stone set.
        code += '\nfloat v=saturate(dot(Inlay,float3(.2126,.7152,.0722))*3.0); result=lerp(result,lerp(float3(.058,.050,.029),float3(.22,.181,.099),v),InlayMask);'
    code += light_code(mat, inputs, position)
    finish(mat, custom(mat, code, inputs))

# Geometry provides broad cap/face/shadow values; the texture only supplies
# sparse wear. Neutral vertices never impose the rejected blue-purple palette.
mat = graph('/Game/Art/LobbyRestart/OriginalStyle/M_OriginalStyleStone', True)
uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
uv = custom(mat, 'return (floor(UV*64.0)+.5)/64.0;', {'UV': (uv, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
stone = sample(mat, 'AtlasTexture', textures['Stone'], uv)
face = node(mat, unreal.MaterialExpressionVertexColor)
color = custom(mat, '''
// Preserve authored coarse wear shapes while giving every constructed stone
// face the same warm limestone ramp as the original-style station artwork.
// This deliberately removes the first texture's olive/camouflage color bias.
float value=dot(Base,float3(.2126,.7152,.0722));
float wear=lerp(.80,1.10,saturate((value-.12)/.33));
return float3(.60,.53,.42)*wear*Face.rgb*Tint*Exposure;
''', {
    'Base': (stone,'RGB'), 'Face': (face,''),
    'Tint': (parameter(mat,'Tint',(1,1,1,1)),'RGB'),
    'Exposure': (parameter(mat,'EmissiveScale',data.get('stone_exposure',1)), '')})
screen = node(mat, unreal.MaterialExpressionScreenPosition)
view = node(mat, unreal.MaterialExpressionViewSize)
mask = custom(mat, '''
float cell=max(1,Pixels.x/max(1,NativeColumns));
int2 p=int2(floor(ScreenUV*Pixels.xy/cell));
int2 k=int2((p.x%4+4)%4,(p.y%4+4)%4);
static const float bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
return step((bayer[k.y*4+k.x]+.5)/16.,saturate(Fade));
''', {'ScreenUV': (screen,'ViewportUV'), 'Pixels': (view,''),
      'NativeColumns': (parameter(mat,'RevealNativeColumns',640),''),
      'Fade': (parameter(mat,'ForegroundVisibility',1),'')}, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_property(mask,'',unreal.MaterialProperty.MP_OPACITY_MASK)
finish(mat,color)

# Retain the established per-sprite output-grid and affine projection mapping,
# white/unit color and localized hero reveal. Assert every project-script patch.
source = (ROOT/'Scripts/import_dimensional_native_material.py').read_text(encoding='utf-8')
patches = [
    ('return float2(UOffset+UV.x*UScale,VOffset+UV.y*VScale);',
     'float2 p=float2(UOffset+UV.x*UScale,VOffset+UV.y*VScale); float2 g=max(LogicalGrid.xy,float2(1,1)); p=(floor(p*g)+.5)/g; return float2(p.x,Projection.x*p.x+Projection.y*p.y+Projection.z);'),
    ("{'UV':(uv,''),'UOffset':", "{'Projection':(vector('NativeProjectionUV',(0,1,0,0)),'RGB'),'LogicalGrid':(vector('NativePixelGrid',(128,128,0,0)),'RGB'),'UV':(uv,''),'UOffset':"),
    ("{'ScreenUV':(screen,'ViewportUV')", "{'ArtUV':(mapped,''),'ScreenUV':(screen,'ViewportUV')"),
    ('return step(AlphaClip,Alpha)*', 'return step(0,ArtUV.x)*step(ArtUV.x,1)*step(0,ArtUV.y)*step(ArtUV.y,1)*step(AlphaClip,Alpha)*'),
    ('Saved/Validation/DimensionalPass-20261009/NativeRenderedImport/Native-Material-Report.json',
     'Saved/Validation/OriginalStyle-20261010/Import-'+revision+'/Sprite-Material-Report.json')]
for old,new in patches:
    assert source.count(old)==1, old
    source=source.replace(old,new)
exec(compile(source, 'original_style_sprite_graph', 'exec'), {'__name__':'__main__'})

after=protected_hashes()
assert before==after, 'Original production assets, Shores map or fire changed'
(OUT/'Import-Report.json').write_text(json.dumps(dict(revision=revision,
    textures=data['textures'], source_pixels_modified=False, protected_unchanged=True,
    protected_hashes=after, original_paving_asset=paving_texture.get_path_name(),
    paving_repeat=384, paving_native_pixels=128, original_materials_modified=False,
    scope='Import and graph validation; actual rendered review remains separate.'),indent=2)+'\n',encoding='utf-8')
unreal.log('ORIGINAL_STYLE_LOBBY_IMPORTED')
