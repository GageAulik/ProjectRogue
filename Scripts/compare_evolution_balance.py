"""Pair before/after combat measurements without confusing source or build changes.

Pass raw audit batch directories (or Results.jsonl files). Each side is first
validated and summarized independently. A changed description is allowed;
changed purchase identities, timing, target or driver conditions are not.
"""
import argparse
import csv
import html
import json
from pathlib import Path
from statistics import median
from types import SimpleNamespace

from summarize_evolution_max_damage import (
    COMPLETED, budget_of, catalog_names, comparison_errors, purchase_signature, summarize,
)


def identity(row):
    return (row['parent'], row['evolution'], int(row['branch']), row['specialization'],
            row['scenario'], row['seed'], budget_of(row))


def cross_version_errors(before, after):
    """Version hashes should differ; every controlled combat fixture must match."""
    errors = []
    if identity(before) != identity(after):
        errors.append('case identities, specialization, seed or budget differ')
    for row, label in ((before, 'before'), (after, 'after')):
        if row.get('status') not in COMPLETED:
            errors.append(label + ' measurement did not complete')
        # Self-comparison validates duration, source evidence, geometry and manifests.
        errors.extend(label + ': ' + error for error in comparison_errors(row, row))
    for field in ('warmup_seconds', 'measured_seconds', 'measurement_plan', 'target_count', 'target_hp',
                  'enemy_profile', 'driver', 'crowd_radius', 'minimum_spawn_spacing'):
        if before.get(field) != after.get(field):
            errors.append(field + ' differs between versions')
    if purchase_signature(before) != purchase_signature(after):
        errors.append('purchase IDs, rank/rarity route, run level, character or weapon differ')
    if before.get('source_hash_fingerprint') == after.get('source_hash_fingerprint'):
        errors.append('source hashes did not change; not an independent before/after version')
    return errors


def grouped(rows):
    result = {}
    for row in rows:
        result.setdefault(identity(row), []).append(row)
    return result


def change(before, after):
    return 100 * (after / before - 1) if before and after is not None else None


def write_csv(path, rows, columns):
    with path.open('w', newline='', encoding='utf-8') as file:
        writer = csv.DictWriter(file, fieldnames=columns, extrasaction='ignore')
        writer.writeheader()
        writer.writerows(rows)


