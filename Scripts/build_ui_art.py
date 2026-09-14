"""Import original external UI artwork whole. Run by the integration owner after build.

The runtime lays out and nine-slices imported artwork; no UI art is generated here.
"""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir())
destination = '/Game/Art/UI'
names = ('StonePanel', 'BlessingCard', 'Button', 'Ornaments', 'PowerIcons', 'CharacterPortraits',
         'TalentHoplite', 'TalentHecate', 'TalentAtalanta', 'TreeHoplite', 'TreeHecate', 'TreeAtalanta')
unreal.EditorAssetLibrary.make_directory(destination)
imported = []
for name in names:
    source = root / 'ArtSource' / 'UI' / f'{name}.png'
    assert source.is_file(), f'Missing original UI artwork: {source}'
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = f'T_UI{name}'
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(f'{destination}/T_UI{name}')
    assert texture, f'UI artwork import failed: {name}'
    texture.set_editor_property('filter', unreal.TextureFilter.TF_BILINEAR if name.startswith('Tree') else unreal.TextureFilter.TF_NEAREST)
    texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    texture.set_editor_property('srgb', True)
    texture.set_editor_property('never_stream', True)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    imported.append(f'{destination}/T_UI{name}')

# State materials desaturate imported illustrations without altering source art.
# Separate immutable materials keep differently colored nodes safe to batch.
lib = unreal.MaterialEditingLibrary
materials = []
for character in ('Hoplite', 'Hecate', 'Atalanta'):
    name = f'M_UITalent{character}Muted'
    path = f'{destination}/{name}'
    material = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if material is None:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, destination, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(material)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('two_sided', True)
    sample = lib.create_material_expression(material, unreal.MaterialExpressionTextureSample, -600, -100)
    sample.set_editor_property('texture', unreal.load_asset(f'{destination}/T_UITalent{character}'))
    desaturate = lib.create_material_expression(material, unreal.MaterialExpressionDesaturation, -350, -100)
    amount = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -600, 140)
    amount.set_editor_property('r', .88)
    vertex = lib.create_material_expression(material, unreal.MaterialExpressionVertexColor, -350, 180)
    color = lib.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, -100)
    opacity = lib.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, 180)
    for source, output, target, input_name in (
        (sample, '', desaturate, ''), (amount, '', desaturate, 'Fraction'),
        (desaturate, '', color, 'A'), (vertex, '', color, 'B'),
        (sample, 'A', opacity, 'A'), (vertex, 'A', opacity, 'B')):
        assert lib.connect_material_expressions(source, output, target, input_name), input_name
    assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
    lib.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)
    materials.append(path)
report = root / 'Saved' / 'UIArtImportReport.json'
report.write_text(json.dumps({'textures': imported, 'state_materials': materials, 'source': 'Original external raster artwork; imported whole'}, indent=2))
unreal.log(f'ROGUE UI ART IMPORTED: {len(imported)} whole textures')
