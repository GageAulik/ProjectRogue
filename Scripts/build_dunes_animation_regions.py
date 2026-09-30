"""Emit runtime crop metadata from measured unchanged source sheets (no image edits)."""
from pathlib import Path
import hashlib
import json

root = Path(__file__).resolve().parents[1]
source = root / 'ArtSource/AshenDunes/Animation'
document = json.loads((source / 'Measurements.json').read_text())
sheets = document['sheets']
names = ['DuneHoplite', 'SandScorpion', 'EmberLamia', 'BronzeSentinel',
         'SandboundShade', 'SpearCommander', 'ScorpionKing', 'OracleLamia',
         'BronzeGuardian', 'Talos']
assert {s['name'] for s in sheets} == set(names), 'All ten measured sheets are required'
contact = root / 'ArtSource/AshenDunes/ContactMelee/Measurements.json'
if contact.is_file():
    contact_sheets = json.loads(contact.read_text())['sheets']
    for sheet in contact_sheets:
        sheet['name'] = sheet['name'].removesuffix('Melee') + 'Melee'
        sheet['sourceDirectory'] = 'ContactMelee'
    sheets += contact_sheets

def f(value):
    return f'{float(value):.8f}f'

lines = ['#pragma once', '#include "CoreMinimal.h"',
         '// Generated from unchanged-source Measurements.json by build_dunes_animation_regions.py.',
         'namespace RogueDunesAnimation {',
         'struct FFrame { float X,Y,W,H,PivotX,PivotY,MinX,MinY,MaxX,MaxY,NativeFacing; };',
         'struct FSheet { const TCHAR* Name; float Width,Height,Budget,StandingFraction,NativeFacing; int32 Count; const FFrame* Frames; };']
for s in sheets:
    directory = source if s.get('sourceDirectory') != 'ContactMelee' else contact.parent
    path = directory / s['file']
    assert hashlib.sha256(path.read_bytes()).hexdigest() == s['sha256'], path
    count = 24 if s['name'] == 'Talos' else 4 if s['name'].endswith('Melee') else 16
    assert len(s['frames']) == count
    lines.append(f'inline constexpr FFrame {s["name"]}Frames[]={{')
    for frame in s['frames']:
        x,y,w,h = frame['rect']
        assert x>=0 and y>=0 and x+w<=s['width'] and y+h<=s['height']
        assert [w,h] == s['canvas'], 'Animated canvas dimensions must remain constant'
        assert frame.get('foreignAlphaPixelsAfterClip',0) == 0
        values = frame['rect'] + frame['pivot'] + frame['alphaBounds'] + [frame.get('nativeFacing',s['nativeFacing'])]
        lines.append('    {' + ','.join(map(f,values)) + '},')
    lines.append('};')
lines.append('inline constexpr FSheet Sheets[]={')
for s in sheets:
    values = [s['width'],s['height'],s['budget'],s['standingFraction'],s['nativeFacing']]
    lines.append('    {TEXT("'+s['name']+'"),'+','.join(map(f,values))+','+str(len(s['frames']))+','+s['name']+'Frames},')
lines += ['};','}']
(root/'Source/ProjectRogue/RogueDunesAnimationData.h').write_text('\n'.join(lines)+'\n')
print(f'Wrote {len(sheets)} sheets / {sum(len(s["frames"]) for s in sheets)} measured frames; all source hashes verified.')
