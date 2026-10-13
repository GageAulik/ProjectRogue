"""Snapshot/check live player files and protected art for isolated UI reviews."""
from pathlib import Path
import os, json, hashlib, sys

project = Path(__file__).resolve().parents[1]
evidence = project / 'Saved/Validation/UIOverhaul-20261013'
supplemental = sys.argv[1].startswith('supplement-')
action = sys.argv[1].removeprefix('supplement-')
baseline = evidence / ('ProtectedStateSupplementBefore.json' if supplemental else 'ProtectedStateBefore.json')

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def inventory():
    roots = [project/'Saved', project/'Packaged/Windows/ProjectRogue/Saved',
             Path(os.environ['LOCALAPPDATA'])/'ProjectRogue/Saved']
    files = set()
    if supplemental:
        # LOCALAPPDATA can point into the tool sandbox; also protect the real
        # desktop user's profile, plus art/data omitted from the first baseline.
        roots = [Path(os.environ['USERPROFILE'])/'AppData/Local/ProjectRogue/Saved']
    for root in roots:
        for sub in ['SaveGames', 'Reports', 'PlaytestReports', 'Config', 'Telemetry'] if supplemental else ['SaveGames', 'Reports', 'PlaytestReports', 'Config']:
            folder = root/sub
            if folder.exists():
                files.update(p for p in folder.rglob('*') if p.is_file())
    # Current character, lobby and power art are excluded from this UI replacement.
    protected_art = ['Content/Art/MainMenu'] if supplemental else ['Content/Art/Characters20261012','Content/Art/LobbyRestart','Content/Art/ClassicUI','Content/Art/Mastery']
    for relative in protected_art:
        files.update(p for p in (project/relative).rglob('*') if p.is_file())
    if supplemental:
        for root in [project/'Saved', project/'Packaged/Windows/ProjectRogue/Saved']:
            files.update(p for p in (root/'Telemetry').rglob('*') if p.is_file())
    return {str(p.resolve()): {'sha256':digest(p),'bytes':p.stat().st_size}
            for p in sorted(files)}

current = inventory()
if action == 'snapshot':
    if baseline.exists():
        raise SystemExit('Baseline exists; check it instead of replacing it.')
    evidence.mkdir(parents=True, exist_ok=True)
    baseline.write_text(json.dumps(current, indent=2)+'\n')
    print(json.dumps({'baseline':str(baseline),'protected_files':len(current)}))
elif action == 'check':
    before = json.loads(baseline.read_text())
    differences = [p for p in sorted(before.keys() | current.keys()) if before.get(p)!=current.get(p)]
    report = {'protected_files_before':len(before),'protected_files_now':len(current),'differences':differences}
    (evidence/('ProtectedStateSupplementAfter.json' if supplemental else 'ProtectedStateAfter.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))
    raise SystemExit(bool(differences))
else:
    raise SystemExit('Use snapshot, check, supplement-snapshot, or supplement-check')
