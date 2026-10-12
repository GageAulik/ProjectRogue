"""Optional reviewed direct-native PNG import; never starts Unreal or a game.

Run inside Unreal only after root supplies the inspected manifest. For a
read-only external check: python Scripts/import_native_dimensional_bakes.py
--validate-only. Missing/unreviewed/incomplete manifests refuse all imports.
Only T_DimensionalNative{Monument,Library,Equipment,Merchant,Chest,Portal,Canopy} may
be created/reimported. No resizing, painting, material editing or map changes.
"""
from __future__ import annotations

import hashlib
import json
import math
import struct
import sys
import zlib
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
ART = PROJECT/'ArtSource/LobbyRestart/DimensionalPass/NativeRendered'
MANIFEST = ART/'Native-Render-Manifest.json'
DEST = '/Game/Art/LobbyRestart/DimensionalPass'
CANVASES = dict(Monument=(160,200), Library=(112,128), Equipment=(144,128),
                Merchant=(160,144), Chest=(80,64), Portal=(96,160),Canopy=(168,192))
EVIDENCE = PROJECT/'Saved/Validation/DimensionalPass-20261009/CanopyNativeRenderedImport/Import-Report.json'
CANOPY_CONTRACT=ART.parent/'Canopy-Integration-Contract.json'


def require(condition, message):
    if not condition: raise ValueError(message)


def hashed(path):
    return {'path':str(path.resolve()), 'sha256':hashlib.sha256(path.read_bytes()).hexdigest()}


def json_read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def project_path(value):
    require(isinstance(value,str) and value, 'Missing input path')
    path=Path(value)
    return (path if path.is_absolute() else PROJECT/path).resolve()


def check_hash(path, expected, label):
    require(isinstance(expected,str) and len(expected)==64 and all(c in '0123456789abcdef' for c in expected), label+': invalid SHA256')
    actual=hashed(path)
    require(actual['sha256']==expected, label+': SHA256 mismatch')
    return actual


def pair_equal(actual, expected, tolerance=1e-6):
    return (isinstance(actual,list) and len(actual)==2 and
            all(isinstance(v,(int,float)) and math.isfinite(v) for v in actual) and
            max(abs(a-b) for a,b in zip(actual,expected))<=tolerance)


