"""Package measured authored poses and an offline review; never modify artwork."""
import base64, hashlib, json, math
from io import BytesIO
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parent
index=json.loads((ROOT/'Pose-Measurements.json').read_text())
registration_path=ROOT/'Preview-Registration.json'
registration=json.loads(registration_path.read_text()) if registration_path.exists() else {}
columns,rows=registration.get('grid',[4,6])
assert [columns,rows]==[4,6],'The preview has four poses in each of six existing animation states.'
names=['Atalanta','Hecate','Hoplite','Keiana']
states=['idle','move','attack','dodge','hit','death']
roles=['Archer','Caster','Hoplite','Wolf']
notes=['Auburn braid, fitted green chiton, bronze archery gear.',
       'Silver hair, bare midriff, split silk, suspended feet.',
       'Aged bronze, burgundy crest, shield carried forward.',
       'Natural wolf anatomy, amber eyes, sword held by its handle.']
ground={'Atalanta':[263,513,770,1016,1273,1515],
        'Hecate':[278,530,796,1048,1305,1537],
        'Hoplite':[253,504,767,1003,1251,1499],
        'Keiana':[251,486,754,1002,1239,1479]}
# Keep source-pixel body scale independent of sheet/cell width. Local offsets
# reproduce the existing anchors, and accommodate added inter-row padding.
ground_local={name:[value-row*256 for row,value in enumerate(values)] for name,values in ground.items()}
timings={'idle':[340,260,300,340], 'move':[140,140,140,140],
         'attack':[160,200,110,250], 'dodge':[110,110,120,230],
         'hit':[90,150,180,260], 'death':[200,230,260,1000]}


def revision_clip(name,state):
    """Use only measured, independently registered replacement art."""
    label=name+'-'+state.title()+'-Revision'
    source=ROOT/(label+'.png')
    if not source.exists() or label not in index:
        return None
    raw=source.read_bytes()
    digest=hashlib.sha256(raw).hexdigest()
    assert index[label]['source_sha256']==digest,f'Stale strip measurement: {label}'
    measure=json.loads((ROOT/index[label]['file']).read_text())
    assert measure['source_sha256']==digest,f'Stale strip measurement contents: {label}'
    with Image.open(BytesIO(raw)) as source_image:
        width,height=source_image.size
    assert measure['size']==[width,height],f'Strip measurement size mismatch: {label}'
    assert measure['grid']==[4,1] and len(measure['frames'])==4,f'{label}: expected a four-pose strip'
    setup=registration.get('clips',{}).get(label)
    assert setup is not None,f'{label}: review body scale and anchors in Preview-Registration.json before packaging'
    assert setup.get('source_sha256')==digest,f'{label}: review registration after artwork changes'
    logical_scale=float(setup['logical_scale'])
    assert math.isfinite(logical_scale) and logical_scale>0,f'{label}: invalid logical scale'
    frame_settings=setup['frame_anchor_overrides']
    frames=[]
    cell_width=width/4
    for col,f in enumerate(measure['frames']):
        assert f['index']==col,f'{label}: invalid frame ordering'
        l,t,r,b=f['source_crop']
        assert 0<=l<r<=width and 0<=t<b<=height,f'{label}: invalid source crop'
        anchor=frame_settings[str(col)]
        # Strip anchor overrides use local-cell x and absolute strip y.
        ax=col*cell_width+float(anchor['x'])
        ay=float(anchor['y'])
        assert math.isfinite(ax) and math.isfinite(ay),f'{label}: nonfinite anchor'
        frames.append({'x':l,'y':t,'w':r-l,'h':b-t,
                       'anchorX':ax-l,'anchorY':ay-t,
                       'durationMs':timings[state][col],'sourcePose':col,
                       'ownershipSpans':f['ownership_spans']})
    return {'src':source.name,'width':width,'height':height,'logicalScale':logical_scale,
            'sourceSha256':digest,'sourceCellSize':[width/4,height],
            'frames':frames,'fps':round(4000/sum(timings[state]),1),'loop':state in ['idle','move'],
            'note':'Four replacement poses with independently measured body scale and anchors. Preview timing only.'}


manifest={'title':'Character animation preview','status':'Concept preview — not in game',
 'generation':'Built-in image generation. Source sheets and all prompts preserved.',
 'note':'One facing direction · six motion studies each · approximate gameplay scale · preview timing only. Nothing has been imported into the game.',
 'characters':[]}
