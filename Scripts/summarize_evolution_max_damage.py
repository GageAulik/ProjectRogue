"""Compare measured Evolution crowd damage; never treat fixture DPS as win rate."""
import argparse
import csv
import hashlib
import html
import json
import math
import re
from pathlib import Path
from statistics import median


COMPLETED = ('complete', 'passed', 'ok')
MORTAL_REPLENISH_SECONDS = .5  # Production audit fixture, not an inferred kill rate.
BOUNDED_BUILDS = {'early': (3, 0, 8), 'mid': (8, 2, 12), 'late': (16, 3, 20)}
MORTAL_SCENARIOS = {'mortal250', 'small8', 'movingelite', 'movingboss', 'approach64'}


def budget_of(row):
    return row.get('budget', row.get('build', {}).get('budget', 'max'))


def purchase_signature(row):
    """Compare saved identities and receipts, never mutable display wording."""
    manifest = row.get('build', {})
    owned = sorted((e['id'], e['rank'], e['rarity_index']) for e in manifest.get('owned_entries', []))
    route = [(e['id'], e['rank_before'], e['rank_after'], e['offered_rarity_index'],
              e['rarity_after_index'], e['choice_source'], e.get('accepted')) for e in manifest.get('purchase_order', [])]
    return (budget_of(row), manifest.get('run_level'), manifest.get('character_id'),
            manifest.get('weapon_source'), owned, route)


def catalog_names():
    source = Path(__file__).resolve().parent.parent / 'Source' / 'ProjectRogue'
    power_names = dict(re.findall(r'Add\(TEXT\("([^"\n]+)"\),TEXT\("([^"\n]+)"\)', (source/'RoguePowerCatalog.cpp').read_text(encoding='utf-8-sig')))
    evolution_names = {(parent, int(branch)): name for parent, key, branch, name in re.findall(
        r'Add\(TEXT\("([^"\n]+)"\),TEXT\("([^"\n]+)"\),(\d+),TEXT\("([^"\n]+)"\)',
        (source/'RoguePowerAscension.cpp').read_text(encoding='utf-8-sig'))}
    return power_names, evolution_names


def source_fingerprint(path):
    """Compare source contents regardless of manifest entry order."""
    entries = json.loads(path.read_text(encoding='utf-8-sig'))
    hashes = [(e['Path'], e['SHA256'].lower()) for e in entries]
    if not hashes or len({name for name, _ in hashes}) != len(hashes):
        raise ValueError('empty or duplicate source hash entries')
    if any(not re.fullmatch(r'[0-9a-f]{64}', digest) for _, digest in hashes):
        raise ValueError('invalid source hash')
    return hashlib.sha256(json.dumps(sorted(hashes), separators=(',', ':')).encode()).hexdigest()


def comparison_errors(row, base):
    """A passed status alone does not prove that two measurements are paired."""
    errors = []
    for candidate, label in ((row, 'measurement'), (base, 'baseline')):
        plan = candidate.get('measurement_plan', {})
        for field in ('warmup_seconds', 'measured_seconds'):
            value, expected = candidate.get(field), plan.get(field)
            if (not isinstance(value, (int, float)) or not math.isfinite(value)
                    or value < 0 or (field == 'measured_seconds' and value == 0)
                    or not isinstance(expected, (int, float)) or not math.isfinite(expected)
                    or not math.isclose(value, expected, rel_tol=0, abs_tol=1e-8)):
                errors.append(f'{label} does not match its planned {field}')
        if not candidate.get('source_hash_fingerprint'):
            errors.append(f'{label} lacks a valid source hash manifest')
        if not candidate.get('enemy_profile') or not candidate.get('driver'):
            errors.append(f'{label} lacks a target or driver profile')
        if not candidate.get('geometry_clear'):
            errors.append(f'{label} lacks validated clear geometry')
        manifest = candidate.get('build', {})
        if not manifest.get('success') or not manifest.get('owned_entries') or not manifest.get('purchase_order'):
            errors.append(f'{label} lacks a successful purchase manifest')
        if (not isinstance(plan.get('simulation_hz'), (int, float))
                or not math.isfinite(plan['simulation_hz']) or plan['simulation_hz'] <= 0):
            errors.append(f'{label} lacks a simulation rate')
    for field in ('parent', 'specialization', 'scenario', 'seed', 'budget', 'warmup_seconds', 'measured_seconds', 'measurement_plan', 'target_count', 'target_hp',
                  'enemy_profile', 'driver', 'crowd_radius', 'minimum_spawn_spacing', 'source_hash_fingerprint'):
        if row.get(field) != base.get(field):
            errors.append(f'{field} differs from paired unevolved baseline')
    if purchase_signature(row) != purchase_signature(base):
        errors.append('purchases differ from paired unevolved baseline')
    return errors