def compare(before_result, after_result, output, require_coverage=False):
    before, after = before_result['rows'], after_result['rows']
    before_groups, after_groups = grouped(before), grouped(after)
    power_names, evolution_names = catalog_names()
    pairs, unpaired = [], []
    issues = list(before_result['summary']['issues']) + list(after_result['summary']['issues'])
    for key in sorted(set(before_groups) | set(after_groups)):
        old_matches, new_matches = before_groups.get(key, []), after_groups.get(key, [])
        row = (new_matches or old_matches)[0]
        common = {k: row.get(k) for k in ('case_id', 'parent', 'evolution', 'branch', 'specialization', 'scenario', 'seed')}
        common.update(budget=budget_of(row), power_name=power_names.get(row['parent'], row['parent']),
                      evolution_name=evolution_names.get((row['parent'], int(row['branch'])), 'Unevolved'))
        reasons = []
        if len(old_matches) != 1 or len(new_matches) != 1:
            reasons.append(f'unique before/after required; found {len(old_matches)}/{len(new_matches)}')
        else:
            reasons = cross_version_errors(old_matches[0], new_matches[0])
        if reasons:
            unpaired.append(dict(common, reasons=reasons,
                                 before_evidence=[r.get('evidence') for r in old_matches],
                                 after_evidence=[r.get('evidence') for r in new_matches]))
            continue
        old, new = old_matches[0], new_matches[0]
        result = dict(common, status='paired', before_evidence=old['evidence'], after_evidence=new['evidence'],
                      before_source_hash=old['source_hash_fingerprint'], after_source_hash=new['source_hash_fingerprint'])
        metrics = ('damage_per_second', 'resolved_damage_per_second', 'ratio_to_base', 'kills_per_second',
                   'unique_victims', 'victim_coverage_percent', 'observed_damage_overkill_percent',
                   'median_observed_target_life_seconds', 'mean_damage_per_focal_contact',
                   'damage_per_committed_evolution_cast', 'peak_summons', 'peak_projectiles',
                   'controlled_target_seconds', 'slow_weighted_target_seconds', 'crowd_supply_limited', 'wall_seconds')
        for metric in metrics:
            result['before_' + metric] = old.get(metric)
            result['after_' + metric] = new.get(metric)
        result['damage_change_percent'] = change(old['damage_per_second'], new['damage_per_second'])
        result['resolved_change_percent'] = change(old.get('resolved_damage_per_second'), new.get('resolved_damage_per_second'))
        result['peak_summons_change'] = new['peak_summons']-old['peak_summons']
        result['interpretation_flags'] = '; '.join(flag for flag, active in (
            ('target supply limited', old.get('crowd_supply_limited') or new.get('crowd_supply_limited')),
            ('after below matched base', new.get('ratio_to_base') is not None and new['ratio_to_base'] < 1),
            ('after above 5x review guideline', new.get('ratio_to_base') is not None and new['ratio_to_base'] > 5),
            ('no unique within-version base ratio', old.get('ratio_to_base') is None or new.get('ratio_to_base') is None),
        ) if active)
        pairs.append(result)
    coverage = []
    for (parent, branch), name in sorted(evolution_names.items()):
        old = [r for r in before if r['parent'] == parent and int(r['branch']) == branch and r['status'] in COMPLETED]
        new = [r for r in after if r['parent'] == parent and int(r['branch']) == branch and r['status'] in COMPLETED]
        matched = [r for r in pairs if r['parent'] == parent and int(r['branch']) == branch]
        ratios = [r['ratio_to_base'] for r in new if r.get('ratio_to_base') is not None]
        coverage.append(dict(parent=parent, branch=branch, power_name=power_names.get(parent, parent), evolution_name=name,
                             before_cases=len(old), after_cases=len(new), paired_cases=len(matched),
                             after_budgets=','.join(sorted({budget_of(r) for r in new})),
                             after_scenarios=','.join(sorted({r['scenario'] for r in new})),
                             after_seeds=','.join(str(seed) for seed in sorted({r['seed'] for r in new})),
                             after_min_ratio=min(ratios) if ratios else None,
                             after_max_ratio=max(ratios) if ratios else None,
                             review_status='measured and paired' if matched else 'measured; comparison unavailable' if new else 'not measured after changes'))
    covered = sum(bool(row['after_cases']) for row in coverage)
    if require_coverage and covered != len(coverage):
        issues.append(f'Post-change coverage is {covered}/{len(coverage)} Evolutions.')
    if before_result['summary']['failed'] or after_result['summary']['failed']:
        issues.append('One or more input cases failed; inspect the side-specific reports.')
    summary = dict(paired_cases=len(pairs), unpaired_cases=len(unpaired), covered_evolutions=covered,
                   catalog_evolutions=len(coverage), issues=issues, before_cases=len(before), after_cases=len(after),
                   before_sources=sorted({r['source_hash_fingerprint'] for r in before if r.get('source_hash_fingerprint')}),
                   after_sources=sorted({r['source_hash_fingerprint'] for r in after if r.get('source_hash_fingerprint')}),
                   method='Matching seed/budget/rank/rarity receipts, target/driver profile and timing. Versions intentionally differ in source hashes; each same-version Evolution/base ratio requires identical source hashes. Changed names/descriptions do not change identity. Unpaired evidence never receives a before/after percentage.')
    (output/'Comparison.json').write_text(json.dumps(dict(summary=summary, pairs=pairs, unpaired=unpaired, coverage=coverage), indent=2), encoding='utf-8')
    columns = ['power_name', 'evolution_name', 'parent', 'evolution', 'branch', 'specialization', 'budget', 'scenario', 'seed',
               'before_damage_per_second', 'after_damage_per_second', 'damage_change_percent',
               'before_resolved_damage_per_second', 'after_resolved_damage_per_second', 'resolved_change_percent',
               'before_ratio_to_base', 'after_ratio_to_base', 'before_kills_per_second', 'after_kills_per_second',
               'before_observed_damage_overkill_percent', 'after_observed_damage_overkill_percent',
               'before_median_observed_target_life_seconds', 'after_median_observed_target_life_seconds',
               'before_peak_summons', 'after_peak_summons', 'before_unique_victims', 'after_unique_victims',
               'before_controlled_target_seconds', 'after_controlled_target_seconds', 'interpretation_flags',
               'before_evidence', 'after_evidence', 'before_source_hash', 'after_source_hash']
    write_csv(output/'Comparison.csv', pairs, columns)
    write_csv(output/'EvolutionCoverage.csv', coverage, list(coverage[0]) if coverage else ['parent', 'branch'])
    text = ['# Evolution balance comparison', '',
            f'{len(pairs)} valid before/after pairs; {len(unpaired)} unmatched or noncomparable records. '
            f'{covered}/{len(coverage)} Evolutions measured after changes.', '', summary['method'], '',
            'Target-supply ceilings and high overkill can hide throughput changes. Contact and cast ratios are supporting metrics; '
            'cast ratios are not individually traced casts. Moving boss fixtures suppress attacks and phase gates; they do not predict human boss-clear times. '
            'Headless audit wall time is not gameplay frame time.', '',
            '| Evolution | Build / fixture | Before DPS | After DPS | Change | After vs base |',
            '|---|---|---:|---:|---:|---:|']
    for row in sorted(pairs, key=lambda r: (r['parent'], r['branch'], r['budget'], r['scenario'], r['specialization'], r['seed'])):
        if not row['branch']:
            continue
        ratio = f"{row['after_ratio_to_base']:.2f}×" if row['after_ratio_to_base'] is not None else 'n/a'
        delta = f"{row['damage_change_percent']:+.1f}%" if row['damage_change_percent'] is not None else 'n/a'
        text.append(f"| {row['evolution_name']} | {row['specialization']} / {row['budget']} / {row['scenario']} / {row['seed']} | "
                    f"{row['before_damage_per_second']:,.0f} | {row['after_damage_per_second']:,.0f} | {delta} | {ratio} |")
    text += ['', '## Coverage', ''] + [f"- {r['evolution_name']}: {r['review_status']} ({r['after_cases']} after, {r['paired_cases']} paired)." for r in coverage]
    text += ['', '## Validation findings', ''] + (['- '+issue for issue in issues] or ['No automated findings.'])
    text += ['', '## Unpaired evidence', ''] + [f"- {r['case_id']} / seed {r['seed']}: {'; '.join(r['reasons'])}" for r in unpaired]
    (output/'Report.md').write_text('\n'.join(text)+'\n', encoding='utf-8')
    cells = lambda row: '<tr>' + ''.join('<td>'+html.escape(str(row.get(key, '')))+'</td>' for key in columns[:21])+'</tr>'
    page = '<!doctype html><meta charset="utf-8"><title>Evolution balance comparison</title><style>body{font:14px system-ui;background:#121719;color:#eee;margin:24px}input{font:inherit;padding:8px;width:480px}table{border-collapse:collapse;font-variant-numeric:tabular-nums}th,td{padding:8px;border-bottom:1px solid #394043;white-space:nowrap}th{position:sticky;top:0;background:#283033}a{color:#f3cf82}</style>'
    page += f'<h1>Evolution balance comparison</h1><p>{len(pairs)} valid pairs; {covered}/{len(coverage)} Evolutions measured after changes.</p><p>'+html.escape(summary['method'])+'</p>'
    page += '<p><a href="Report.md">Report</a> · <a href="Comparison.csv">Comparison CSV</a> · <a href="EvolutionCoverage.csv">All Evolutions</a> · <a href="Comparison.json">Complete evidence</a></p><input id="filter" placeholder="Filter power, budget or fixture"><table><thead><tr>'
    page += ''.join('<th>'+html.escape(key)+'</th>' for key in columns[:21])+'</tr></thead><tbody>'+''.join(cells(row) for row in pairs)+'</tbody></table><script>document.querySelector("#filter").oninput=e=>{for(const r of document.querySelector("tbody").rows)r.hidden=!r.textContent.toLowerCase().includes(e.target.value.toLowerCase())};</script>'
    (output/'Review.html').write_text(page, encoding='utf-8')
    print(json.dumps(summary))
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before', nargs='+', type=Path, required=True)
    parser.add_argument('--after', nargs='+', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--require-all-evolutions', action='store_true')
    parser.add_argument('--replace-incomplete', action=argparse.BooleanOptionalAction, default=True,
                        help='Replace incomplete rows with later successful retries; enabled by default. Successful duplicates remain errors.')
    parser.add_argument('--match-before-to-after', action='store_true',
                        help='Limit the before side to case IDs present after changes; useful when reusing the larger 696-case reference.')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    inputs = {}
    for side in ('after', 'before'):
        case_ids = sorted({row['case_id'] for row in inputs['after']['rows']}) if side == 'before' and args.match_before_to_after else None
        inputs[side] = summarize(SimpleNamespace(results=getattr(args, side), output=args.output/side.title(),
                                                expected=None, case_id=case_ids, replace_incomplete=args.replace_incomplete))
    result = compare(inputs['before'], inputs['after'], args.output, args.require_all_evolutions)
    if result['issues']:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
