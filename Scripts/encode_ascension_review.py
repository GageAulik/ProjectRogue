"""Encode verified real-game frame sequences and a local browsable review index."""
import argparse, html, json, shutil, subprocess
from pathlib import Path

p=argparse.ArgumentParser();p.add_argument('folder',type=Path)
p.add_argument('--override',type=Path,action='append',default=[])
p.add_argument('--output',type=Path)
a=p.parse_args()
root=a.folder.resolve();report=json.loads((root/'Report.json').read_text(encoding='utf-8-sig'))
destination=(a.output or root).resolve();destination.mkdir(parents=True,exist_ok=True)
previous_path=destination/'Manifest.json'
previous=json.loads(previous_path.read_text(encoding='utf-8')) if previous_path.is_file() else {}
previous_clips={c['id']:c for c in previous.get('clips',[])}
ffmpeg=Path(__file__).resolve().parents[1]/'.tools/animation/imageio_ffmpeg/binaries/ffmpeg-win-x86_64-v7.1.exe'
assert ffmpeg.is_file()
clips={clip['id']:(clip,root) for clip in report.get('clips',[])}
reports=[str(root/'Report.json')]
assert report.get('failures',0)==0,('Capture checks failed',str(root))
ui_root=root
for override in a.override:
    source=override.resolve();replacement=json.loads((source/'Report.json').read_text(encoding='utf-8-sig'))
    assert replacement.get('failures',0)==0,('Replacement capture checks failed',str(source))
    for clip in replacement.get('clips',[]):
        assert clip['id'] in clips,('Unexpected replacement branch',clip['id'])
        clips[clip['id']]=(clip,source)
    reports.append(str(source/'Report.json'))
    if len(list(source.glob('UI-*.png')))==12:ui_root=source
cards=[]
manifest=[]
for clip,source in clips.values():
    name=clip['id'].removeprefix('PowerAscension.')
    frames=sorted(source.glob(name+'-*.png'))
    if not frames:
        frames=sorted((source/name).glob('*.png'))
    assert len(frames)==61,(name,len(frames))
    listing=destination/(name+'.frames.txt')
    listing.write_text(''.join("file '"+f.as_posix().replace("'","'\\''")+"'\nduration 0.0833333333\n" for f in frames),encoding='utf-8')
    output=destination/(name+'.mp4')
    # Run folders are immutable. Keep already encoded unchanged branch evidence.
    if not (output.is_file() and previous_clips.get(clip['id'],{}).get('source_report')==str(source/'Report.json')):
        subprocess.run([str(ffmpeg),'-hide_banner','-loglevel','error','-y','-f','concat','-safe','0','-i',str(listing),
            '-r','12','-c:v','libx264','-crf','20','-pix_fmt','yuv420p','-movflags','+faststart',str(output)],check=True)
    assert output.stat().st_size>1024
    manifest.append({'id':clip['id'],'source_report':str(source/'Report.json'),'video':output.name,
                     'frames':len(frames),'actual_damage':clip.get('actual_damage',0)})
    cards.append(f'<article><h2>{html.escape(name)}</h2><video controls preload="none" loop src="{html.escape(output.name)}"></video>'
        f'<p>5 seconds at normal gameplay zoom. Observed damage: {clip.get("actual_damage",0):.1f}.</p></article>')
shots=sorted(ui_root.glob('UI-*.png'))
if destination!=ui_root:
    for shot in shots:shutil.copy2(shot,destination/shot.name)
ui=''.join(f'<article><h2>{html.escape(f.stem)}</h2><a href="{html.escape(f.name)}"><img loading="lazy" src="{html.escape(f.name)}"></a></article>' for f in shots)
page='''<!doctype html><meta charset="utf-8"><title>Power Evolutions review</title>
<style>body{margin:32px;background:#10191d;color:#ebdfc6;font:16px system-ui}h1{color:#e3ba67}main{display:grid;grid-template-columns:repeat(auto-fit,minmax(440px,1fr));gap:24px}article{background:#1c282c;padding:16px;border:1px solid #715c37}h2{font-size:18px}video,img{width:100%}a{color:#e3ba67}</style>
<h1>Power Evolutions — gameplay review</h1><p>Actual offscreen editor rendering with an isolated profile. Fixed targets make attacks easy to inspect. These clips demonstrate delivery and appearance, not full-run balance or survival.</p><main>'''+''.join(cards)+ui+'</main>'
(destination/'Review.html').write_text(page,encoding='utf-8')
(destination/'Manifest.json').write_text(json.dumps({'reports':reports,'clips':manifest,
    'ui_source':str(ui_root),'ui_screenshots':[s.name for s in shots]},indent=2),encoding='utf-8')
print(json.dumps({'clips':len(cards),'ui_screenshots':len(shots),'gallery':str(destination/'Review.html')}))