def parse_args():
    p = argparse.ArgumentParser()
    p.add_argument('--results', type=Path, nargs='+', required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--expected', type=int)
    p.add_argument('--case-id', action='append', help='Include only this exact case ID; repeat to compare selected outliers across seeds.')
    p.add_argument('--replace-incomplete', action='store_true', help='Use a completed retry in place of an incomplete measurement, preserving the replaced evidence in Summary.json.')
    return p.parse_args()


def summarize(args):
    args.output.mkdir(parents=True, exist_ok=True)
    power_names, evolution_names = catalog_names()
    rows, issues = [], []
    for path in args.results:
        if path.is_dir():
            path = path / 'Results.jsonl'
        hash_path, method_path = path.parent / 'SourceHashes.json', path.parent / 'Method.json'
        fingerprint, plan = None, {}
        try:
            fingerprint = source_fingerprint(hash_path)
        except (OSError, ValueError, KeyError, TypeError) as error:
            issues.append(f'{hash_path}: cannot verify source hashes ({error})')
        try:
            method = json.loads(method_path.read_text(encoding='utf-8-sig'))
            plan = {key: method.get(key) for key in ('simulation_hz', 'warmup_seconds', 'measured_seconds')}
        except (OSError, ValueError, TypeError) as error:
            issues.append(f'{method_path}: cannot verify measurement plan ({error})')
        for line in path.read_text(encoding='utf-8-sig').splitlines():
            if line.strip():
                row = json.loads(line)
                if args.case_id and row['case_id'] not in args.case_id:
                    continue
                row['evidence'] = str(path.parent / 'Cases' / (row['case_id'] + '.json'))
                row['source_hash_fingerprint'] = fingerprint
                row['source_hash_evidence'] = str(hash_path)
                row['measurement_plan'] = plan
                row['budget'] = budget_of(row)
                rows.append(row)
    superseded = []
    if args.replace_incomplete:
        selected = {}
        for row in rows:
            key = (row['case_id'], row['seed'])
            previous = selected.get(key)
            if previous is not None and previous['status'] not in ('complete','passed','ok') and row['status'] in ('complete','passed','ok'):
                superseded.append({k:previous.get(k) for k in ('case_id','seed','status','error','evidence','measured_seconds')})
                selected[key] = row
            elif previous is None:
                selected[key] = row
            else:
                issues.append('Unresolved duplicate: ' + row['case_id'] + '/' + str(row['seed']))
        rows = list(selected.values())
    keys = [(r['case_id'], r['seed']) for r in rows]
    if len(set(keys)) != len(keys):
        issues.append('Duplicate case/seed results: do not count reruns as independent cases.')
    if args.expected is not None and len(rows) != args.expected:
        issues.append(f'Expected {args.expected} cases; found {len(rows)}.')
    if args.expected == 696:
        expected_grid = {(parent, branch, spec, crowd) for parent, _ in evolution_names
                         for branch in range(3) for spec in ('Potency','Breadth')
                         for crowd in ('durable100','durable250','durable500','mortal250')}
        observed_grid = {(r['parent'],int(r['branch']),r['specialization'],r['scenario']) for r in rows}
        if expected_grid != observed_grid or len({r['seed'] for r in rows}) != 1:
            issues.append(f'Primary matrix differs from catalog: {len(expected_grid-observed_grid)} missing, {len(observed_grid-expected_grid)} unexpected cells; one common seed required.')
    good = [r for r in rows if r['status'] in COMPLETED]
    failed = [r for r in rows if r not in good]
    baseline_groups = {}
    for row in good:
        if int(row['branch']) == 0:
            key = (row['parent'], row['specialization'], row['scenario'], row['seed'], row['budget'], row['source_hash_fingerprint'])
            baseline_groups.setdefault(key, []).append(row)
    baselines = {key: matches[0] for key, matches in baseline_groups.items() if len(matches) == 1}
    for row in rows:
        row['power_name'] = power_names.get(row['parent'], row['parent'])
        row['evolution_name'] = evolution_names.get((row['parent'], int(row['branch'])), 'Unevolved')
        base = baselines.get((row['parent'], row['specialization'], row['scenario'], row['seed'], row['budget'], row['source_hash_fingerprint']))
        row['ratio_to_base'] = None
        row['ratio_unavailable_reason'] = ''
        if row['status'] not in COMPLETED:
            row['ratio_unavailable_reason'] = 'Incomplete measurement; no comparison ratio.'
        elif not base:
            row['ratio_unavailable_reason'] = 'No unique completed baseline for this parent, build, crowd and seed.'
        else:
            mismatches = comparison_errors(row, base)
            if mismatches:
                row['ratio_unavailable_reason'] = '; '.join(mismatches)
                issues.extend(row['case_id'] + ': ' + error for error in mismatches)
            elif base['damage'] <= 0:
                row['ratio_unavailable_reason'] = 'Baseline has no positive measured damage.'
            else:
                row['ratio_to_base'] = row['damage'] / base['damage']
        row['damage_per_victim'] = row['damage'] / row['unique_victims'] if row['unique_victims'] else 0
        row['kills_per_second'] = row['kills'] / row['measured_seconds'] if row['measured_seconds'] else 0
        row['crowd_supply_limited'] = row['scenario'] in MORTAL_SCENARIOS and row.get('min_live_enemies', 1) == 0
        row['crowd_emptied'] = row['crowd_supply_limited']  # Preserve the existing export field as an alias.
        row['replenishment_hp_per_second'] = row['target_count'] * row['target_hp'] / MORTAL_REPLENISH_SECONDS if row['scenario'] in MORTAL_SCENARIOS else None
        row['victim_coverage_percent'] = 100 * row['unique_victims'] / row['target_count'] if row['scenario'].startswith('durable') or row['scenario'] == 'single' else None
        victim_rows = row.get('victim_damage', [])
        lifetimes = [v['life_seconds_at_death'] for v in victim_rows if v.get('life_seconds_at_death', -1) >= 0]
        row['median_observed_target_life_seconds'] = median(lifetimes) if lifetimes else None
        row['mean_damage_per_focal_contact'] = row.get('mean_damage_per_focal_contact', row['damage']/row['hits'] if row.get('hits') else None)
        row['observed_damage_overkill_percent'] = 100*row.get('overkill', 0)/row['resolved_damage'] if row.get('resolved_damage') else None
        row['rounding_percent'] = 100 * abs(row.get('rounding_difference', 0)) / row['resolved_damage'] if row.get('resolved_damage', 0) else 0
        row['absolute_rounding_percent'] = 100 * row.get('rounding_absolute_difference', 0) / row['resolved_damage'] if row.get('resolved_damage', 0) else 0
        if row['status'] not in COMPLETED:
            continue
        manifest = row.get('build', {})
        owned = manifest.get('owned_entries', [])
        if not manifest.get('success'):
            issues.append(row['case_id'] + ': completed case lacks a successful build manifest')
        for entry in owned:
            if entry.get('rank') != entry.get('audit_target_rank'):
                issues.append(row['case_id'] + ': incomplete purchase target ' + entry['id'])
            if row['budget'] == 'max' and entry.get('uncapped') and entry.get('rank') != 5:
                issues.append(row['case_id'] + ': uncapped track does not have five total ranks')
        if row['budget'] in BOUNDED_BUILDS:
            count, rarity, level = BOUNDED_BUILDS[row['budget']]
            purchases = manifest.get('purchase_order', [])
            improvements = [p for p in purchases if p.get('choice_source') == 'LevelUp' and p.get('accepted')]
            acquisitions = [p for p in purchases if p.get('choice_source') == 'PowerScroll' and p.get('accepted')]
            if len(improvements) != count or manifest.get('improvement_purchase_count') != count or manifest.get('improvement_budget') != count:
                issues.append(row['case_id'] + ': bounded improvement budget does not reconcile')
            if len(acquisitions) != manifest.get('scroll_acquisition_count') or len(acquisitions)+count != len(purchases):
                issues.append(row['case_id'] + ': bounded acquisitions and improvements do not reconcile')
            if manifest.get('run_level') != level or any(e.get('rarity_index', 99) > rarity for e in owned):
                issues.append(row['case_id'] + ': bounded run level or rarity ceiling differs')
            if manifest.get('evolution_eligibility_improvements', 0) < 3:
                issues.append(row['case_id'] + ': bounded build did not earn Evolution eligibility')
        elif row['budget'] != 'max':
            issues.append(row['case_id'] + ': unknown build budget')
        recorded = row.get('run_report_damage')
        if recorded is not None:
            partition = row['damage'] + row.get('driver_damage', 0) + row.get('auxiliary_damage', 0)
            source_total = sum(s['damage'] for s in row.get('sources', []))
            tolerance = max(.01, recorded * 1e-6)
            if abs(partition-recorded) > tolerance or abs(source_total-recorded) > tolerance:
                issues.append(row['case_id'] + ': exported damage ledger does not conserve damage')
        seconds = row['measured_seconds']
        if seconds <= 0 or abs(row['damage_per_second'] * seconds - row['damage']) > max(.1, row['damage'] * 1e-6):
            issues.append(row['case_id'] + ': DPS/window mismatch')
        if (row['scenario'].startswith('durable') or row['scenario'] == 'single') and row['kills']:
            issues.append(row['case_id'] + ': lethal hit in durable fixture')
        if row['absolute_rounding_percent'] > 1:
            issues.append(row['case_id'] + ': absolute HP rounding exceeds 1%')
        if row.get('focused_fixture'):
            if abs(sum(v['damage'] for v in victim_rows)-row['damage']) > max(.01, row['damage']*1e-6):
                issues.append(row['case_id'] + ': per-victim focal damage does not reconcile')
    columns = ['power_name','evolution_name','parent','evolution','branch','specialization','budget','scenario','seed','status','error',
               'damage','damage_per_second','resolved_damage_per_second','ratio_to_base','ratio_unavailable_reason','kills','kills_per_second','crowd_supply_limited','crowd_emptied','replenishment_hp_per_second','unique_victims',
               'damage_per_victim','victim_coverage_percent','overkill','dot_damage','driver_damage','driver_kills',
               'auxiliary_damage','hits','primary_volleys','hero_damage_events','runtime_casts','runtime_hits',
               'evolved_summon_attacks','peak_projectiles','peak_summons','peak_live_enemies','peak_actors','spawned_enemies',
               'min_live_enemies','mean_damage_per_focal_contact','mean_resolved_per_focal_contact','damage_per_committed_evolution_cast',
               'median_observed_target_life_seconds','observed_damage_overkill_percent','controlled_target_seconds','slow_weighted_target_seconds','live_target_seconds',
               'wall_seconds','simulation_cpu_ms','rounding_difference','rounding_percent','absolute_rounding_percent','evidence','source_hash_fingerprint','source_hash_evidence']
    with (args.output / 'AllCases.csv').open('w', newline='', encoding='utf-8') as f:
        writer = csv.DictWriter(f, fieldnames=columns, extrasaction='ignore')
        writer.writeheader()
        writer.writerows(rows)
    evolutions = [r for r in good if int(r['branch']) != 0]
    outliers = sorted(evolutions, key=lambda r: r['damage_per_second'], reverse=True)
    regressions = sorted([r for r in evolutions if r['ratio_to_base'] is not None and r['ratio_to_base'] < 1],
                         key=lambda r: r['ratio_to_base'])
    variations = []
    groups = {}
    for r in good:
        groups.setdefault(r['case_id'], []).append(r)
    for name, samples in groups.items():
        if len({r['seed'] for r in samples}) < 2:
            continue
        values = [r['damage_per_second'] for r in samples]
        variations.append({'case_id': name, 'seeds': [r['seed'] for r in samples], 'min_dps': min(values),
                           'median_dps': median(values), 'max_dps': max(values),
                           'spread_percent': 100 * (max(values)-min(values))/median(values) if median(values) else None})
    summary = {'total_cases': len(rows), 'complete': len(good), 'failed': len(failed), 'issues': issues, 'superseded_incomplete_cases': superseded,
               'failures': [{k: r.get(k) for k in ('case_id','seed','status','error','evidence')} for r in failed],
               'regressions': [{k: r.get(k) for k in columns} for r in regressions], 'seed_variation': variations}
    (args.output / 'Summary.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
    (args.output / 'AllCases.json').write_text(json.dumps(rows, indent=2), encoding='utf-8')
    budgets = [r['build']['purchase_count'] for r in good if r.get('build', {}).get('purchase_count')]
    budget_note = (f' Recorded builds contain {min(budgets)}–{max(budgets)} purchase transactions.' if budgets else '')
    interpretation = [
        'Ratios are shown only for completed measurements with a unique completed baseline and matching source hashes, '
        'measurement plans and elapsed windows, target and driver profiles, geometry, final upgrades and purchase routes. '
        'An unavailable ratio is not zero damage; its reason is recorded in the CSV and JSON.',
        'The max tier uses maximum-investment eligibility fixtures at fixed run level 20. Early/mid/late tiers spend '
        '3/8/16 LevelUp choices at levels 8/12/20 and Common/Rare/Unique rarity ceilings; scroll acquisitions are separate. '
        'All use synthetic offered choices and explicit prior-run mastery fixtures. Bounded purchases fit the level allowance, '
        'but neither favorable drafts nor the full max build are promised in an ordinary run.'
        + budget_note,
        'Focal damage excludes direct supporting weapon/summon damage and auxiliary prey damage, but retains supporting '
        'debuffs, critical-hit triggers and real kill opportunities. It measures the power in this supported build, '
        'not the power acting alone or its marginal contribution to a whole run.',
        'The mortal fixture replaces dead crowd slots every 0.5 seconds. At 250 enemies this supplies at most 500 replacement '
        'enemies per second. Near-equal results at the supply ceiling do not establish equal uncapped power strength; '
        'use the durable fixtures for sustained throughput comparisons.',
        '“Crowd emptied” means zero living main-crowd targets was observed at least once. It does not measure the duration '
        'of target starvation, and false does not exclude local target shortages. The existing crowd_supply_limited export '
        'is retained as an alias for this observation.',
        'Focused single-target/pack fixtures retain natural damage and status rules but suppress enemy attacks. '
        'Movingboss uses a moving Talos health/resistance profile whose final-phase pattern prerequisite is already completed, '
        'without the exposed-core bonus; it does not reproduce a full boss fight. Per-victim lifetimes include time since spawn, '
        'including warmup for targets alive when measurement starts. Damage per committed Evolution cast is a window-throughput '
        'ratio when that counter exists, not individual cast tracing. Mean contact damage includes per-frame DOT contacts.',
    ]
    mortal_profiles = sorted({(r['target_count'], r['target_hp']) for r in good if r['scenario'] in MORTAL_SCENARIOS})
    if mortal_profiles:
        rates = [f'{count:g} enemies × {life:,.3f} Life / 0.5s = {count * life / MORTAL_REPLENISH_SECONDS:,.1f} Life/s'
                 for count, life in mortal_profiles]
        interpretation.insert(4, 'Recorded mortal replacement supply: ' + '; '.join(rates)
                              + '. This is the total crowd Life budget shared by the focal power and supporting damage; '
                              'starting survivors and measurement boundaries can affect short windows.')
    text = [f'# Evolution damage audit', '',
            f'{len(good)} completed measurements; {len(failed)} failed or timed out. {len(issues)} validation findings.', '',
            'In the max tier, capped upgrades use their authored maximum and uncapped upgrades use five total purchases, not a true maximum. '
            'Potency and Breadth are separate legal builds. Each comparison includes its exact purchase manifest.', '',
            'Each standard case warms up for 5 seconds and measures 30 seconds at 60 Hz. Durable crowds contain '
            '100, 250 or 500 enemies whose Life is restored between frames; the mortal 250-enemy fixture replaces '
            'actual deaths. Supporting weapon/summon damage is excluded from the focal Evolution result and reported separately. '
            'Durable results measure coverage and sustained throughput, not executable kills or survival. '
            'Delivery tags overlap and must not be added together. CPU measurements are headless harness cost, not game frame rate.', '']
    for paragraph in interpretation:
        text += [paragraph, '']
    text += ['## Results by crowd', '']
    for scenario in sorted({r['scenario'] for r in rows}):
        selected = sorted([r for r in evolutions if r['scenario']==scenario], key=lambda r:r['damage_per_second'], reverse=True)
        text += [f'### {scenario}', '', '| Evolution | Build | DPS | vs. base | Kills | Victims |', '|---|---|---:|---:|---:|---:|']
        for r in selected:
            ratio = f"{r['ratio_to_base']:.2f}×" if r['ratio_to_base'] is not None else 'n/a'
            text += [f"| {r['evolution_name']} | {r['specialization']} / {r['budget']} | {r['damage_per_second']:,.0f} | {ratio} | {r['kills']} | {r['unique_victims']} |"]
        text += ['']
    text += ['## Cases below the matched base power', '',
             'This list includes small numerical differences. Differences below 1% alone do not justify a balance change; '
             'check rounding, seed variation, coverage and the mortal replacement ceiling.', '']
    text += [f"- {r['case_id']}: {r['ratio_to_base']:.4f}× base." for r in regressions] or ['None measured.']
    text += ['', '## Validation findings', '']
    text += ['- '+s for s in issues] or ['No automated findings. This does not replace method review.']
    text += ['', '## Failed cases', '']
    text += [f"- {r['case_id']}: {r.get('status')} — {r.get('error')}" for r in failed] or ['None.']
    text += ['', 'Raw evidence: `AllCases.csv`, `AllCases.json`, and the linked per-case files. No gameplay balancing was changed by this audit.', '']
    (args.output / 'Report.md').write_text('\n'.join(text), encoding='utf-8')
    html_rows = []
    display_columns = ['power_name','evolution_name','specialization','budget','scenario','seed','status','damage_per_second',
                       'ratio_to_base','kills_per_second','unique_victims','peak_summons','crowd_emptied','wall_seconds']
    display_labels = ['Power','Evolution','Specialization','Budget','Fixture','Seed','Status','Damage/s','vs. base','Kills/s',
                      'Enemies hit','Peak summons','Crowd emptied','Runtime (s)']
    def display_value(key, value):
        if value is None:
            return 'n/a' if key == 'ratio_to_base' else ''
        if key == 'damage_per_second':
            return f'{value:,.0f}'
        if key == 'ratio_to_base':
            return f'{value:.2f}'
        if isinstance(value, float):
            return f'{value:,.1f}'
        return str(value)
    for r in rows:
        html_rows.append('<tr>' + ''.join('<td>'+html.escape(display_value(k,r.get(k)))+'</td>' for k in display_columns)+'</tr>')
    page = '<!doctype html><meta charset="utf-8"><title>Evolution damage audit</title><style>body{font:14px system-ui;background:#121719;color:#eee;margin:24px}input{font:inherit;padding:8px;width:480px}table{border-collapse:collapse;font-variant-numeric:tabular-nums}th,td{padding:8px;border-bottom:1px solid #394043;white-space:nowrap;text-align:right}th{position:sticky;top:0;background:#283033;cursor:pointer}td:first-child{text-align:left}a{color:#f3cf82}</style>'
    page += f'<h1>Evolution damage audit</h1><p>{len(good)} completed; {len(failed)} failed. Filter by power, branch, budget or fixture. Click a column to sort.</p><p><a href="Report.md">Method and tables</a> · <a href="AllCases.csv">Download CSV</a> · <a href="AllCases.json">Full manifests and damage breakdowns</a></p>'
    page += ''.join('<p>'+html.escape(paragraph)+'</p>' for paragraph in interpretation)
    page += '<input id="filter" placeholder="Filter results"><table><thead><tr>'
    page += ''.join('<th>'+html.escape(c)+'</th>' for c in display_labels)+'</tr></thead><tbody>'+''.join(html_rows)+'</tbody></table>'
    page += '<script>const body=document.querySelector("tbody");document.querySelector("#filter").oninput=e=>{for(const r of body.rows)r.hidden=!r.textContent.toLowerCase().includes(e.target.value.toLowerCase())};for(const [i,h]of [...document.querySelectorAll("th")].entries())h.onclick=()=>{h.desc=!h.desc;const rows=[...body.rows];rows.sort((a,b)=>{let x=a.cells[i].textContent.replaceAll(",",""),y=b.cells[i].textContent.replaceAll(",","");let n=x!==""&&y!==""&&!isNaN(x)&&!isNaN(y)?Number(x)-Number(y):x.localeCompare(y);return h.desc?-n:n});body.append(...rows)};</script>'
    (args.output / 'Review.html').write_text(page, encoding='utf-8')
    print(json.dumps({'complete':len(good),'failed':len(failed),'issues':issues,'output':str(args.output)}))
    return {'rows': rows, 'summary': summary}


if __name__ == '__main__':
    summarize(parse_args())