def inspect_rgba_png(path, expected):
    """Read-only native PNG decode with stdlib, also usable in embedded Python.

    No Pillow dependency, image mutation, recompression or output image exists.
    Strict RGBA8/noninterlaced input is the direct native FColor capture format.
    """
    raw=path.read_bytes()
    require(raw[:8]==b'\x89PNG\r\n\x1a\n', 'Invalid PNG signature: '+str(path))
    offset=8;parts=[];header=None;ended=False
    while offset<len(raw):
        require(offset+12<=len(raw), 'Truncated PNG chunk')
        length=struct.unpack('>I',raw[offset:offset+4])[0]
        kind=raw[offset+4:offset+8];end=offset+8+length
        require(end+4<=len(raw), 'Truncated PNG data')
        content=raw[offset+8:end]
        crc=struct.unpack('>I',raw[end:end+4])[0]
        require(zlib.crc32(kind+content)&0xffffffff==crc, 'PNG CRC mismatch')
        if kind==b'IHDR':
            require(header is None and length==13, 'Invalid/duplicate PNG header')
            header=struct.unpack('>IIBBBBB',content)
        elif kind==b'IDAT': parts.append(content)
        elif kind==b'IEND':
            require(length==0 and end+4==len(raw), 'PNG trailing data/invalid end')
            ended=True;break
        offset=end+4
    require(header is not None and ended and parts, 'Incomplete PNG')
    width,height,depth,color,compression,filters,interlace=header
    require((width,height)==tuple(expected), 'Actual PNG canvas differs: '+str(path))
    require((depth,color,compression,filters,interlace)==(8,6,0,0,0), 'Requires clean noninterlaced RGBA8 native PNG')
    stride=width*4;expected_bytes=(stride+1)*height
    decoder=zlib.decompressobj()
    decoded=decoder.decompress(b''.join(parts),expected_bytes+1)
    require(decoder.eof and not decoder.unused_data and len(decoded)==expected_bytes, 'Invalid/oversized native PNG raster')
    previous=bytearray(stride);rows=[]
    for y in range(height):
        start=y*(stride+1);mode=decoded[start];row=bytearray(decoded[start+1:start+1+stride])
        require(mode in range(5), 'Invalid PNG row filter')
        for i in range(stride):
            a=row[i-4] if i>=4 else 0;b=previous[i];c=previous[i-4] if i>=4 else 0
            if mode==1:predict=a
            elif mode==2:predict=b
            elif mode==3:predict=(a+b)//2
            elif mode==4:
                p=a+b-c;pa,pb,pc=abs(p-a),abs(p-b),abs(p-c)
                predict=a if pa<=pb and pa<=pc else b if pb<=pc else c
            else:predict=0
            row[i]=(row[i]+predict)&255
        rows.append(row);previous=row
    transparent=opaque=partial=transparent_rgb_max=0
    lo=[width,height];hi=[-1,-1]
    for y,row in enumerate(rows):
        for x in range(width):
            r,g,b,a=row[x*4:x*4+4]
            if a==0:
                transparent+=1;transparent_rgb_max=max(transparent_rgb_max,r,g,b)
            else:
                opaque+=a==255;partial+=a!=255
                lo=[min(lo[0],x),min(lo[1],y)];hi=[max(hi[0],x),max(hi[1],y)]
    corners=all(rows[y][x*4+3]==0 for x,y in [(0,0),(width-1,0),(0,height-1),(width-1,height-1)])
    margins=[lo[0],lo[1],width-1-hi[0],height-1-hi[1]]
    require(opaque>0 and transparent>0 and corners and min(margins)>0, 'Native PNG lacks complete art with genuine transparent margins')
    require(partial==0 and transparent_rgb_max==0, 'Native PNG has partial alpha or nonzero RGB under alpha0; no automatic cleanup is permitted')
    return dict(actual_dimensions=[width,height],format='RGBA8',transparent_pixels=transparent,opaque_pixels=opaque,
                partial_alpha_pixels=partial,transparent_rgb_max=transparent_rgb_max,
                four_corners_transparent=corners,alpha_bounds_exclusive=lo+[hi[0]+1,hi[1]+1],
                transparent_margins_left_top_right_bottom=margins,
                source_pixels_modified=False)


