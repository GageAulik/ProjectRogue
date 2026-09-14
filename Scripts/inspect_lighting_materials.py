from pathlib import Path
import json, unreal
root=Path(unreal.Paths.project_dir())
c=unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting')
r={'parameters':[],'materials':[]}
for p in list(c.get_editor_property('scalar_parameters'))+list(c.get_editor_property('vector_parameters')):
    r['parameters'].append({'name':str(p.get_editor_property('parameter_name')),'default':str(p.get_editor_property('default_value'))})
for path in ('/Game/Art/Environment/M_EnvironmentGround','/Game/Art/Environment/M_EnvironmentOverlay','/Game/Art/Animations/M_RogueAnimated'):
    m=unreal.load_asset(path)
    out=unreal.MaterialEditingLibrary.get_material_property_input_node(m,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    inputs=unreal.MaterialEditingLibrary.get_inputs_for_material_expression(m,out)
    r['materials'].append({'path':path,'code':out.get_editor_property('code'), 'inputs':[{ 'name':x.get_name(),'desc':x.get_editor_property('desc')} for x in inputs],
        'receive_default':unreal.MaterialEditingLibrary.get_material_default_scalar_parameter_value(m,'LightingReceive')})
(root/'Saved/Validation/Lighting/MaterialInspection.json').write_text(json.dumps(r,indent=2))
