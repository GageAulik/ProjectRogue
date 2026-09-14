"""Reproducible CC0 sound edit recipes; originals and source hashes stay intact."""
from pathlib import Path
import sys, json, hashlib
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'.tools/audio'))
import numpy as np
import soundfile as sf

BASE=ROOT/'AudioSource/Combat'
SR=44100
RECIPES=[]

def clip(pattern, seconds=None, speed=1., gain=1., reverse=False):
    files=list((BASE/'Originals').rglob(pattern))
    assert len(files)==1,(pattern,files)
    source=files[0]
    samples,sr=sf.read(source,always_2d=True)
    samples=samples.mean(axis=1)
    if seconds: samples=samples[int(seconds[0]*sr):int(seconds[1]*sr)]
    active=np.flatnonzero(np.abs(samples)>.002)
    assert len(active),pattern
    samples=samples[max(0,active[0]-int(.006*sr)):min(len(samples),active[-1]+int(.025*sr))]
    if reverse: samples=samples[::-1]
    samples=np.interp(np.arange(max(1,int(len(samples)*SR/sr/speed)))*sr*speed/SR,np.arange(len(samples)),samples)
    fade=min(int(.012*SR),len(samples)//5)
    samples[:fade]*=np.linspace(0,1,fade)
    samples[-fade:]*=np.linspace(1,0,fade)
    peak=float(np.max(np.abs(samples)))
    samples=samples/max(peak,.01)*gain
    info=dict(source=source.relative_to(BASE).as_posix(),source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),crop=seconds,speed=speed,gain=gain,reverse=reverse)
    return samples,info

def write(name, layers, duration=None, peak=.70):
    n=max(int(delay*SR)+len(data[0]) for delay,data in layers)
    samples=np.zeros(n)
    for delay,(data,_) in layers:
        start=int(delay*SR);samples[start:start+len(data)]+=data
    if duration and len(samples)>int(duration*SR):
        samples=samples[:int(duration*SR)]
        fade=min(int(.06*SR),len(samples)//5); samples[-fade:]*=np.linspace(1,0,fade)
    samples-=np.mean(samples)
    samples*=peak/max(float(np.max(np.abs(samples))),.001)
    target=BASE/'Processed'/f'S_{name}.wav'
    target.parent.mkdir(exist_ok=True,parents=True)
    sf.write(target,samples,SR,subtype='PCM_16')
    check,rate=sf.read(target)
    assert rate==SR and np.isfinite(check).all() and np.max(np.abs(check))<.9
    RECIPES.append(dict(name='S_'+name,file=target.relative_to(BASE).as_posix(),asset='/Game/Audio/Combat/S_'+name,duration=round(len(check)/SR,4),peak=round(float(np.max(np.abs(check))),4),rms=round(float(np.sqrt(np.mean(check**2))),4),sha256=hashlib.sha256(target.read_bytes()).hexdigest(),layers=[dict(delay=d,**i) for d,(_,i) in layers]))

def main():
    for i,k in enumerate((1,3,7),1):
        write(f'Sword_{i:02}',[(0,clip(f'sword.{k}.ogg',speed=1.2))],.6)
    for i,k in enumerate(('swish_2.wav','swish_3.wav'),1):
        write(f'Spear_{i:02}',[(0,clip(k,speed=1.15))],.45)
    write('Bow_01',[(0,clip('Bow.wav'))],.5)
    for i,k in enumerate((1,3,5),1):
        write(f'SwordImpact_{i:02}',[(0,clip(f'sword_clash.{k}.ogg',gain=.45)),(0,clip('chop.ogg',gain=.7))],.45)
    write('SpearImpact_01',[(0,clip('impactWood_medium_001.ogg')),(0,clip('knifeSlice.ogg',gain=.25))],.35)
    write('ArrowImpact_01',[(0,clip('impactWood_light_000.ogg'))],.3)
    write('Staff_01',[(0,clip('magical_6_0.ogg',speed=1.25))],.7)
    write('ArcaneImpact_01',[(0,clip('magical_2.ogg',speed=1.7))],.6)
    write('WolfBite_01',[(0,clip('wolf_monster_6.mp3',seconds=(.08,.52),speed=1.15,gain=.4)),(0,clip('chop.ogg',gain=.75))],.4)
    write('PackwardenArrival',[(0,clip('wolf_monster_6.mp3',speed=.90))],1.5)
    write('EarthsplitterImpact',[(0,clip('impactMining_002.ogg',speed=.78,gain=1)),(.035,clip('Earth Element Magic Spell_3.ogg',speed=1.5,gain=.48)),(0,clip('impactMetal_heavy_001.ogg',speed=.85,gain=.45))],.8)
    write('EliteBulwarkWarn',[(0,clip('sword_clash.9.ogg',speed=.75)),(.14,clip('impactMetal_heavy_000.ogg',gain=.6))],.75)
    write('EliteFissureWarn',[(0,clip('Earth Element Magic Spell_3.ogg',speed=2.2)),(0,clip('impactMining_000.ogg',speed=.8,gain=.8))],.85)
    write('EliteRallyWarn',[(0,clip('impactBell_heavy_000.ogg',speed=1.05)),(.22,clip('impactBell_heavy_000.ogg',speed=1.18,gain=.8))],1.)
    write('WardenArrival',[(0,clip('magical_4.ogg',speed=.72,gain=.65)),(0,clip('impactBell_heavy_003.ogg',speed=.7))],1.9)
    write('WardenPhase',[(0,clip('magical_7_0.ogg',speed=.82))],1.2)
    write('WardenSealWarn',[(0,clip('magical_1_0.ogg',speed=1.4))],.85)
    write('WardenTitheWarn',[(0,clip('magical_3.ogg',speed=1.5))],.85)
    write('WardenWakeWarn',[(0,clip('magical_5.ogg',speed=1.35,reverse=True))],.85)
    write('AsterionArrival',[(0,clip('mino1.wav',seconds=(.55,1.25),speed=.8)),(.12,clip('impactBell_heavy_002.ogg',speed=.85,gain=.5))],1.2)
    write('AsterionChargeWarn',[(0,clip('mino1.wav',seconds=(3.65,4.45),speed=.9))],.85)
    write('AsterionStompWarn',[(0,clip('impactMining_003.ogg',speed=.65)),(.22,clip('impactMining_003.ogg',speed=.65))],.8)
    write('AsterionDefeated',[(0,clip('mino1.wav',seconds=(1.9,2.95),speed=.75)),(.2,clip('impactWood_heavy_003.ogg',speed=.75,gain=.6))],1.6)
    (BASE/'processed.json').write_text(json.dumps(dict(sample_rate=SR,format='mono PCM16 WAV',recipes=RECIPES),indent=2),encoding='utf-8')
    print('\n'.join(f"{r['name']} {r['duration']:.2f}s" for r in RECIPES))

if __name__=='__main__':main()
