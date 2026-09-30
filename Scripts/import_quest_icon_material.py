"""Shared monochrome state for revealed, unfinished quest icons."""
import unreal
destination='/Game/Art/Mastery'
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
material=unreal.load_asset(destination+'/M_QuestIconMuted') or tools.create_asset('M_QuestIconMuted',destination,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided',True)
sample=lib.create_material_expression(material,unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name','IconTexture')
sample.set_editor_property('texture',unreal.load_asset(destination+'/T_MasteryIcons'))
desaturate=lib.create_material_expression(material,unreal.MaterialExpressionDesaturation)
amount=lib.create_material_expression(material,unreal.MaterialExpressionConstant)
amount.set_editor_property('r',1.0)
vertex=lib.create_material_expression(material,unreal.MaterialExpressionVertexColor)
color=lib.create_material_expression(material,unreal.MaterialExpressionMultiply)
alpha=lib.create_material_expression(material,unreal.MaterialExpressionMultiply)
for source,output,target,pin in [(sample,'',desaturate,''),(amount,'',desaturate,'Fraction'),(desaturate,'',color,'A'),(vertex,'',color,'B'),(sample,'A',alpha,'A'),(vertex,'A',alpha,'B')]:
    assert lib.connect_material_expressions(source,output,target,pin)
assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
lib.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)
unreal.log('QUEST ICON STATE MATERIAL IMPORTED')
