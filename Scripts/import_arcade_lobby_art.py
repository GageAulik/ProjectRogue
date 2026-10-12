"""Import the reviewed arcade sanctuary artwork; preserve source pixels and old assets.

Run through Unreal's Python commandlet after Art-Manifest.json has been reviewed.
Generated storage dimensions and the intentional logical sampling grid are separate.
"""
from pathlib import Path
import hashlib, json, shutil
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT / 'ArtSource/LobbyRestart/ArcadeSanctuary-20261009'
MANIFEST = ART / 'Art-Manifest.json'
data = json.loads(MANIFEST.read_text(encoding='utf-8'))
assert data['reviewed_for_integration'], 'Review the selected source images first'
label = data['revision']

# Check every patch against the exact source snapshot before creating receipts,
# copying assets, importing textures, or rebuilding any material graph. A future
# graph-script edit must fail explicitly instead of silently skipping a patch.
surface_source = (ROOT/'Scripts/import_approved_lobby_art.py').read_text(encoding='utf-8')
native_source = (ROOT/'Scripts/import_dimensional_native_material.py').read_text(encoding='utf-8')
def assert_replacement_counts(source, expected, script):
    for needle, count in expected:
        actual = source.count(needle)
        assert actual == count, (
            f'{script}: expected {count} replacement matches, found {actual}: {needle!r}'
        )

assert_replacement_counts(surface_source, [
    ("ART=ROOT/'ArtSource/LobbyRestart/ApprovedConcept'", 1),
    ('2.34375', 4),
    ('/150;', 2),
    ('(1.20,1.15,.95,1)', 1),
    ('Saved/Validation/ApprovedConcept-20261009/Import/Import-Report.json', 1),
], 'import_approved_lobby_art.py')
assert_replacement_counts(native_source, [
    ('return float2(UOffset+UV.x*UScale,VOffset+UV.y*VScale);', 1),
    ("{'UV':(uv,''),'UOffset':", 1),
    ("{'ScreenUV':(screen,'ViewportUV')", 1),
    ('return step(AlphaClip,Alpha)*', 1),
    ('Saved/Validation/DimensionalPass-20261009/NativeRenderedImport/Native-Material-Report.json', 1),
], 'import_dimensional_native_material.py')

OUT = ROOT / 'Saved/Validation/ArcadeSanctuary-20261009' / ('Import-' + label)
assert not OUT.exists(), 'Preserve each import receipt; use a fresh manifest revision'
OUT.mkdir(parents=True)
backup = OUT / 'PreviousAssets'
shutil.copytree(ROOT / 'Content/Art/LobbyRestart', backup)
tools = unreal.AssetToolsHelpers.get_asset_tools()
tasks = []
for row in data['textures']:
    source = ART / row['file']
    assert hashlib.sha256(source.read_bytes()).hexdigest() == row['sha256']
    task = unreal.AssetImportTask()
    path, name = row['asset'].rsplit('/', 1)
    for k,v in dict(filename=str(source), destination_path=path, destination_name=name,
                    automated=True, replace_existing=True, save=True).items():
        task.set_editor_property(k,v)
    tasks.append(task)
tools.import_asset_tasks(tasks)
for row in data['textures']:
    texture = unreal.load_asset(row['asset'])
    assert texture
    for k,v in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        lod_group=unreal.TextureGroup.TEXTUREGROUP_UI,
        compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        srgb=True, never_stream=True,
        address_x=unreal.TextureAddress.TA_CLAMP,
        address_y=unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(k,v)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)

# The established independent floor, inlay and structure graphs are retained,
# with the quiet native64px paving and a 3-WU screen-aligned sampling cell.
# This executes a project-owned graph authoring script, not external content.
surface_source = surface_source.replace("ART=ROOT/'ArtSource/LobbyRestart/ApprovedConcept'",
    "ART=ROOT/'ArtSource/LobbyRestart/ArcadeSanctuary-20261009/Surfaces'")
surface_source = surface_source.replace('2.34375', '3.0').replace('/150;', '/192;')
surface_source = surface_source.replace('(1.20,1.15,.95,1)', '(.70,.72,.75,1)')
surface_source = surface_source.replace("Saved/Validation/ApprovedConcept-20261009/Import/Import-Report.json",
    'Saved/Validation/ArcadeSanctuary-20261009/Import-'+label+'/Surface-Report.json')
exec(compile(surface_source, 'arcade_surface_graphs', 'exec'), {'__name__':'__main__'})

# Sampling is per asset and leaves live UI/characters untouched. Generated
# originals remain byte-identical; their pixel-grid fidelity is not assumed.
native_source = native_source.replace("return float2(UOffset+UV.x*UScale,VOffset+UV.y*VScale);",
    'float2 p=float2(UOffset+UV.x*UScale,VOffset+UV.y*VScale); float2 g=max(LogicalGrid.xy,float2(1,1)); p=(floor(p*g)+.5)/g; return float2(p.x,Projection.x*p.x+Projection.y*p.y+Projection.z);')
native_source = native_source.replace("{'UV':(uv,''),'UOffset':", "{'Projection':(vector('NativeProjectionUV',(0,1,0,0)),'RGB'),'LogicalGrid':(vector('NativePixelGrid',(128,128,0,0)),'RGB'),'UV':(uv,''),'UOffset':")
native_source = native_source.replace("{'ScreenUV':(screen,'ViewportUV')", "{'ArtUV':(mapped,''),'ScreenUV':(screen,'ViewportUV')")
native_source = native_source.replace('return step(AlphaClip,Alpha)*',
    'return step(0,ArtUV.x)*step(ArtUV.x,1)*step(0,ArtUV.y)*step(ArtUV.y,1)*step(AlphaClip,Alpha)*')
native_source = native_source.replace('Saved/Validation/DimensionalPass-20261009/NativeRenderedImport/Native-Material-Report.json',
    'Saved/Validation/ArcadeSanctuary-20261009/Import-'+label+'/Sprite-Material-Report.json')
exec(compile(native_source, 'arcade_sprite_graph', 'exec'), {'__name__':'__main__'})
report = dict(import_executed=True, manifest=str(MANIFEST), revision=label,
              backup=str(backup), textures=data['textures'],
              source_pixels_modified=False, scope='Import only; rendered artwork and traversal require fresh review.')
(OUT/'Import-Report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
unreal.log('ARCADE_SANCTUARY_ART_IMPORTED')
