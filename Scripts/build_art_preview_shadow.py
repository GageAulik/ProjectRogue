"""Create the isolated study's soft contact shadow in a shader; no raster edits."""
from pathlib import Path
import json
import unreal

destination = '/Game/Art/ArtPreview'
path = destination + '/M_ArtPreviewShadow'
material = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if material is None:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_ArtPreviewShadow', destination, unreal.Material, unreal.MaterialFactoryNew())
assert material
lib = unreal.MaterialEditingLibrary
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided', True)
material.set_editor_property('disable_depth_test', False)
uv = lib.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate)
falloff = lib.create_material_expression(material, unreal.MaterialExpressionCustom)
item = unreal.CustomInput()
item.set_editor_property('input_name', 'UV')
falloff.set_editor_property('inputs', [item])
falloff.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
falloff.set_editor_property('code', 'float2 p=UV*2.0-1.0; float f=saturate(1.0-dot(p,p)); return f*f*f;')
assert lib.connect_material_expressions(uv, '', falloff, 'UV')
tint = lib.create_material_expression(material, unreal.MaterialExpressionVectorParameter)
tint.set_editor_property('parameter_name', 'Tint')
tint.set_editor_property('default_value', unreal.LinearColor(.012, .018, .018, .30))
opacity = lib.create_material_expression(material, unreal.MaterialExpressionMultiply)
assert lib.connect_material_expressions(falloff, '', opacity, 'A')
assert lib.connect_material_expressions(tint, 'A', opacity, 'B')
assert lib.connect_material_property(tint, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(material)
lib.recompile_material(material)
assert unreal.EditorAssetLibrary.save_loaded_asset(material)
root = Path(unreal.Paths.project_dir())
(root / 'Saved/ArtPreviewShadowImport.json').write_text(json.dumps(dict(material=path, method='Analytic radial cubic falloff multiplied by Tint alpha',
    blend='translucent', maximum_opacity=.30, depth_test=True, source_raster_changes='None'), indent=2), encoding='utf-8')
unreal.log('ART PREVIEW SHADOW READY: soft radial alpha, depth-tested, no opaque glyph.')
