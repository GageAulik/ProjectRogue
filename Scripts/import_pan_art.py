"""Import original Pan PNGs whole; validate true source alpha and record hashes."""
from pathlib import Path
from datetime import datetime, timezone
import ast
import hashlib
import json
import struct
import zlib
import unreal

root = Path(unreal.Paths.project_dir())
parsed = ast.parse((root / 'Scripts/import_wayfarer_art.py').read_text())
parser = next(n for n in parsed.body if isinstance(n, ast.FunctionDef) and n.name == 'png_info')
exec(compile(ast.Module(body=[parser], type_ignores=[]), 'existing_png_reader', 'exec'))
names = ('VFXPan', 'AlphaWolf', 'PanIcons', 'CombatPortraits')
destination = '/Game/Art/Pan'
sources = []
for name in names:
    source = root / 'ArtSource/Pan' / (name + '.png')
    data = source.read_bytes()
    info = png_info(data)
    if name != 'PanIcons':
        assert info['native_rgba_alpha'] and info['alpha_min'] == 0 and info['alpha_max'] > 0, name + ' must have genuine alpha'
    sources.append(dict(name=name, source=str(source), sha256=hashlib.sha256(data).hexdigest(), **info))

unreal.EditorAssetLibrary.make_directory(destination)
for entry in sources:
    task = unreal.AssetImportTask()
    task.filename = entry['source']
    task.destination_path = destination
    task.destination_name = 'T_' + entry['name']
    task.automated = task.save = task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    path = destination + '/T_' + entry['name']
    texture = unreal.load_asset(path)
    assert texture, path
    for key, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
                           mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                           compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
                           srgb=True, never_stream=True,
                           address_x=unreal.TextureAddress.TA_CLAMP, address_y=unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    entry['asset'] = path
    assert hashlib.sha256(Path(entry['source']).read_bytes()).hexdigest() == entry['sha256']

lib = unreal.MaterialEditingLibrary
path = destination + '/M_PanIconsMuted'
material = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not material:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_PanIconsMuted', destination, unreal.Material, unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided', True)
sample = lib.create_material_expression(material, unreal.MaterialExpressionTextureSample, -600, -100)
sample.set_editor_property('texture', unreal.load_asset(destination + '/T_PanIcons'))
desaturate = lib.create_material_expression(material, unreal.MaterialExpressionDesaturation, -350, -100)
amount = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -600, 140)
amount.set_editor_property('r', .88)
vertex = lib.create_material_expression(material, unreal.MaterialExpressionVertexColor, -350, 180)
color = lib.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, -100)
opacity = lib.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, 180)
for source, output, target, input_name in ((sample, '', desaturate, ''), (amount, '', desaturate, 'Fraction'),
    (desaturate, '', color, 'A'), (vertex, '', color, 'B'), (sample, 'A', opacity, 'A'), (vertex, 'A', opacity, 'B')):
    assert lib.connect_material_expressions(source, output, target, input_name)
assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
lib.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)

profile_script = root / 'Scripts/import_alpha_wolf_profile.py'
exec(compile(profile_script.read_text(), str(profile_script), 'exec'), {'__file__': str(profile_script), '__name__': '__main__'})
report = dict(created_utc=datetime.now(timezone.utc).isoformat(), textures=sources,
              state_materials=[path], source_processing='None; original whole PNG bytes retained',
              sampling='Nearest, no mipmaps, sRGB, never stream, clamp edges, vector-displacement RGBA compression')
(root / 'Saved/PanArtImport.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('ROGUE PAN ART IMPORTED: four whole textures, one state material and AlphaWolf animation profile')
