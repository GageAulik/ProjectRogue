"""Compare completed isolated scenarios; never treat shortened runs as loot-rate proof."""
import argparse, json
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--before',type=Path,required=True);p.add_argument('--after',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
before=json.loads(a.before.read_text(encoding='utf-8-sig'));after=json.loads(a.after.read_text(encoding='utf-8-sig'))
if isinstance(before,dict):before=[before]
if isinstance(after,dict):after=[after]
old={r['Case']:r for r in before};rows=[]
for case in after:
    previous=old[case['Case']]
    assert case['Seed']==previous['Seed']
    # The initial baseline driver recorded no HostRank field and had no Host
    # override; its saved command line and isolated profiles use rank zero.
    assert case['HostRank']==previous.get('HostRank',0)
    assert len(previous['Results'])==len(case['Results']), 'Mismatched attempt count'
    for index,(b,n) in enumerate(zip(previous['Results'],case['Results'])):
        assert b['character']==n['character'] and b['scenario']==n['scenario'], 'Mismatched scenario'
        rows.append({'case':case['Case'],'attempt':index,'scenario':n['scenario'],'seed':case['Seed'],
          'before':{k:b.get(k) for k in ('outcome','run_seconds','kills','loot_collected','actual_damage_taken')},
          'after':{k:n.get(k) for k in ('outcome','run_seconds','kills','loot_collected','actual_damage_taken','actual_healing','healing_sources','collected_scrolls','weapon_upgrade_choices','invalid_choice_offers','invalid_acquisition_changes')},
          'both_completed':b['outcome']=='victory' and n['outcome']=='victory'})
report={'method':'Autonomous real-combat scenarios with matched seeds and starting profile parameters. Not human win-rate evidence; changed catalog/reward rolls can change offers. Shortened defeats do not establish a loot-rate ratio. Fresh retries contain earned rewards and are separate from initial fresh attempts. Optional world interactions are canceled by this driver.', 'rows':rows}
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2),encoding='utf-8')
for r in rows:
    b,n=r['before'],r['after']
    print(f"{r['case']} [{r['scenario']}] {b['outcome']} {b['run_seconds']:.0f}s/{b['loot_collected']}gear -> {n['outcome']} {n['run_seconds']:.0f}s/{n['loot_collected']}gear, healing={n['actual_healing']}")
