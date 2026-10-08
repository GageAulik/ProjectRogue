"""Attach bounded local lighting to the four existing Causeway environment graphs.

Targeted and idempotent: no textures, geometry, alpha, water/mist animation or
original color graph is replaced. Run after the shared lighting MPC exists.
"""
from pathlib import Path
import json
import shutil
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
lib = unreal.MaterialEditingLibrary
collection = unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting')
assert collection, 'Import the shared lighting parameter collection first'
light_count = sum(str(v.get_editor_property('parameter_name')).startswith('LightPosition')
                  for v in collection.get_editor_property('vector_parameters'))
assert light_count >= 12, light_count
records = []


def node(material, cls):
    return lib.create_material_expression(material, cls)


def parameter(material, name):
    result = node(material, unreal.MaterialExpressionCollectionParameter)
    result.set_editor_property('collection', collection)
    result.set_editor_property('parameter_name', name)
    return result


for name in ('CausewayStone', 'CausewayMasonry', 'CausewayWater', 'CausewayMist'):
    path = '/Game/Art/MourningCauseway/Environment/M_' + name
    material = unreal.load_asset(path)
    assert material, path
    relative = Path(path.removeprefix('/Game/')).with_suffix('.uasset')
    backup = root / 'Saved/Backups/Before-CausewayLighting-20261008/Materials' / relative
    if not backup.exists():
        backup.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / 'Content' / relative, backup)

    original_alpha = lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY)
    original_alpha_output = lib.get_material_property_input_node_output_name(material, unreal.MaterialProperty.MP_OPACITY)
    original_blend = material.get_editor_property('blend_mode')
    original_instancing = material.get_editor_property('used_with_instanced_static_meshes')
    current = lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    output = lib.get_material_property_input_node_output_name(material, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert current, path
    if current.get_editor_property('desc') == 'StyxCausewayLightingOutput':
        base = lib.get_inputs_for_material_expression(material, current)[0]
        assert base
    else:
        # Explicit RGB mask preserves the original selected output, including
        # the mist's Tint.RGB, across subsequent wrapper updates.
        base = node(material, unreal.MaterialExpressionComponentMask)
        for key, value in (('r', True), ('g', True), ('b', True), ('a', False)):
            base.set_editor_property(key, value)
        assert lib.connect_material_expressions(current, output, base, '')

    receive = node(material, unreal.MaterialExpressionScalarParameter)
    receive.set_editor_property('parameter_name', 'LightingReceive')
    receive.set_editor_property('default_value', 1.0)
    inputs = {'Base': (base, ''), 'Position': (node(material, unreal.MaterialExpressionWorldPosition), ''),
              'Enabled': (parameter(material, 'LightingEnabled'), ''), 'Receive': (receive, '')}
    code = ('[branch] if(Enabled*Receive<.001) return Base; '
            'float3 at=float3((floor(Position.xy/3)+.5)*3,Position.z); float3 illumination=0;\n')
    for i in range(light_count):
        inputs[f'P{i}'] = (parameter(material, f'LightPosition{i}'), '')
        inputs[f'C{i}'] = (parameter(material, f'LightColor{i}'), '')
        # Actual elevation matters here: distant water/mist and the undersides
        # of bridge piers must not inherit a deck torch merely by sharing XY.
        code += (f'[branch] if(C{i}.a>.001){{float3 d=at-P{i}.xyz; '
                 f'[branch] if(all(abs(d)<P{i}.www)){{float t=saturate(1-length(d)/max(1,P{i}.w)); '
                 f'illumination+=C{i}.rgb*C{i}.a*t*t*(3-2*t);}}}}\n')
    # Preserve the established quiet limestone palette and masonry face shade
    # exactly when no local source reaches it. Alpha remains on its old graph.
    code += ('illumination=min(illumination,float3(.9,.9,.9)); '
             'float3 lit=Base*(1+illumination*.78)+illumination*.070; '
             'return lerp(Base,lit,saturate(Enabled*Receive));')
    receiver = node(material, unreal.MaterialExpressionCustom)
    pins = []
    for input_name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', input_name)
        pins.append(pin)
    receiver.set_editor_property('inputs', pins)
    receiver.set_editor_property('code', code)
    receiver.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    receiver.set_editor_property('desc', 'StyxCausewayLightingOutput')
    for input_name, (source, pin) in inputs.items():
        assert lib.connect_material_expressions(source, pin, receiver, input_name)
    assert lib.connect_material_property(receiver, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY) == original_alpha
    assert lib.get_material_property_input_node_output_name(material, unreal.MaterialProperty.MP_OPACITY) == original_alpha_output
    assert material.get_editor_property('blend_mode') == original_blend
    assert material.get_editor_property('used_with_instanced_static_meshes') == original_instancing
    lib.layout_material_expressions(material)
    lib.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    records.append({'material': path, 'lights': light_count, 'receiver_default': 1,
                    'original_base': base.get_name(), 'alpha_preserved': True,
                    'blend_and_instancing_preserved': True, 'uses_height': True,
                    'unlit_base_color_preserved': True})

report = root / 'Saved/Validation/Lighting/CausewayReceiverImport.json'
report.parent.mkdir(parents=True, exist_ok=True)
report.write_text(json.dumps({'materials': records, 'textures_repainted': 0}, indent=2), encoding='utf-8')
unreal.log('CAUSEWAY LIGHTING RECEIVERS COMPLETE: ' + str(len(records)))
