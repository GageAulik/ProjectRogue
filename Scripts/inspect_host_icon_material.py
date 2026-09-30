"""Read-only material/texture inspection plus transient icon render targets."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
folder = root / 'Saved/Validation/Host/IconMaterialDiagnostic'
folder.mkdir(parents=True, exist_ok=True)
lib = unreal.MaterialEditingLibrary
material = unreal.load_asset('/Game/Art/Mastery/M_UIIconPixel32')
helm = unreal.load_asset('/Game/Art/Host/T_HelmIcons')
report = {'material': str(material), 'helm': str(helm), 'nodes': [], 'renders': []}
report['state'] = {name: str(material.get_editor_property(name)) for name in
                   ('material_domain', 'blend_mode', 'shading_model', 'disable_depth_test')}
report['scalars'] = {str(name): lib.get_material_default_scalar_parameter_value(material, name)
    for name in lib.get_scalar_parameter_names(material)}
report['textures'] = {str(name): str(lib.get_material_default_texture_parameter_value(material, name))
    for name in lib.get_texture_parameter_names(material)}
report['vectors'] = {str(name): str(lib.get_material_default_vector_parameter_value(material, name))
    for name in lib.get_vector_parameter_names(material)}
seen = set()
def visit(node):
    if node is None or node.get_path_name() in seen:
        return
    seen.add(node.get_path_name())
    data = {'name': node.get_name(), 'class': node.get_class().get_name()}
    for name in ('code', 'parameter_name', 'default_value', 'texture', 'sampler_type'):
        try:
            data[name] = str(node.get_editor_property(name))
        except Exception:
            pass
    inputs = lib.get_inputs_for_material_expression(material, node)
    data['inputs'] = [str(n) for n in inputs]
    report['nodes'].append(data)
    for child in inputs:
        visit(child)
for prop in (unreal.MaterialProperty.MP_EMISSIVE_COLOR, unreal.MaterialProperty.MP_OPACITY):
    visit(lib.get_material_property_input_node(material, prop))
(folder/'Report.json').write_text(json.dumps(report, indent=2))
try:
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    # FinishCompilation is called by GetStatistics; otherwise an immediate
    # commandlet draw may measure the pending fallback shader instead.
    report['statistics'] = str(lib.get_statistics(material))
    for name, color_only in (('Solid', True), ('RawHelm', False), ('PixelHelm', False)):
        probe = unreal.new_object(unreal.Material)
        probe.set_editor_property('material_domain', unreal.MaterialDomain.MD_SURFACE)
        probe.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        probe.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
        probe.set_editor_property('disable_depth_test', True)
        if color_only:
            color = lib.create_material_expression(probe, unreal.MaterialExpressionConstant3Vector)
            color.set_editor_property('constant', unreal.LinearColor(1, .2, .1, 1))
            alpha = lib.create_material_expression(probe, unreal.MaterialExpressionConstant)
            alpha.set_editor_property('r', 1)
            lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
        else:
            uv = lib.create_material_expression(probe, unreal.MaterialExpressionTextureCoordinate)
            mapped = lib.create_material_expression(probe, unreal.MaterialExpressionCustom)
            pin = unreal.CustomInput(); pin.set_editor_property('input_name', 'UV')
            mapped.set_editor_property('inputs', [pin])
            mapped.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT2)
            mapped.set_editor_property('code', 'return UV*.5;' if name == 'RawHelm' else
                'float2 q=(min(floor(saturate(UV)*32),31)+.5)/32; return q*.5;')
            lib.connect_material_expressions(uv, '', mapped, 'UV')
            sample = lib.create_material_expression(probe, unreal.MaterialExpressionTextureSample)
            sample.set_editor_property('texture', helm)
            assert lib.connect_material_expressions(mapped, '', sample, 'UVs')
            assert lib.connect_material_property(sample, 'RGB', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            assert lib.connect_material_property(sample, 'A', unreal.MaterialProperty.MP_OPACITY)
        report[name+'_compile_errors'] = list(lib.recompile_material(probe))
        report[name+'_statistics'] = str(lib.get_statistics(probe))
        rt = unreal.RenderingLibrary.create_render_target2d(world, 128, 128, unreal.TextureRenderTargetFormat.RTF_RGBA8,
                                                           unreal.LinearColor(0, 0, 0, 0))
        unreal.RenderingLibrary.draw_material_to_render_target(world, rt, probe)
        unreal.RenderingLibrary.export_render_target(world, rt, str(folder), name+'.png')
        pixels = unreal.RenderingLibrary.read_render_target(world, rt)
        report['renders'].append({'file': name+'.png', 'bright_pixels': sum(max(p.r,p.g,p.b)>8 for p in pixels)})
    for cell in (-1, 0, 1, 2, 3):
        mid = unreal.MaterialLibrary.create_dynamic_material_instance(world, material)
        if cell >= 0:
            mid.set_texture_parameter_value('AtlasTexture', helm)
        values = {'CellU': (cell % 2)*.5 if cell >= 0 else 0,
                  'CellV': (cell // 2)*.5 if cell >= 0 else 0,
                  'CellSpan': .5 if cell >= 0 else .25, 'SquareFit': .82 if cell >= 0 else 1,
                  'Diamond': 0, 'Grayscale': 0}
        for name, value in values.items():
            mid.set_scalar_parameter_value(name, value)
        mid.set_vector_parameter_value('Tint', unreal.LinearColor(1, 1, 1, 1))
        rt = unreal.RenderingLibrary.create_render_target2d(world, 128, 128, unreal.TextureRenderTargetFormat.RTF_RGBA8,
                                                                unreal.LinearColor(0, 0, 0, 0))
        unreal.RenderingLibrary.draw_material_to_render_target(world, rt, mid)
        filename = 'Mastery.png' if cell < 0 else f'Helm{cell}.png'
        unreal.RenderingLibrary.export_render_target(world, rt, str(folder), filename)
        pixels = unreal.RenderingLibrary.read_render_target(world, rt)
        bright = sum(max(p.r, p.g, p.b) > 8 for p in pixels)
        report['renders'].append({'file': filename, 'bright_pixels': bright, 'values': values})
except Exception as error:
    report['render_error'] = repr(error)
(folder/'Report.json').write_text(json.dumps(report, indent=2))
unreal.log('HOST ICON DIAGNOSTIC COMPLETE '+json.dumps(report['renders']))
