"""Summarize bounded real-combat comparisons without treating bot runs as win rates."""
import argparse
import json
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('--results', type=Path, nargs='+', required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
names = {'FallenHoplite': 'Fallen Hoplite', 'Hecate': 'Hecate', 'Atalanta': 'Atalanta', 'StyxWolf': 'Keiana'}
rows, failures, issues, starts = [], [], [], {}
for path in a.results:
    cases = json.loads(path.read_text(encoding='utf-8-sig'))
    if isinstance(cases, dict):
        cases = [cases]
    for case in cases:
        if case['Status'] != 'complete':
            failures.append({k: case.get(k) for k in ('Case', 'Status', 'Error', 'Report')})
            continue
        r = case['Result']
        start = r.get('start_snapshot', {})
        starts[(case['Character'], case['Seed'], case['Profile'])] = start
        snapshots = {s['label']: s for s in r.get('snapshots', [])}
        sources = sorted(r['damage_sources'], key=lambda s: s['damage'], reverse=True)
        total = r['actual_damage_dealt']
        if abs(sum(s['damage'] for s in sources) - total) > max(0.05, total * 1e-6):
            issues.append(case['Case'] + ': damage attribution sum mismatch')
        if r.get('comparison') != case['Profile']:
            issues.append(case['Case'] + ': profile mismatch')
        if r['starting_character_level'] != 25 or r['starting_quest_count'] != 0 or r['difficulty_ranks'] != 0:
            issues.append(case['Case'] + ': starting progression mismatch')
        if r['achievement_xp_bonus'] != 0 or r['diagnostic_life'] != 0:
            issues.append(case['Case'] + ': non-neutral quest bonus or diagnostic health')
        if r['invalid_choice_offers'] or r['invalid_acquisition_changes'] or r['maximum_power_slots'] > 6:
            issues.append(case['Case'] + ': illegal choice or power acquisition')
        if r['collected_scrolls'] != r['acquisition_choices']:
            issues.append(case['Case'] + ': scroll/choice mismatch')
        expected_points = 25 if case['Profile'] in ('Talents', 'Combined', 'Signature') else 0
        if start.get('talent_points_spent') != expected_points:
            issues.append(case['Case'] + ': unexpected talent allocation')
        if start.get('power_slots') != 0 or start.get('quest_count') != 0 or start.get('obols') != 0:
            issues.append(case['Case'] + ': non-neutral start')
        if r['max_tick_delta'] > 0.016668:
            issues.append(case['Case'] + ': fixed-step deviation')
        acquired = r.get('scroll_acquisitions', [])
        if len({s['power_id'] for s in acquired}) != len(acquired) or len({s['reward_id'] for s in acquired}) != len(acquired):
            issues.append(case['Case'] + ': duplicate power/reward')
        final = snapshots.get('final', {})
        row = {
            'case': case['Case'], 'character': names[case['Character']], 'character_id': case['Character'],
            'profile': case['Profile'], 'seed': case['Seed'], 'outcome': r['outcome'],
            'seconds': r['run_seconds'], 'level': r['level'], 'kills': r['kills'],
            'run_xp_lower_bound': final.get('inferred_run_xp'), 'scrolls': r['collected_scrolls'],
            'champions_defeated': r['defeated_scroll_champions'],
            'damage': total, 'damage_taken': r['actual_damage_taken'], 'healing': r['actual_healing'],
            'healing_sources': r['healing_sources'],
            'cause_of_death': r.get('damage_telemetry', {}).get('cause_of_death'),
            'categories': r.get('damage_telemetry', {}).get('categories'),
            'boss_first_seen': r['boss_first_seen_seconds'], 'boss_minimum_health': r['minimum_boss_health'],
            'talent_points_spent': start.get('talent_points_spent'),
            'signature_id': r.get('signature_id'), 'start_stats': start.get('stats'),
            'top_sources': [dict(s, share_percent=round(100*s['damage']/total, 2) if total else 0) for s in sources[:5]],
            'scroll_acquisitions': r.get('scroll_acquisitions'),
            'snapshots': [{k: s.get(k) for k in ('label', 'run_seconds', 'level', 'kills', 'inferred_run_xp',
                'collected_scrolls', 'health', 'actual_damage_dealt', 'actual_damage_taken')} for s in snapshots.values()],
            'raw_report': case['Report'],
        }
        rows.append(row)

def equipment_without_guids(snapshot, without_weapon=False):
    return [{k: v for k, v in item.items() if k != 'item_id'} for item in snapshot.get('equipment', [])
            if not without_weapon or item['slot'] != 0]

for character, seed in {(c, s) for c, s, _ in starts}:
    group = {profile: starts[(character, seed, profile)] for profile in ('Baseline', 'Gear', 'Talents', 'Combined', 'Signature')
             if (character, seed, profile) in starts}
    for left, right in (('Baseline', 'Talents'), ('Gear', 'Combined')):
        if left in group and right in group and equipment_without_guids(group[left]) != equipment_without_guids(group[right]):
            issues.append(f'{character}/{seed}: equipment differs between {left}/{right}')
    if 'Combined' in group and 'Signature' in group and equipment_without_guids(group['Combined'], True) != equipment_without_guids(group['Signature'], True):
        issues.append(f'{character}/{seed}: signature changed more than weapon')
    for profile in ('Combined', 'Signature'):
        if 'Talents' in group and profile in group and group['Talents']['talents'] != group[profile]['talents']:
            issues.append(f'{character}/{seed}: talent allocation differs in {profile}')

comparisons = []
for character in names:
    for seed in sorted({r['seed'] for r in rows}):
        group = {r['profile']: r for r in rows if r['character_id'] == character and r['seed'] == seed}
        if 'Baseline' not in group:
            continue
        baseline = group['Baseline']
        for profile, row in group.items():
            if profile == 'Baseline':
                continue
            checkpoints = []
            base_points = {s['label']: s for s in baseline['snapshots']}
            for s in row['snapshots']:
                if s['label'] not in ('minute_1', 'minute_5', 'minute_10') or s['label'] not in base_points:
                    continue
                b = base_points[s['label']]
                checkpoints.append({'label': s['label'], 'damage_ratio': s['actual_damage_dealt']/b['actual_damage_dealt'] if b['actual_damage_dealt'] else None,
                    'level_difference': s['level']-b['level'], 'kill_difference': s['kills']-b['kills']})
            comparisons.append({'character': names[character], 'seed': seed, 'profile': profile,
                'survival_seconds_difference': row['seconds']-baseline['seconds'],
                'matched_checkpoints': checkpoints})

report = {'method': 'Bounded fixed-step real-combat bot comparison. Single-seed results are directional, not human win rates. '
    'Do not compare unequal-duration total damage as DPS. Echo is included in original sources and cannot be split from existing telemetry. '
    'Delivery tags overlap; do not sum them. Full-flow policy prioritizes Stone Ward and Thornlash and cancels optional world interactions. '
    'Quest tracker is disabled to isolate gear/talents. Whole run XP is reconstructed from spent level costs and remainder.',
    'completed': len(rows), 'failed': len(failures), 'failures': failures, 'integrity_issues': issues,
    'rows': rows, 'comparisons': comparisons}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(report, indent=2), encoding='utf-8')
a.output.with_suffix('.profiles.json').write_text(json.dumps([
    {'character_id': character, 'seed': seed, 'profile': profile, 'start_snapshot': start}
    for (character, seed, profile), start in starts.items()], indent=2), encoding='utf-8')
table = ['| Character | Profile | Seed | Outcome | Seconds | Level | Kills | Scrolls | Damage taken | Healing |',
         '|---|---|---:|---|---:|---:|---:|---:|---:|---:|']
for r in rows:
    table.append(f"| {r['character']} | {r['profile']} | {r['seed']} | {r['outcome']} | {r['seconds']:.0f} | {r['level']} | {r['kills']} | {r['scrolls']} | {r['damage_taken']:.1f} | {r['healing']:.1f} |")
a.output.with_suffix('.md').write_text('\n'.join(table)+'\n', encoding='utf-8')
print(json.dumps({'completed': len(rows), 'failed': len(failures), 'integrity_issues': issues, 'output': str(a.output)}))
if failures or issues:
    raise SystemExit(1)