for name,role,note in zip(names,roles,notes):
    raw=(ROOT/f'{name}-Source.png').read_bytes()
    digest=hashlib.sha256(raw).hexdigest()
    assert digest==index[name]['source_sha256'],f'Stale measurement: {name}'
    measure=json.loads((ROOT/index[name]['file']).read_text())
    assert measure['source_sha256']==digest,f'Stale measurement contents: {name}'
    with Image.open(BytesIO(raw)) as source_image:
        width,height=source_image.size
    assert measure['size']==[width,height],f'Measurement dimensions differ from source: {name}'
    assert width>0 and height>0,f'{name}: invalid source dimensions'
    cell_width,cell_height=width/columns,height/rows
    assert measure.get('grid',[columns,rows])==[columns,rows],f'{name}: measurement grid mismatch'
    assert measure.get('cell_size',[cell_width,cell_height])==[cell_width,cell_height],f'{name}: cell size mismatch'
    assert len(measure['frames'])==columns*rows,f'{name}: expected 24 measured poses'
    setup=registration.get('characters',{}).get(name,{})
    if 'source_size' in setup:assert setup['source_size']==[width,height],f'{name}: source registration needs review after dimension change'
    if 'source_sha256' in setup:assert setup['source_sha256']==digest,f'{name}: source registration needs review after artwork change'
    body_scale=float(setup.get('source_body_scale',1))
    assert math.isfinite(body_scale) and body_scale>0,f'{name}: invalid source body scale'
    logical_scale=float(setup.get('logical_scale',registration.get('logical_scale',.17)))/body_scale
    assert math.isfinite(logical_scale) and logical_scale>0,f'{name}: invalid logical scale'
    local_x=float(setup.get('body_anchor_x',128))
    if (cell_width>=setup.get('wide_cell_minimum_width',float('inf')) or
            cell_width/cell_height>=setup.get('wide_cell_minimum_aspect_ratio',float('inf'))):
        local_x=float(setup.get('wide_cell_body_anchor_x',local_x))
    local_ground=setup.get('ground_local_y',ground_local[name])
    assert len(local_ground)==rows,f'{name}: ground_local_y must contain six offsets'
    source_ground=setup.get('ground_local_y_source')
    if source_ground is not None:assert len(source_ground)==rows,f'{name}: ground_local_y_source must contain six offsets'
    frame_overrides=setup.get('frame_anchor_overrides',{})
    char={'id':'StyxWolf' if name=='Keiana' else name,'name':name,'role':role,
          'src':f'{name}-Source.png','width':width,'height':height,'logicalScale':logical_scale,
          'poseGrid':[columns,rows],'sourceCellSize':[cell_width,cell_height],
          'sourceBodyScale':body_scale,
          'note':note,'sourceSha256':digest,'clips':{}}
    for row,state in enumerate(states):
        frames=[]
        for col in range(columns):
            pose=row*columns+col
            f=measure['frames'][pose]
            assert f['index']==pose,f'{name}: unexpected pose ordering'
            l,t,r,b=f['source_crop']
            assert 0<=l<r<=width and 0<=t<b<=height,f'{name}: invalid crop {pose}'
            anchor_local_y=float(local_ground[row])
            if row==3 and col==2 and name in ['Atalanta','Hoplite','Keiana']:
                anchor_local_y+=20 if name=='Atalanta' else 0
            if name=='Hecate' and row==5:
                anchor_local_y=[1556,1518,1522,1517][col]-5*256
            anchor_x=col*cell_width+local_x*body_scale
            anchor_y=row*cell_height+anchor_local_y*body_scale
            if 'body_anchor_x_source' in setup:anchor_x=col*cell_width+float(setup['body_anchor_x_source'])
            if source_ground is not None:anchor_y=row*cell_height+float(source_ground[row])
            override=frame_overrides.get(str(pose),{})
            if 'x' in override:anchor_x=col*cell_width+float(override['x'])
            if 'y' in override:anchor_y=row*cell_height+float(override['y'])
            assert math.isfinite(anchor_x) and math.isfinite(anchor_y),f'{name}: nonfinite anchor {pose}'
            frames.append({'x':l,'y':t,'w':r-l,'h':b-t,
              'anchorX':anchor_x-l,'anchorY':anchor_y-t,
              'durationMs':timings[state][col],'sourcePose':pose,
              'ownershipSpans':f['ownership_spans']})
        char['clips'][state]={'frames':frames,'fps':round(4000/sum(timings[state]),1),
                             'loop':state in ['idle','move'],
                             'note':'Four drawn poses. Timing is a visual study, separate from combat timing.'}
    for state in {'Hoplite':['move','attack','dodge','hit'],'Atalanta':['idle','attack']}.get(name,[]):
        replacement=revision_clip(name,state)
        if replacement is not None:char['clips'][state]=replacement
    manifest['characters'].append(char)
(ROOT/'manifest.json').write_text(json.dumps(manifest,separators=(',',':')),encoding='utf-8')
(ROOT/'manifest.js').write_text('window.CHARACTER_PREVIEW_MANIFEST='+json.dumps(manifest,separators=(',',':'))+';',encoding='utf-8')
offline=json.loads(json.dumps(manifest))
for char in offline['characters']:
    char['src']='data:image/png;base64,'+base64.b64encode((ROOT/char['src']).read_bytes()).decode('ascii')
    for clip in char['clips'].values():
        if clip.get('src'):
            clip['src']='data:image/png;base64,'+base64.b64encode((ROOT/clip['src']).read_bytes()).decode('ascii')
template=(ROOT/'Review.html').read_text(encoding='utf-8')
standalone=template.replace('<script src="manifest.js"></script>','<script>window.CHARACTER_PREVIEW_MANIFEST='+json.dumps(offline,separators=(',',':'))+';</script>')
(ROOT/'Character-Preview.html').write_text(standalone,encoding='utf-8')
print(json.dumps({'characters':len(manifest['characters']),'clips':24,'drawnPoses':96,'offlineBytes':len(standalone),'gameFilesChanged':False}))