def validate_manifest(path=MANIFEST):
    require(path.resolve()==MANIFEST.resolve(), 'Only the designated reviewed manifest is supported')
    data=json_read(path)
    require(data.get('schema_version')==1, 'Unknown native render manifest schema')
    require(data.get('reviewed_for_import') is True, 'Manifest has not been reviewed for optional import')
    require(isinstance(data.get('review_note'),str) and data['review_note'].strip(), 'Missing actual capture inspection note')
    entries=data.get('textures')
    require(isinstance(entries,list) and len(entries)==len(CANVASES), 'Manifest must contain the complete reviewed native family')
    require({e.get('name') for e in entries}==set(CANVASES), 'Missing/duplicate/unexpected native family')
    inputs={'manifest':hashed(path)}
    contract=json_read(CANOPY_CONTRACT)
    require(contract.get('pass_scope')=='seventh_canopy_only','Missing bounded canopy integration contract')
    require(contract.get('status')!='REJECTED_BY_USER','Canopy construction guide was rejected; no canopy import is authorized')
    require([entry for entry in entries if entry['name']!='Canopy']==contract.get('preserved_six_manifest_entries'),
            'Existing six approved native manifest entries were changed or reordered')
    inputs['canopy_integration_contract']=hashed(CANOPY_CONTRACT)
    for preserved in contract['preserved_six_files']:
        item=project_path(preserved['path'])
        require(item.stat().st_size==preserved['bytes'],'Existing approved native file size changed: '+str(item))
        check_hash(item,preserved['sha256'],'Preserved native file')
    prepared=[]
    for entry in entries:
        name=entry['name'];canvas=CANVASES[name]
        # A new selected-family capture must not overwrite the six historical
        # entries or substitute its aggregate report for their original proof.
        capture_path=project_path(entry.get('capture_report',data['capture_report']))
        capture_sha=entry.get('capture_report_sha256',data['capture_report_sha256'])
        inputs[name+'_capture_report']=check_hash(capture_path,capture_sha,name+' actual capture report')
        capture=json_read(capture_path)
        require(capture.get('passed') is True and capture.get('native_render_no_downsampling') is True and
                capture.get('antialiasing_motionblur_bloom_disabled') is True, name+': actual capture report failed native raster scope')
        records=capture.get('families',[])
        require(records and len({r.get('family') for r in records})==len(records) and
                {r.get('family') for r in records}<=set(CANVASES), name+': capture report has duplicate or unknown families')
        require(sum(r.get('family')==name for r in records)==1, name+': capture report does not prove this selected family')
        require(entry.get('reviewed') is True, name+': image not marked inspected')
        require(pair_equal(entry.get('native_dimensions'),canvas,0), name+': manifest canvas differs')
        file=Path(entry['file']);png=(file if file.is_absolute() else ART/file).resolve()
        require(png.is_relative_to(ART.resolve()), name+': prepared PNG must stay inside NativeRendered')
        inputs[name+'_prepared_png']=check_hash(png,entry['sha256'],name+' prepared PNG')
        metadata_path=project_path(entry['capture_metadata'])
        inputs[name+'_capture_metadata']=check_hash(metadata_path,entry['capture_metadata_sha256'],name+' capture metadata')
        metadata=json_read(metadata_path)
        report_record=next(r for r in records if r['family']==name)
        require(metadata==report_record, name+': per-family metadata differs from actual aggregate report')
        require(metadata.get('family')==name and metadata.get('passed') is True and
                metadata.get('readback_succeeded') is True and metadata.get('png_saved') is True and
                metadata.get('capture_frame_contains_all_mesh_vertices') is True, name+': capture did not preserve complete geometry')
        require(pair_equal(metadata.get('native_dimensions'),canvas,0), name+': captured native canvas differs')
        require(metadata.get('capture_camera_pitch_yaw_roll')==[-50,-45,0] and
                abs(metadata.get('world_units_per_native_pixel',0)-2.34375)<=1e-8 and
                abs(metadata.get('orthographic_width',0)-canvas[0]*2.34375)<=1e-6, name+': capture camera or native density differs')
        guide=PROJECT/'ArtSource/LobbyRestart/DimensionalPass/Guides'/f'{name}-Projection{canvas[0]}x{canvas[1]}.json'
        inputs[name+'_guide']=check_hash(guide,entry['guide_sha256'],name+' guide')
        guide_data=json_read(guide);pivot=guide_data['ground_center_native'];uv=guide_data['ground_center_uv']
        require(pair_equal(entry.get('ground_pivot_native'),pivot) and pair_equal(entry.get('ground_pivot_uv'),uv), name+': manifest pivot differs from actual fixed guide')
        require(pair_equal(metadata.get('ground_center_native'),pivot) and pair_equal(metadata.get('ground_center_uv'),uv), name+': actual capture pivot differs from guide')
        original=project_path(metadata['png']);inputs[name+'_actual_capture_png']=hashed(original)
        require(inputs[name+'_actual_capture_png']['sha256']==entry['sha256'], name+': prepared PNG is not an unchanged copy of the actual capture')
        stats=inspect_rgba_png(png,canvas)
        for field in ('transparent_pixels','opaque_pixels','partial_alpha_pixels','transparent_rgb_max','four_corners_transparent','alpha_bounds_exclusive','transparent_margins_left_top_right_bottom'):
            require(stats[field]==metadata.get(field), name+': decoded PNG statistics disagree with actual capture metadata: '+field)
        asset=DEST+'/T_DimensionalNative'+name
        require('asset' not in entry or entry['asset']==asset, name+': destination override refused')
        prepared.append(dict(name=name,png=str(png),asset=asset,sha256=entry['sha256'],native_dimensions=list(canvas),
                             ground_pivot_native=pivot,ground_pivot_uv=uv,png_inspection=stats))
    return prepared,inputs,data['review_note']


