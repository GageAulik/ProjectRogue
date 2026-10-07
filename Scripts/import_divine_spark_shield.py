"""Author a gold Divine Spark variant of the exact existing player bubble.

Run inside Unreal's Python commandlet. No source sprites or player material change.
The player generator owns the shell geometry and fixed pixel grid; this import
changes only its palette and saves a separate material for Spark pickups.
"""
from pathlib import Path
import ast
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
player_source = root / 'Scripts/import_rime_ward.py'
player_ast = ast.parse(player_source.read_text())
bubble_code = next(ast.literal_eval(node.value) for node in player_ast.body
                   if isinstance(node, ast.Assign)
                   and any(isinstance(target, ast.Name) and target.id == 'bubble_code'
                           for target in node.targets))
palette = {
    'float3(.15,.43,.65)': 'float3(.40,.25,.035)',
    'float3(.58,.88,1)': 'float3(1,.79,.24)',
    'float3(.07,.20,.34)': 'float3(.36,.20,.025)',
    'float3(.28,.35,.4)': 'float3(.35,.23,.06)',
}
for original, gold in palette.items():
    assert bubble_code.count(original) == 1, 'Player bubble palette changed; review the gold variant'
    bubble_code = bubble_code.replace(original, gold)
destination = '/Game/Art/Evolutions'
unreal.EditorAssetLibrary.make_directory(destination)
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary

def author(name,code,parameters):
    material=unreal.load_asset(destination+'/'+name) or tools.create_asset(name,destination,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(material)
    material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('two_sided',True)
    # This small objective shell is an always-readable overlay. The fixed
    # orthographic scene rejects the whole translucent billboard in the depth
    # pass even when it clears the floor; a constant-color A/B capture verifies
    # the mesh itself is correctly placed. Keep this local to the gold variant.
    material.set_editor_property('disable_depth_test',True)
    expression=lib.create_material_expression(material,unreal.MaterialExpressionCustom)
    inputs=[]
    for name in ['UV']+list(parameters):
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);inputs.append(pin)
    expression.set_editor_property('inputs',inputs)
    expression.set_editor_property('code',code)
    expression.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    uv=lib.create_material_expression(material,unreal.MaterialExpressionTextureCoordinate)
    assert lib.connect_material_expressions(uv,'',expression,'UV')
    for key,value in parameters.items():
        scalar=lib.create_material_expression(material,unreal.MaterialExpressionScalarParameter)
        scalar.set_editor_property('parameter_name',key);scalar.set_editor_property('default_value',value)
        assert lib.connect_material_expressions(scalar,'',expression,key)
    rgb=lib.create_material_expression(material,unreal.MaterialExpressionComponentMask)
    alpha=lib.create_material_expression(material,unreal.MaterialExpressionComponentMask)
    for key,value in {'r':True,'g':True,'b':True,'a':False}.items():rgb.set_editor_property(key,value)
    for key,value in {'r':False,'g':False,'b':False,'a':True}.items():alpha.set_editor_property(key,value)
    assert lib.connect_material_expressions(expression,'',rgb,'')
    assert lib.connect_material_expressions(expression,'',alpha,'')
    assert lib.connect_material_property(rgb,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
    lib.layout_material_expressions(material);lib.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    return material.get_path_name()

asset = author('M_DivineSparkBubble', bubble_code, {'Formation': 1., 'DetailStrength': .2, 'Phase': 0.})
(root / 'Saved/DivineSparkShieldImport.json').write_text(json.dumps({
    'material': asset, 'geometry_source': 'Scripts/import_rime_ward.py:bubble_code',
    'pixel_grid': [48, 56], 'palette': 'gold', 'player_material_changed': False,
    'essential_outline_at_zero_effects': True, 'depth_test': False,
}, indent=2))
unreal.log('DIVINE SPARK GOLD BUBBLE IMPORT COMPLETE')
