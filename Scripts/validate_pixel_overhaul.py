"""Read-only Unreal asset/atlas coverage audit after the full art import."""
from pathlib import Path
import json,unreal
root=Path(unreal.Paths.project_dir()).resolve()
historical={
 '/Game/Art/ArtPreview/T_HopliteStudy':'Superseded opt-in illustrated style study',
 '/Game/Art/ArtPreview/T_KeianaStudy':'Superseded opt-in illustrated style study',
 '/Game/Art/ArtPreview/T_ObliqueFloor':'Superseded opt-in illustrated style study',
 '/Game/Art/Refinement/T_SanctuaryFloor':'Superseded environment source, no production reference',
 '/Game/Art/Refinement/T_SanctuaryProps':'Superseded environment source, old validation reference only',
 '/Game/Art/T_StyxGround':'Superseded ground material source, no production reference',
}
checks=[];textures=[];profiles=[];materials=[]
def check(passed,message):checks.append(dict(passed=bool(passed),message=message))
for file in sorted((root/'Content/Art').rglob('T_*.uasset')):
    path='/Game/'+file.relative_to(root/'Content').with_suffix('').as_posix()
    texture=unreal.load_asset(path)
    check(isinstance(texture,unreal.Texture2D),'Texture loads: '+path)
    if not isinstance(texture,unreal.Texture2D):continue
    if path in historical:
        textures.append(dict(asset=path,status='historical',reason=historical[path]));continue
    data=texture.get_editor_property('asset_import_data')
    sources=list(data.extract_filenames()) if data else []
    check(any('/PixelOverhaul/' in s.replace('\\','/') for s in sources),'Uses authored pixel source: '+path)
    check(texture.get_editor_property('filter')==unreal.TextureFilter.TF_NEAREST,'Nearest sampling: '+path)
    check(texture.get_editor_property('mip_gen_settings')==unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,'No smoothing mipmaps: '+path)
    check(texture.get_editor_property('never_stream'),'Resident atlas: '+path)
    textures.append(dict(asset=path,status='production',sources=sources))
for file in sorted((root/'Content/Art/Animations').glob('DA_*.uasset')):
    path='/Game/Art/Animations/'+file.stem;profile=unreal.load_asset(path)
    check(profile is not None,'Animation profile loads: '+path)
    if profile is None:continue
    columns=profile.get_editor_property('columns');rows=profile.get_editor_property('rows')
    layouts=profile.get_editor_property('frame_layouts');clips=profile.get_editor_property('clips')
    check(columns>0 and rows>0 and len(layouts)>0,'Measured layouts exist: '+path)
    signature={}
    for state,clip in clips.items():
        first=clip.get_editor_property('first_frame');count=clip.get_editor_property('frame_count')
        fps=clip.get_editor_property('frames_per_second');release=clip.get_editor_property('release_frame')
        check(count>0 and fps>0 and all(i in layouts for i in range(first,first+count)),'Complete clip '+str(state)+': '+path)
        if state==unreal.RogueAnimationState.ATTACK:check(0<=release<count,'Attack release remains in clip: '+path)
        signature[str(state)]=[first,count,fps,release,bool(clip.get_editor_property('loop'))]
    for index,layout in layouts.items():
        low=layout.get_editor_property('uv_min');high=layout.get_editor_property('uv_max')
        check(0<=low.x<high.x<=1 and 0<=low.y<high.y<=1,'Frame bounds '+str(index)+': '+path)
    profiles.append(dict(asset=path,columns=columns,rows=rows,frames=len(layouts),clips=signature))
material_manifest=json.loads((root/'ArtSource/PixelOverhaul/Environment/MaterialCoverage.json').read_text())
for record in material_manifest['materials']:
    path=record['asset'];material=unreal.load_asset(path)
    check(isinstance(material,unreal.Material),'Analytic material loads: '+path)
    if not isinstance(material,unreal.Material):continue
    check(material.get_editor_property('two_sided'),'Material is two-sided: '+path)
    check(not material.get_editor_property('disable_depth_test'),'Material retains depth testing: '+path)
    expected=unreal.BlendMode.BLEND_OPAQUE if record['blend']=='opaque' else unreal.BlendMode.BLEND_TRANSLUCENT
    check(material.get_editor_property('blend_mode')==expected,'Material blend matches coverage: '+path)
    check(material.get_editor_property('shading_model')==unreal.MaterialShadingModel.MSM_UNLIT,'Material remains unlit: '+path)
    materials.append(record)
report=dict(passes=sum(c['passed'] for c in checks),failures=sum(not c['passed'] for c in checks),
            production_textures=sum(t['status']=='production' for t in textures),historical_textures=len(historical),
            textures=textures,profiles=profiles,materials=materials,checks=checks)
out=root/'Saved/Validation/PixelOverhaul';out.mkdir(parents=True,exist_ok=True)
(out/'AssetCoverage.json').write_text(json.dumps(report,indent=2))
unreal.log('PIXEL ASSET COVERAGE '+json.dumps({k:report[k] for k in ('passes','failures','production_textures','historical_textures')}))
assert report['failures']==0,'Pixel production asset coverage is incomplete; see AssetCoverage.json'
