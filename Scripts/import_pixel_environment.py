"""Coordinated Unreal import of staged pixel environment art; root runs this.

Production asset names and all measured UV/anchor tables remain unchanged. Every
historical source is retained under its existing ArtSource path.
"""
from pathlib import Path
import json, hashlib, unreal
ROOT=Path(unreal.Paths.project_dir()).resolve()
ART=ROOT/'ArtSource/PixelOverhaul/Environment/Prepared'
tools=unreal.AssetToolsHelpers.get_asset_tools()
records=[]
DESTINATIONS={
    **{name:'/Game/Art/Environment/T_'+name for name in ('Architecture','Nature','Stations','Paving','Court','Earth','Path','Riverbed')},
    'ObliqueArch':'/Game/Art/ArtPreview/T_ObliqueArch',
    'BlessingAltar':'/Game/Art/SanctuaryUpgrades/T_BlessingAltar',
    'EnvironmentMotion':'/Game/Art/Refinement/T_EnvironmentMotion',
    'RogueAtlas':'/Game/Art/T_RogueAtlas',
    'RogueMinotaur':'/Game/Art/T_RogueMinotaur',
    'RogueOracle':'/Game/Art/T_RogueOracle',
}
for name,path in DESTINATIONS.items():
    source=ART/(name+'.png')
    if not source.exists():
        unreal.log_warning('PIXEL ENVIRONMENT STAGING PENDING: '+name)
        continue
    folder,asset=path.rsplit('/',1)
    task=unreal.AssetImportTask(); task.filename=str(source); task.destination_path=folder
    task.destination_name=asset;task.automated=task.save=task.replace_existing=True
    tools.import_asset_tasks([task]); texture=unreal.load_asset(path);assert texture,path
    ground=name in ('Paving','Court','Earth','Path','Riverbed')
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        srgb=True,never_stream=True,
        address_x=unreal.TextureAddress.TA_MIRROR if ground else unreal.TextureAddress.TA_CLAMP,
        address_y=unreal.TextureAddress.TA_MIRROR if ground else unreal.TextureAddress.TA_CLAMP).items():texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    records.append(dict(asset=path,source=str(source.relative_to(ROOT)),sha256=hashlib.sha256(source.read_bytes()).hexdigest(),filter='Nearest'))
(ROOT/'Saved/PixelEnvironmentImport.json').write_text(json.dumps(records,indent=2))
import runpy
runpy.run_path(str(ROOT/'Scripts/import_pixel_environment_materials.py'),run_name='__main__')
unreal.log('PIXEL ENVIRONMENT IMPORT COMPLETE: '+str(len(records))+' production textures.')
