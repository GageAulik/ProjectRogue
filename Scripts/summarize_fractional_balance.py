"""Compare completed, matched fractional-Ascension audit arms without hiding failures."""
from pathlib import Path
import argparse
import html
import json
import math
import os
import statistics

PROJECT = Path(__file__).resolve().parents[1]
AUDITS = PROJECT / 'Saved/Validation/EvolutionMaxDamage'
PARENTS = frozenset('''AlphaPack AsphodelLegion BirdSwarm BloodNova CinderTrail
DivineReprisal EmberFan FaultLine FrostNova FrozenSpikes FuneralRites GraniteRing
GraveCaptain IonSparks MoonScythe OssuaryArchers PestilentBloom Retaliation Riptide
SacredGround SearingBrand ShadesOfStyx SoulHarvest StaticField StoneWard Thornlash
Thunderbolt TidalWave Undertow'''.split())
COMBINED_PARENTS = frozenset(('Riptide', 'DivineReprisal', 'IonSparks', 'SearingBrand'))
ARM_MATRIX = {
    'max-potency': (PARENTS, ('single', 'movingboss', 'mortal250', 'durable250'), 'Potency', 'max'),
    'max-breadth': (PARENTS, ('movingboss', 'durable250'), 'Breadth', 'max'),
    'early': (PARENTS, ('small8', 'movingboss'), 'Potency', 'early'),
    'mid': (PARENTS, ('small8', 'movingboss'), 'Potency', 'mid'),
    'combined-weapons': (COMBINED_PARENTS, ('movingboss', 'mortal250'), 'Potency', 'max'),
}
METHOD_FIELDS = ('simulation_hz', 'warmup_seconds', 'measured_seconds', 'seed',
                 'legacy_power_balance', 'legacy_enemy_health', 'reported_build_fixture')
FIXTURE_FIELDS = ('parent', 'evolution', 'branch', 'specialization', 'scenario', 'budget',
                  'seed', 'target_count', 'target_hp', 'focused_fixture', 'enemy_profile',
                  'crowd_radius', 'minimum_spawn_spacing', 'geometry_clear')
BUILD_FIELDS = ('parent_id', 'specialization', 'run_level', 'seed', 'character_id',
                'weapon_source', 'transient_profile', 'equipped_items', 'permanent_talent_ranks',
                'budget', 'improvement_budget', 'rarity_ceiling', 'repeatable_total_purchases',
                'banked_sparks_before_evolution', 'purchase_order', 'mastery_fixtures',
                'owned_entries', 'owned_power_ids', 'support_sources', 'prerequisite_driver_sources',
                'purchase_count', 'focal_cadence_investment', 'improvement_purchase_count',
                'scroll_acquisition_count', 'focal_cadence_improvements',
                'evolution_eligibility_improvements', 'focal_tempo_multiplier',
                'focal_cadence_seconds', 'weapon_attack_seconds', 'success', 'error')


