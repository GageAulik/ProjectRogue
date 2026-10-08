"""Create the optional camera-local world pixel comparison material.

One point-sampled post-tonemap scene input; the scene-texture node handles UE
5.8's viewport-to-input mapping. Canvas/Slate UI is composed after this pass.
Run inside the project Unreal Python commandlet with other editors closed.
"""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
folder = '/Game/Art/Lobby'
name = 'M_LobbyPixels'
path = folder + '/' + name
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(folder)
m = unreal.load_asset(path) or tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(m)
m.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
m.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
m.set_editor_property('blendable_priority', 100)
m.set_editor_property('is_blendable', False)

screen = lib.create_material_expression(m, unreal.MaterialExpressionScreenPosition)
viewport = lib.create_material_expression(m, unreal.MaterialExpressionVectorParameter)
viewport.set_editor_property('parameter_name', 'ViewportPixels')
viewport.set_editor_property('default_value', unreal.LinearColor(1920, 1080, 0, 0))
cell = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter)
cell.set_editor_property('parameter_name', 'CellPixels')
cell.set_editor_property('default_value', 3)
snap = lib.create_material_expression(m, unreal.MaterialExpressionCustom)
snap.set_editor_property('desc', 'One centered integral square grid; viewport UVs remain local to this camera.')
pins = []
for input_name in ('UV', 'Viewport', 'Cell'):
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', input_name)
    pins.append(pin)
snap.set_editor_property('inputs', pins)
snap.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT2)
snap.set_editor_property('code', '''
float2 size=max(Viewport.xy,float2(1,1));
float cell=max(1,floor(Cell+.5));
float2 center=size*.5;
float2 p=(floor((UV*size-center)/cell)+.5)*cell+center;
// Border cells can be partial, but their center never crosses this viewport.
return clamp(p,float2(.5,.5),size-.5)/size;
''')
assert lib.connect_material_expressions(screen, 'ViewportUV', snap, 'UV')
assert lib.connect_material_expressions(viewport, 'RGB', snap, 'Viewport')
assert lib.connect_material_expressions(cell, '', snap, 'Cell')
scene = lib.create_material_expression(m, unreal.MaterialExpressionSceneTexture)
scene.set_editor_property('scene_texture_id', unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
scene.set_editor_property('filtered', False)
# MaterialEditingLibrary uses MaterialGraphNode's shortened pin names:
# the native Coordinates property is exposed as UVs in UE 5.8.
scene_inputs = lib.get_material_expression_input_names(scene)
assert 'UVs' in scene_inputs, scene_inputs
assert lib.connect_material_expressions(snap, '', scene, 'UVs')
assert lib.connect_material_property(scene, 'Color', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.layout_material_expressions(m)
lib.recompile_material(m)
assert unreal.EditorAssetLibrary.save_loaded_asset(m)
report = {
    'material': path, 'domain': 'post_process', 'location': 'scene_color_after_tonemapping',
    'scene_input': 'PostProcessInput0', 'scene_samples': 1, 'point_sampled': True,
    'viewport_conversion': 'UE 5.8 SceneTexture node', 'grid': 'centered integral square output cells',
    'subtle_target_columns': 640, 'coarse_target_columns': 384,
    'default': 'untreated pending game-rendered review',
    'ui': 'Canvas/Slate composed afterwards; no UI material modified',
    'performance': 'No timing inferred from graph complexity; hardware audit required',
}
(root / 'Saved/LobbyPixelImport.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
unreal.log('LOBBY PIXEL MATERIAL IMPORT COMPLETE')