def resident_observation(texture):
    result={'scope':'Blueprint resource/resident size observation only; NOT UTexture2D::GetImportedSize proof'}
    try:
        x=getattr(texture,'blueprint_get_size_x',None) or getattr(texture,'get_size_x',None)
        y=getattr(texture,'blueprint_get_size_y',None) or getattr(texture,'get_size_y',None)
        require(callable(x) and callable(y), 'Blueprint resident-size API unavailable')
        result['observed_dimensions']=[int(x()),int(y())]
        result['method']='Blueprint_GetSizeX/Blueprint_GetSizeY'
    except Exception as error:
        result.update(observed_dimensions=None,error=str(error))
    return result


def import_prepared(unreal, prepared, report):
    selected={entry['name'] for entry in prepared}
    protected=[PROJECT/'Content/Art/LobbyRestart/DimensionalPass'/(name+'.uasset')
               for name in ('M_DimensionalSprite','M_DimensionalNativeSprite','M_DimensionalFurniture')]
    protected += [PROJECT/'Content/Art/LobbyRestart/DimensionalPass'/('T_Dimensional'+name+'.uasset') for name in CANVASES]
    protected += [PROJECT/'Content/Maps/LobbyRestart.umap']
    protected += [PROJECT/'Content/Art/LobbyRestart/DimensionalPass'/('T_DimensionalNative'+name+'.uasset')
                  for name in CANVASES if name not in selected]
    protected += [ART/entry['file'] for entry in json_read(MANIFEST)['textures']]
    protected += [PROJECT/'Content/Art/LobbyRestart/ApprovedConcept'/(name+'.uasset')
                  for name in ('T_ApprovedMerchantWood64','T_ApprovedMerchantCloth64','T_ApprovedStoneFaces64')]
    before={str(p):hashed(p)['sha256'] if p.is_file() else None for p in protected}
    report['protected_assets_before']=before
    # Resolve enum/settings before any import mutation. Every destination below
    # is computed from the fixed family whitelist, never supplied by metadata.
    settings=dict(filter=unreal.TextureFilter.TF_NEAREST,
                  lod_group=unreal.TextureGroup.TEXTUREGROUP_UI,
                  mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                  compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
                  srgb=True,never_stream=True,compression_no_alpha=False,
                  address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP,
                  power_of_two_mode=unreal.TexturePowerOfTwoSetting.NONE,
                  resize_during_build_x=0,resize_during_build_y=0,max_texture_size=0,lod_bias=0,
                  downscale=unreal.PerPlatformFloat(default=1.))
    tasks=[]
    for entry in prepared:
        task=unreal.AssetImportTask()
        for key,value in dict(filename=entry['png'],destination_path=DEST,
                              destination_name='T_DimensionalNative'+entry['name'],automated=True,
                              replace_existing=True,save=False).items():task.set_editor_property(key,value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for entry,task in zip(prepared,tasks):
        actual_paths=list(task.get_editor_property('imported_object_paths'))
        require(actual_paths and all(p.split('.')[0]==entry['asset'] for p in actual_paths), entry['name']+': import output escaped the fixed destination')
        texture=unreal.load_asset(entry['asset'])
        require(isinstance(texture,unreal.Texture2D), entry['name']+': imported object is not Texture2D')
        for key,value in settings.items():texture.set_editor_property(key,value)
        require(all(texture.get_editor_property(k)==value for k,value in settings.items() if k!='downscale'),entry['name']+': texture settings readback mismatch')
        require(abs(texture.get_editor_property('downscale').get_editor_property('default')-1)<=1e-8,entry['name']+': texture build downscale differs')
        require(unreal.EditorAssetLibrary.save_loaded_asset(texture),entry['name']+': new texture save failed')
        entry['imported_object_paths']=actual_paths
        entry['settings_readback_passed']=True
        entry['resident_size_observation']=resident_observation(texture)
        entry['actual_cpp_get_imported_size']={'verified':False,'scope':'Pending chosen sprite runtime UTexture2D::GetImportedSize comparison; PNG dimensions or a compiling32px resident placeholder are not substituted'}
    after={str(p):hashed(p)['sha256'] if p.is_file() else None for p in protected}
    report['protected_assets_after']=after
    require(before==after,'Existing sprite material or historical texture asset changed during import')
    report.update(import_executed=True,import_scope_passed=True,
                  existing_material_and_historical_assets_unchanged=True,
                  runtime_imported_size_proof_pending=True,
                  activation_performed=False,
                  runtime_visual_or_gameplay_acceptance=False)


def main():
    report=dict(scope='Optional explicitly selected import from the complete reviewed native family. No camera/CPP/map/material/surface/source-image edits or runtime activation.',
                manifest=str(MANIFEST),native_png_validation_passed=False,import_executed=False,
                import_scope_passed=False,runtime_imported_size_proof_pending=True,
                runtime_visual_or_gameplay_acceptance=False,failures=[])
    try:
        entries,inputs,note=validate_manifest()
        report.update(native_png_validation_passed=True,input_hashes=inputs,review_note=note,textures=entries)
        try:
            import unreal
        except ImportError:
            unreal=None
        selected=['Canopy'] if 'Canopy' in CANVASES else list(CANVASES)
        if '--only' in sys.argv:
            start=sys.argv.index('--only')+1
            selected=[]
            for arg in sys.argv[start:]:
                if arg.startswith('--'):break
                selected.extend(arg.split(','))
        if unreal is not None:
            import re
            match=re.search(r'(?:^|\s)-NativeDimensionalImportOnly=([A-Za-z,]+)(?:\s|$)',unreal.SystemLibrary.get_command_line())
            if match:selected=match.group(1).split(',')
        require(selected and len(set(selected))==len(selected) and set(selected)<=set(CANVASES),'Missing/duplicate/unknown selected native import family')
        require(not ('Canopy' in CANVASES and set(selected)-{'Canopy'}),'This canopy pass preserves all six approved native assets; only Canopy may be imported')
        report.update(selected_import_families=selected,preserved_native_families=[n for n in CANVASES if n not in selected])
        validate_only='--validate-only' in sys.argv or (unreal is not None and '-NativeDimensionalValidateOnly' in unreal.SystemLibrary.get_command_line())
        if not validate_only:
            require(unreal is not None,'Import requires an already running Unreal Python session; this script never starts one. Use --validate-only for external inspection.')
            import_prepared(unreal,[e for e in entries if e['name'] in selected],report)
        else:report['validation_only']=True
    except Exception as error:
        report['failures'].append(type(error).__name__+': '+str(error))
    EVIDENCE.parent.mkdir(parents=True,exist_ok=True)
    EVIDENCE.write_text(json.dumps(report,indent=2,allow_nan=False)+'\n',encoding='utf-8')
    summary=json.dumps(dict(native_png_validation_passed=report['native_png_validation_passed'],import_executed=report['import_executed'],
                            import_scope_passed=report['import_scope_passed'],failures=report['failures'],evidence=str(EVIDENCE)),indent=2)
    print(summary)
    if report['failures']:raise RuntimeError('Native dimensional import refused/failed; see Saved import evidence')


if __name__=='__main__':
    main()