def read_json(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def build_inputs(build, combat_only=False):
    # Synthetic prior-run receipts use fresh IDs in each isolated process.
    # Their earned state, purchase history and every numeric input must match.
    copied = json.loads(json.dumps(build))
    for receipt in copied.get('mastery_fixtures', []):
        receipt.pop('run_id', None)
    if combat_only:
        # Acquisition locations and descriptions are evidence, not combat inputs.
        # Every purchase, rank, rarity, cadence value and prior-run numeric fixture
        # remains compared; display wording may change with the balance patch.
        copied = {field: copied[field] for field in BUILD_FIELDS}
        for field in ('purchase_order', 'owned_entries'):
            for entry in copied[field]:
                for description in ('effect', 'reason'):
                    entry.pop(description, None)
    return copied


def matching_method(before, after, context):
    for field in METHOD_FIELDS:
        if before[field] != after[field]:
            raise ValueError(f'{context}: changed configured input {field}')


def completed_window(row, method, context):
    for field in ('warmup_seconds', 'measured_seconds'):
        if not math.isclose(row[field], method[field], rel_tol=0, abs_tol=1 / method['simulation_hz']):
            raise ValueError(f'{context}: successful case did not finish its configured {field}')


def load(label, replacements=()):
    root = AUDITS / label
    report = read_json(root / 'Report.json')
    if not report.get('complete'):
        raise ValueError(f'{label}: incomplete audit; preserve raw evidence')
    if report['method'] != read_json(root / 'Method.json'):
        raise ValueError(f'{label}: recorded Method.json differs from the completed report')
    if report['method']['simulation_hz'] <= 0:
        raise ValueError(f'{label}: invalid simulation frequency')
    rows = [json.loads(line) for line in (root / 'Results.jsonl').read_text(encoding='utf-8-sig').splitlines() if line.strip()]
    if len({row['case_id'] for row in rows}) != len(rows):
        raise ValueError(f'{label}: duplicate identities')
    expected = report['expected']
    if not rows or len(rows) != expected or report['completed'] != expected or report['method']['selected_cases'] != expected:
        raise ValueError(f'{label}: completed report/count does not match Results.jsonl')
    report_rows = report['cases']
    if len(report_rows) != expected or {row['case_id']: row for row in report_rows} != {row['case_id']: row for row in rows}:
        raise ValueError(f'{label}: Report.json cases differ from Results.jsonl')
    failed = sum(row.get('status') != 'passed' for row in rows)
    if report['failed'] != failed:
        raise ValueError(f'{label}: failed count differs from raw case statuses')
    for row in rows:
        if row.get('status') == 'passed':
            completed_window(row, report['method'], f'{label}/{row["case_id"]}')
    mapped = {row['case_id']: row for row in rows}
    for retry_label in replacements:
        retry = load(retry_label)
        retry_method = read_json(AUDITS/retry_label/'Report.json')['method']
        matching_method(report['method'], retry_method, retry_label)
        if read_json(root/'SourceState.json')['EditorModuleSHA256'] != read_json(AUDITS/retry_label/'SourceState.json')['EditorModuleSHA256']:
            raise ValueError(f'{retry_label}: retry used a different module')
        for key, row in retry.items():
            if key not in mapped or mapped[key]['status'] == 'passed':
                raise ValueError(f'{retry_label}: retry must replace an explicit failed case only')
            for field in (*FIXTURE_FIELDS, 'driver'):
                if mapped[key][field] != row[field]:
                    raise ValueError(f'{retry_label}/{key}: changed retry input {field}')
            if build_inputs(mapped[key]['build']) != build_inputs(row['build']):
                raise ValueError(f'{retry_label}/{key}: changed retry build inputs')
            mapped[key] = row
    if any(row.get('status') != 'passed' for row in mapped.values()):
        raise ValueError(f'{label}: contains non-passing cases without successful matched retries')
    return mapped


def pair(before, after, arm, permit_weapon_change=False):
    if before.keys() != after.keys():
        raise ValueError(f'{arm}: case identities differ')
    result = []
    for key, old in before.items():
        new = after[key]
        for field in (*FIXTURE_FIELDS, 'warmup_seconds', 'measured_seconds'):
            if old[field] != new[field]:
                raise ValueError(f'{arm}/{key}: mismatched {field}')
        old_build, new_build = build_inputs(old['build'], True), build_inputs(new['build'], True)
        old_driver, new_driver = dict(old['driver']), dict(new['driver'])
        if permit_weapon_change:
            if arm != 'combined-weapons' or old_build['character_id'] != 'FallenHoplite':
                raise ValueError(f'{arm}/{key}: weapon exception is only for combined Hoplite fixtures')
            for field, previous, current in (('driver interval', old_driver.pop('attack_interval'), new_driver.pop('attack_interval')),
                                             ('build interval', old_build.pop('weapon_attack_seconds'), new_build.pop('weapon_attack_seconds'))):
                if previous <= 0 or not math.isclose(current, previous * 4 / 3, rel_tol=1e-6, abs_tol=1e-7):
                    raise ValueError(f'{arm}/{key}: {field} did not change by the expected 4/3')
            if old['parent'] in ('Riptide', 'DivineReprisal'):
                # These powers count weapon volleys. Their displayed trigger
                # interval and each purchase receipt therefore include pacing.
                previous = old_build.pop('focal_cadence_seconds')
                current = new_build.pop('focal_cadence_seconds')
                if not math.isclose(current, previous * 4 / 3, rel_tol=1e-6, abs_tol=1e-7):
                    raise ValueError(f'{arm}/{key}: volley power cadence did not inherit weapon pacing')
                for old_receipt, new_receipt in zip(old_build['purchase_order'], new_build['purchase_order'], strict=True):
                    for field in ('focal_interval_before', 'focal_interval_after'):
                        previous, current = old_receipt.pop(field), new_receipt.pop(field)
                        if not math.isclose(current, previous * 4 / 3, rel_tol=1e-6, abs_tol=1e-7):
                            raise ValueError(f'{arm}/{key}: purchase receipt {field} did not inherit weapon pacing')
        if old_driver != new_driver:
            raise ValueError(f'{arm}/{key}: mismatched driver damage, critical, health or pacing inputs')
        for field in old_build:
            if old_build[field] != new_build[field]:
                raise ValueError(f'{arm}/{key}: mismatched build {field}')
        old_dps, new_dps = old['damage_per_second'], new['damage_per_second']
        if any(not math.isfinite(dps) or dps < 0 for dps in (old_dps, new_dps)):
            raise ValueError(f'{arm}/{key}: invalid measured DPS')
        result.append(dict(case=key, arm=arm, parent=old['parent'], evolution=old['evolution'], branch=old['branch'],
            specialization=old['specialization'], scenario=old['scenario'], budget=old['budget'],
            before_dps=old_dps, after_dps=new_dps, ratio=new_dps/old_dps if old_dps else None,
            before_hits=old['hits'], after_hits=new['hits'], before_overkill=old['overkill'], after_overkill=new['overkill'],
            before_kills=old['kills'], after_kills=new['kills'], before_victims=old['unique_victims'], after_victims=new['unique_victims'],
            before_driver=old['driver_damage'], after_driver=new['driver_damage'],
            before_dot=old['dot_damage'], after_dot=new['dot_damage'],
            before_mean_contact=old['mean_damage_per_focal_contact'], after_mean_contact=new['mean_damage_per_focal_contact'],
            before_control=old['controlled_target_seconds'], after_control=new['controlled_target_seconds'],
            before_quantization_warning=old.get('quantization_warning', False), after_quantization_warning=new.get('quantization_warning', False),
            before_completed_lives=[v['life_seconds_at_death'] for v in old.get('victim_damage', []) if v.get('death_seconds', -1)>=0 and v.get('life_seconds_at_death', -1)>=0],
            after_completed_lives=[v['life_seconds_at_death'] for v in new.get('victim_damage', []) if v.get('death_seconds', -1)>=0 and v.get('life_seconds_at_death', -1)>=0]))
    return result


def validate_matrix(rows):
    if {row['arm'] for row in rows} != ARM_MATRIX.keys():
        raise ValueError('Comparison must contain all five named arms and no unexpected arms')
    identities = {(row['arm'], row['case']) for row in rows}
    if len(identities) != len(rows):
        raise ValueError('Duplicate case within a comparison arm')
    branch_names, counts = {}, {}
    for arm, (parents, scenarios, specialization, budget) in ARM_MATRIX.items():
        selected = [row for row in rows if row['arm'] == arm]
        expected = {(parent, branch, scenario) for parent in parents for branch in range(3) for scenario in scenarios}
        actual = {(row['parent'], row['branch'], row['scenario']) for row in selected}
        if actual != expected or len(selected) != len(expected):
            raise ValueError(f'{arm}: expected {len(expected)} exact cases; missing {sorted(expected - actual)}, unexpected {sorted(actual - expected)}')
        for row in selected:
            if row['specialization'] != specialization or row['budget'] != budget:
                raise ValueError(f'{arm}/{row["case"]}: incorrect specialization or investment budget')
            identity = (row['parent'], row['branch'])
            evolution = row['evolution']
            if row['branch'] == 0 and evolution != 'Base':
                raise ValueError(f'{arm}/{row["case"]}: base control has an Evolution identity')
            if row['branch'] and not evolution.startswith(f'PowerAscension.{row["parent"]}.'):
                raise ValueError(f'{arm}/{row["case"]}: Evolution does not belong to its parent')
            if identity in branch_names and branch_names[identity] != evolution:
                raise ValueError(f'{arm}/{row["case"]}: inconsistent branch identity across arms')
            branch_names[identity] = evolution
        counts[arm] = {scenario: sum(row['scenario'] == scenario for row in selected) for scenario in scenarios}
    if len({name for (_, branch), name in branch_names.items() if branch}) != 58:
        raise ValueError('Expected 58 distinct Evolution identities, two for each of 29 parents')
    return counts


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--manifest', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    manifest = read_json(args.manifest)
    rows = []
    provenance = {'before': {}, 'after': {}, 'combined_control': {}}
    for arm in manifest['pairs']:
        if arm['name'] not in ARM_MATRIX:
            raise ValueError(f'Unexpected comparison arm {arm["name"]}')
        if bool(arm.get('permit_weapon_change', False)) != (arm['name'] == 'combined-weapons'):
            raise ValueError(f'{arm["name"]}: weapon pacing exception must be confined to combined-weapons')
        methods = {}
        for side in ('before', 'after'):
            label = arm[side]
            module = read_json(AUDITS / label / 'SourceState.json')['EditorModuleSHA256']
            if not isinstance(module, str) or len(module) != 64 or any(c not in '0123456789abcdefABCDEF' for c in module):
                raise ValueError(f'{label}: missing or invalid compiled-module hash')
            group = 'combined_control' if arm['name'] == 'combined-weapons' and side == 'before' else side
            provenance[group][label] = module.lower()
            methods[side] = read_json(AUDITS / label / 'Method.json')
        matching_method(methods['before'], methods['after'], arm['name'])
        before = load(arm['before'], arm.get('before_retries', ()))
        after = load(arm['after'], arm.get('after_retries', ()))
        for field, selection in arm.get('select', {}).items():
            before = {key: row for key, row in before.items() if row[field] in selection}
            after = {key: row for key, row in after.items() if row[field] in selection}
        if not before or not after:
            raise ValueError(f'{arm["name"]}: empty comparison selection')
        rows += pair(before, after, arm['name'], arm.get('permit_weapon_change', False))
    for side, labels in provenance.items():
        if len(set(labels.values())) != 1:
            raise ValueError(f'{side}: split scenarios/arms were produced by different compiled modules')
    if set(provenance['before'].values()) == set(provenance['after'].values()):
        raise ValueError('Before and after evidence uses the same compiled module')
    if set(provenance['combined_control'].values()) != set(provenance['after'].values()):
        raise ValueError('Combined weapon control must use the same new module as its treatment')
    coverage_counts = validate_matrix(rows)
    evolved = [r for r in rows if r['branch'] and r['arm'] == 'max-potency']
    coverage = {r['evolution'] for r in evolved}
    if len(coverage) != 58:
        raise ValueError(f'Expected all 58 branches, got {len(coverage)}')
    dense = [r for r in evolved if r['scenario'] == 'durable250']
    ratios = [r['ratio'] for r in dense if r['ratio'] is not None]
    if not ratios:
        raise ValueError('No nonzero baseline supports a dense-crowd percentage comparison')
    summary = dict(paired_cases=len(rows), main_paired_cases=870, combined_paired_cases=24,
        branches=len(coverage), coverage_by_arm_and_scenario=coverage_counts,
        dense_ratio_cases=len(ratios), dense_total_cases=len(dense),
        dense_median_ratio=statistics.median(ratios), dense_min_ratio=min(ratios), dense_max_ratio=max(ratios),
        dense_increases=[r for r in dense if r['ratio'] is not None and r['ratio']>1.01],
        zero_baselines=[dict(arm=r['arm'], case=r['case']) for r in rows if r['ratio'] is None],
        quantization_cases=[dict(arm=r['arm'], case=r['case']) for r in rows if r['before_quantization_warning'] or r['after_quantization_warning']])
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output/'Comparison.json').write_text(json.dumps(dict(manifest=manifest,provenance=provenance,summary=summary,cases=rows), indent=2), encoding='utf-8')
    def number(value): return f'{value:,.0f}'
    def change(row): return 'n/a' if row['ratio'] is None else f'{(row["ratio"]-1)*100:+.1f}%'
    cells=[]
    for row in sorted(rows,key=lambda r:(r['arm'],r['parent'],r['branch'],r['scenario'])):
        display=row['evolution'].split('.')[-1] if row['branch'] else row['parent']+' (base)'
        cells.append('<tr>'+''.join(f'<td>{html.escape(str(value))}</td>' for value in
            (row['arm'],display,row['scenario'],number(row['before_dps']),number(row['after_dps']),change(row),
             f'{row["before_hits"]:,} → {row["after_hits"]:,}',f'{row["before_kills"]:,} → {row["after_kills"]:,}',
             f'{number(row["before_overkill"])} → {number(row["after_overkill"])}'))+'</tr>')
    warning=''.join(f'<li>{html.escape(r["evolution"])}: {change(r)} aggregate durable-crowd DPS.</li>' for r in summary['dense_increases']) or '<li>No increases above 1% in the maximum Potency durable250 comparison.</li>'
    if summary['zero_baselines']:
        warning += f'<li>{len(summary["zero_baselines"])} comparisons have zero baseline damage; their percentage changes are undefined and omitted from ratio statistics.</li>'
    if summary['quantization_cases']:
        warning += f'<li>{len(summary["quantization_cases"])} comparisons have floating-point damage quantization warnings. See the complete data before interpreting small differences.</li>'
    links = ' · '.join(f'<a href="{html.escape(os.path.relpath(PROJECT / "Docs" / name, args.output).replace(os.sep, "/"), quote=True)}">{title}</a>' for name, title in (
        ('Validation-FractionalBalance-2026-10-06.md', 'Validation record'),
        ('Fractional-AscensionCoverage.md', 'Every branch and its source'),
        ('Fractional-Objectives-Weapons.md', 'Objective and weapon comparisons')))
    page='''<!doctype html><html lang="en"><meta charset="utf-8"><title>Fractional Ascension balance review</title>
<style>body{background:#111920;color:#e5e9ec;font:16px system-ui;margin:40px;line-height:1.5}h1{color:#edc878}a{color:#9dd8ee}p{max-width:1000px}.stats{display:flex;gap:24px;flex-wrap:wrap}.stats p{background:#21303d;padding:18px;border-radius:8px}table{border-collapse:collapse;width:100%;font-size:13px}th,td{padding:9px 12px;border-bottom:1px solid #33414c;text-align:left}th{position:sticky;top:0;background:#263a48}input{padding:12px;width:380px;background:#233240;color:white;border:1px solid #586b78;margin:12px 0}details{margin:20px 0}img{max-width:760px;width:100%}</style>
<h1>Fractional Ascensions · 0.25.3</h1><p>All 58 branches now inherit one tenth of the corresponding current parent damage component for each transformed event. Ordinary parent upgrade ratios and genuinely retained attacks remain distinct. The table reports aggregate measured output, not the internal coefficient.</p>
<div class="stats"><p>''' + str(summary['branches']) + ''' branches covered</p><p>''' + str(summary['paired_cases']) + ''' matched comparisons</p><p>Dense-crowd median change: ''' + f'{(summary["dense_median_ratio"]-1)*100:+.1f}%' + '''</p></div>
<p>The max-potency and max-breadth arms isolate Ascension changes with original weapon pacing. Early and mid arms do the same. Combined arms include the slower weapons. Enemy health and legal purchase histories are matched. Raw reports retain damage, overkill, source attribution, contacts, status damage and individual target lifetimes.</p>
<p>Coverage is complete for 870 main comparisons and 24 combined weapon comparisons. The dense-crowd statistic uses ''' + str(summary['dense_ratio_cases']) + ''' of 58 evolved maximum Potency cases with nonzero baseline damage. Compiled-module identity is consistent across each side of the comparison.</p>
<p><strong>Limits:</strong> fixed seeded fixtures suppress enemy attacks. Boss phase gates are precompleted to permit measured deaths. These are damage comparisons, not human survival tests or actual boss-fight durations. Crowd output depends on coverage, respawn supply and retained parent damage. A uniform per-hit fraction does not guarantee every branch gets weaker.</p>
<details open><summary>Results requiring follow-up</summary><ul>''' + warning + '''</ul></details>
<p><a href="Comparison.json">Complete comparison data</a> · ''' + links + '''</p>
<input id="filter" aria-label="Filter comparisons" placeholder="Filter by ability, scenario or arm"><table><thead><tr><th>Arm</th><th>Power / Ascension</th><th>Targets</th><th>Before DPS</th><th>After DPS</th><th>Change</th><th>Hits</th><th>Kills</th><th>Overkill</th></tr></thead><tbody>''' + ''.join(cells) + '''</tbody></table>
<script>document.querySelector('#filter').oninput=e=>{let q=e.target.value.toLowerCase();document.querySelectorAll('tbody tr').forEach(r=>r.hidden=!r.textContent.toLowerCase().includes(q))}</script></html>'''
    visual_root = '../MourningCauseway/Runs/FractionalIdol1600/User/Saved/Validation/MourningCauseway/Visual/FractionalIdol1600/'
    gallery = '<details><summary>Priest attack captures · normal gameplay camera</summary>'
    for name, caption in (('52-Mobile-Idol-First-Step', 'Approaching the player'),
                          ('54-Mourning-Blast-Early-Warning', 'Early warning: outline and growing cast fill'),
                          ('55-Mourning-Blast-Late-Warning', 'Late warning: committed blast location'),
                          ('56-Mourning-Blast-Impact', 'Impact: one damage event, followed by recovery')):
        gallery += f'<figure><img loading="lazy" src="{visual_root}{name}.png" alt="{caption}"><figcaption>{caption}</figcaption></figure>'
    gallery += '<p>Frozen production scenes checked at 1600×900 and 1920×1080; these do not establish live combat performance.</p></details>'
    page = page.replace('<input id="filter"', gallery + '<input id="filter"')
    (args.output/'Review.html').write_text(page, encoding='utf-8')
    print(json.dumps(summary,indent=2))


if __name__ == '__main__': main()
