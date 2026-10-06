"""Summarize completed Passage balance fixtures without rewriting their verdicts.

Example: python Scripts/summarize_passage_balance.py --prefix Passage01 --prefix Passage02
Prefixes are ordered: later completed, valid measurements supersede earlier ones
case by case. Failed and pending attempts remain visible in provenance.
"""
import argparse
from collections import Counter, defaultdict
from datetime import datetime, timezone
import hashlib
import html
import json
import math
import os
from pathlib import Path
from urllib.parse import quote


ROOT = Path(__file__).resolve().parents[1]
ARMS = ("Before", "HealthOnly", "PowerOnly", "Combined")
METRICS = ("damage_per_second", "resolved_damage_per_second", "hits", "kills",
           "unique_victims", "overkill", "controlled_target_seconds",
           "slow_weighted_target_seconds", "live_target_seconds", "driver_damage",
           "driver_kills", "real_kills", "min_live_enemies", "runtime_casts",
           "mean_damage_per_focal_contact", "damage_per_committed_evolution_cast")
LIMITATIONS = [
    "These are fixed-window combat fixtures, not survival tests, win rates, or full-run replays. Enemy attacks are suppressed.",
    "Neutral pairs isolate the power changes with legacy enemy health held constant. The reported loadout has four separate power/health arms.",
    "Reported Keiana reconstructs the final loadout. Historical purchase order, hidden fractional gear rolls and chosen Evolution branches are unknown; each branch is tested separately.",
    "Actual DPS is floating-point enemy HP lost; resolved DPS is damage before remaining-HP clipping and float quantization. Mortal kills depend on the 0.5-second replacement interval.",
    "Control target-seconds and slow-weighted seconds include the whole loadout, not solely the focal power. Supporting damage includes the basic attack and other powers.",
    "A passed zero-focal-damage result is valid in focused/reported fixtures: contact geometry or competing powers can deny focal hits. Historical zero_damage failures remain failed until replaced by a completed valid rerun.",
    "Mean completed victim life is spawn-to-death time, excluding targets born before the measured window and unfinished lives. It is not a full boss encounter duration; boss attacks and phase gates are suppressed in these fixtures.",
    "Maximum-investment fixtures do not claim normal-run attainability. Early/mid/late budgets buy 3/8/16 improvements. Seeds remain separate; no confidence intervals are inferred from two seeds.",
    "Source manifests are recorded snapshots; they do not independently prove which DLL was loaded. Consult the build/binary evidence alongside the raw runs.",
]


def read_json(path, errors, required=False):
    if not path.exists():
        if required:
            errors.append(f"Missing {path.name}")
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8-sig"))
    except (ValueError, OSError) as exc:
        errors.append(f"Unreadable {path.name}: {exc}")
        return None


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.exists() else None


def number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value)


def measurement_errors(row, method):
    errors = []
    if row.get("status") != "passed":
        errors.append(f"{row.get('status', 'missing status')}: {row.get('error', '')}")
    if row.get("build", {}).get("success") is not True:
        errors.append("Build fixture did not succeed")
    if row.get("geometry_clear") is not True:
        errors.append("Geometry was not verified clear")
    for key in ("warmup_seconds", "measured_seconds"):
        if not number(row.get(key)) or row[key] != method.get(key):
            errors.append(f"{key} differs from plan")
    for key in ("damage", "resolved_damage", "damage_per_second", "resolved_damage_per_second", "hits", "kills"):
        if not number(row.get(key)) or row[key] < 0:
            errors.append(f"Invalid {key}")
    for key in METRICS:
        value = row.get(key)
        if value is not None and (not number(value) or value < 0):
            errors.append(f"Invalid {key}")
    duration = row.get("measured_seconds", 0)
    if number(duration) and duration > 0:
        for total, rate in (("damage", "damage_per_second"), ("resolved_damage", "resolved_damage_per_second")):
            if number(row.get(total)) and number(row.get(rate)) and not math.isclose(row[total] / duration, row[rate], rel_tol=1e-8, abs_tol=1e-6):
                errors.append(f"{rate} does not match ledger/window")
    else:
        errors.append("Empty measurement window")
    if row.get("seed") != method.get("seed"):
        errors.append("Seed differs from plan")
    return errors


def load_run(path):
    errors = []
    method = read_json(path / "Method.json", errors) or {}
    report = read_json(path / "Report.json", errors) or {}
    process = read_json(path / "ProcessResult.json", errors) or {}
    progress = read_json(path / "Progress.json", errors) or {}
    automation = read_json(path / "Automation/index.json", errors) or {}
    source_state = read_json(path / "SourceState.json", errors) or {}
    rows = []
    ledger = path / "Results.jsonl"
    if ledger.exists():
        for line_number, line in enumerate(ledger.read_text(encoding="utf-8-sig").splitlines(), 1):
            if not line.strip():
                continue
            try:
                rows.append(json.loads(line))
            except ValueError:
                errors.append(f"Invalid Results.jsonl line {line_number}")
    report_rows = report.get("cases", [])
    if report and rows != report_rows:
        errors.append("Results.jsonl differs from Report.json cases")
    ids = [row.get("case_id") for row in rows]
    if len(ids) != len(set(ids)) or any(not value for value in ids):
        errors.append("Duplicate or missing case IDs")
    expected = method.get("selected_cases", report.get("expected", progress.get("expected")))
    finished = (report.get("complete") is True and report.get("completed") == expected == len(rows)
                and report.get("expected") == expected)
    if report.get("complete") is True and not finished:
        errors.append("Completed report has inconsistent row counts")
    raw_counts = dict(Counter(row.get("status", "missing") for row in rows))
    failed_rows = sum(value for key, value in raw_counts.items() if key != "passed")
    if report and report.get("failed") != failed_rows:
        errors.append("Report failure count differs from raw case statuses")
    if automation.get("failed", 0) and not failed_rows:
        errors.append("Automation failed despite passing case rows")
    process_ok = process.get("ExitCode") == 0 and process.get("Stalled") is False
    finalized = finished and process_ok and not errors
    status = ("complete_with_failures" if failed_rows else "complete") if finalized else "pending"
    if errors or (process and not process_ok):
        status = "invalid_or_failed"
    info = dict(label=path.name, directory=str(path), status=status, expected=expected,
                recorded=len(rows), raw_status_counts=raw_counts, report_failed=report.get("failed"),
                progress_status=progress.get("status"), process=process,
                automation_failed=automation.get("failed"), errors=errors, accepted=0,
                source_commit=source_state.get("SourceCommit"), editor_module_sha256=source_state.get("EditorModuleSHA256"),
                rejected_cases=[], method={key: method.get(key) for key in (
                    "legacy_power_balance", "legacy_enemy_health", "reported_build_fixture",
                    "seed", "simulation_hz", "warmup_seconds", "measured_seconds", "filters")},
                evidence_hashes={name: sha(path / name) for name in (
                    "Results.jsonl", "Report.json", "Method.json", "SourceHashes.json")})
    candidates = []
    for row in rows:
        row_errors = measurement_errors(row, method)
        if row_errors:
            info["rejected_cases"].append(dict(case_id=row.get("case_id"), errors=row_errors))
        reported = bool(method.get("reported_build_fixture"))
        legacy_power, legacy_health = method.get("legacy_power_balance"), method.get("legacy_enemy_health")
        if not isinstance(legacy_power, bool) or not isinstance(legacy_health, bool):
            row_errors.append("Missing balance switches")
        if reported:
            arm = {(True, True): "Before", (True, False): "HealthOnly",
                   (False, True): "PowerOnly", (False, False): "Combined"}.get((legacy_power, legacy_health), "Unknown")
        else:
            arm = "Before" if legacy_power else "After"
            if legacy_health is not True:
                row_errors.append("Neutral comparison requires unchanged enemy health")
        scope = "reported" if reported else "neutral"
        accepted = finalized and not row_errors
        info["accepted"] += int(accepted)
        candidates.append(dict(scope=scope, arm=arm, row=row, method=method, run=path.name,
                               valid=accepted, errors=row_errors, run_status=status))
    return info, candidates


def purchase_identity(row):
    build = row.get("build", {})
    owned = sorted((e.get("id"), e.get("rank"), e.get("rarity_index")) for e in build.get("owned_entries", []))
    route = [(e.get("id"), e.get("rank_before"), e.get("rank_after"), e.get("offered_rarity_index"),
              e.get("rarity_after_index"), e.get("choice_source"), e.get("accepted")) for e in build.get("purchase_order", [])]
    return (build.get("budget"), build.get("run_level"), build.get("reported_fixture"), owned, route)


def pair_errors(before, after, changed_health=False):
    errors = []
    for key in ("case_id", "seed", "parent", "branch", "specialization", "scenario", "budget", "target_count", "driver"):
        if before["row"].get(key) != after["row"].get(key):
            errors.append(f"Mismatched {key}")
    for key in ("simulation_hz", "warmup_seconds", "measured_seconds"):
        if before["method"].get(key) != after["method"].get(key):
            errors.append(f"Mismatched {key}")
    if purchase_identity(before["row"]) != purchase_identity(after["row"]):
        errors.append("Mismatched purchased build")
    if not changed_health:
        for key in ("target_hp", "enemy_profile"):
            if before["row"].get(key) != after["row"].get(key):
                errors.append(f"Mismatched {key}")
    else:
        # A health arm changes Life only, never enemy identity, encounter time,
        # resistance, or the older difficulty/map factors.
        allowed = {"production_hp", "passage_health_multiplier"}
        profiles = [{key: value for key, value in candidate["row"].get("enemy_profile", {}).items()
                     if key not in allowed} for candidate in (before, after)]
        if not profiles[0] or profiles[0] != profiles[1]:
            errors.append("Mismatched invariant enemy profile in health comparison")
    return errors


def concise(candidate):
    row = candidate["row"]
    result = {key: row.get(key) for key in METRICS}
    result.update(run=candidate["run"], status=row.get("status"), measured_seconds=row.get("measured_seconds"),
                  zero_focal_damage=row.get("damage") == 0, target_hp=row.get("target_hp"),
                  enemy_profile=row.get("enemy_profile"), focal_cadence_seconds=row.get("build", {}).get("focal_cadence_seconds"))
    result["supporting_dps"] = row.get("driver_damage", 0) / row["measured_seconds"]
    result["total_main_target_dps"] = result["damage_per_second"] + result["supporting_dps"]
    lives = [v["life_seconds_at_death"] for v in row.get("victim_damage", [])
             if v.get("life_seconds_at_death", -1) > 0 and
             v.get("death_seconds", -1) - v["life_seconds_at_death"] >= -0.0001]
    result["completed_victim_lives"] = len(lives)
    result["mean_completed_victim_life_seconds"] = sum(lives) / len(lives) if lives else None
    return result


def delta(before, after):
    result = {}
    for key in ("damage_per_second", "resolved_damage_per_second", "hits", "kills", "controlled_target_seconds"):
        old, new = before[key], after[key]
        result[key] = dict(before=old, after=new, difference=new - old,
                           ratio=new / old if old else None,
                           percent_change=100 * (new / old - 1) if old else None)
    return result


def summarize(runs, candidates, expected_neutral, expected_reported):
    grouped = defaultdict(lambda: defaultdict(list))
    for candidate in candidates:
        row = candidate["row"]
        grouped[candidate["scope"], row.get("case_id"), row.get("seed")][candidate["arm"]].append(candidate)
    neutral, reported = [], []
    for (scope, case_id, seed), arms in sorted(grouped.items(), key=lambda item: tuple(str(value) for value in item[0])):
        exemplar = next(iter(arms.values()))[-1]["row"]
        item = {key: exemplar.get(key) for key in ("parent", "evolution", "branch", "specialization", "scenario")}
        item.update(case_id=case_id, seed=seed, budget=exemplar.get("build", {}).get("budget", exemplar.get("budget")),
                    arms={}, attempts={}, comparisons={})
        selected = {}
        for arm in (ARMS if scope == "reported" else ("Before", "After")):
            attempts = arms.get(arm, [])
            eligible = [candidate for candidate in attempts if candidate["valid"]]
            if eligible:
                selected[arm] = eligible[-1]
                item["arms"][arm] = concise(eligible[-1])
            item["attempts"][arm] = [dict(run=c["run"], status=c["row"].get("status"),
                                         eligible=c["valid"], run_status=c["run_status"], errors=c["errors"])
                                      for c in attempts]
        comparisons = [("Before", "After")] if scope == "neutral" else [
            ("Before", "HealthOnly"), ("Before", "PowerOnly"), ("Before", "Combined"), ("HealthOnly", "Combined")]
        for before, after in comparisons:
            name = before + "_to_" + after
            if before not in selected or after not in selected:
                item["comparisons"][name] = dict(status="pending", missing=[a for a in (before, after) if a not in selected])
                continue
            changes_health = selected[before]["method"]["legacy_enemy_health"] != selected[after]["method"]["legacy_enemy_health"]
            errors = pair_errors(selected[before], selected[after], changes_health)
            item["comparisons"][name] = dict(status="invalid" if errors else "paired", errors=errors,
                                            metrics=delta(item["arms"][before], item["arms"][after]) if not errors else {})
        (reported if scope == "reported" else neutral).append(item)
    paired = sum(row["comparisons"]["Before_to_After"]["status"] == "paired" for row in neutral)
    reported_complete = sum(len(row["arms"]) == 4 and all(c["status"] == "paired" for c in row["comparisons"].values()) for row in reported)
    counts = dict(runs=dict(Counter(run["status"] for run in runs)),
                  raw_rows=sum(run["recorded"] for run in runs), accepted_measurement_attempts=sum(run["accepted"] for run in runs),
                  selected_measurements=sum(len(row["arms"]) for row in neutral + reported),
                  raw_failures=sum(sum(n for status, n in run["raw_status_counts"].items() if status != "passed") for run in runs),
                  neutral_expected_pairs=expected_neutral, neutral_observed_cases=len(neutral), neutral_paired=paired,
                  neutral_unpaired_or_not_yet_seen=max(0, expected_neutral - paired),
                  reported_expected_cases=expected_reported, reported_observed_cases=len(reported), reported_four_arm_complete=reported_complete,
                  reported_incomplete_or_not_yet_seen=max(0, expected_reported - reported_complete),
                  reported_selected_arms=dict(Counter(arm for row in reported for arm in row["arms"])))
    return dict(generated_utc=datetime.now(timezone.utc).isoformat(), counts=counts, limitations=LIMITATIONS,
                runs=runs, neutral=neutral, reported=reported)


def format_number(value):
    if value is None:
        return "—"
    return f"{value:,.2f}" if isinstance(value, (int, float)) else html.escape(str(value))


def write_html(summary, output):
    esc = html.escape
    counts = summary["counts"]
    parts = ["<!doctype html><meta charset='utf-8'><title>Passage balance review</title><style>",
             "body{background:#10171d;color:#e9edef;font:15px system-ui;margin:30px}h1,h2{color:#e0bc71}table{border-collapse:collapse;width:100%;margin:16px 0}th,td{border-bottom:1px solid #35424c;padding:8px;text-align:left}th{background:#20303b;position:sticky;top:0}small{color:#a7b9c4}a{color:#83d1ee}summary{cursor:pointer}.scroll{overflow:auto}input{padding:10px;width:360px;max-width:80%}.pending{color:#edbe67}</style>",
             "<h1>Passage balance review</h1>", f"<p>Updated {esc(summary['generated_utc'])}. Raw ledgers remain unchanged.</p>",
             f"<p><b>{counts['neutral_paired']}/{counts['neutral_expected_pairs']} neutral pairs</b>; "
             f"<b>{counts['reported_four_arm_complete']}/{counts['reported_expected_cases']} complete four-arm reported cases</b>. "
             f"{counts['raw_failures']} historical failed measurements retained.</p>",
             "<p><a href='Comparison.json'>Comparison JSON and full provenance</a></p><details open><summary>How to read these results</summary><ul>"]
    parts += [f"<li>{esc(item)}</li>" for item in summary["limitations"]]
    parts += ["</ul></details><h2>Measured damage change</h2><p>Maximum investment against 250 durable targets, with enemy health held constant:</p><ul>"]
    for parent, name in (("BirdSwarm", "Bird Swarm"), ("StoneWard", "Stone Ward")):
        changes = [row["comparisons"]["Before_to_After"].get("metrics", {}).get("damage_per_second", {}).get("percent_change")
                   for row in summary["neutral"] if row["parent"] == parent and row["scenario"] == "durable250" and row["budget"] == "max"]
        cuts = [-value for value in changes if value is not None]
        if cuts:
            parts.append(f"<li>{name}: {min(cuts):.1f}–{max(cuts):.1f}% less total damage per second across measured builds.</li>")
    parts += ["</ul><p>These dense-crowd ceilings are not single-target damage or a prediction of a normal run.</p><h2>Runs</h2><table><tr><th>Run</th><th>Status</th><th>Recorded / expected</th><th>Accepted</th><th>Raw verdicts</th></tr>"]
    for run in summary["runs"]:
        parts.append(f"<tr><td>{esc(run['label'])}</td><td>{esc(run['status'])}</td><td>{run['recorded']} / {run['expected']}</td><td>{run['accepted']}</td><td>{esc(str(run['raw_status_counts']))}</td></tr>")
    parts += ["</table>"]
    if summary.get("visuals"):
        parts += ["<h2>World and pickup captures</h2><p>Existing 1600 × 900 rendered captures, reviewed separately from the damage fixtures. Select a capture to inspect it at full resolution.</p><div style='display:flex;gap:16px;flex-wrap:wrap'>"]
        for capture in summary["visuals"]:
            url = quote(os.path.relpath(capture["path"], output).replace(os.sep, "/"), safe="/:")
            parts.append(f"<figure style='margin:0;width:480px;max-width:100%'><a href='{url}'><img src='{url}' loading='lazy' style='width:100%' alt='{esc(capture['caption'])}'></a><figcaption>{esc(capture['caption'])}</figcaption></figure>")
        parts.append("</div>")
    parts += ["<input id='filter' placeholder='Filter spell, branch, scenario, seed…' oninput=\"document.querySelectorAll('tr.case').forEach(r=>r.hidden=!r.textContent.toLowerCase().includes(this.value.toLowerCase()))\">",
              "<h2>Neutral power changes</h2><p>Each row compares the same case, seed and purchased build with unchanged enemy health. Missing or invalid pairs have no calculated change.</p>",
              "<div class='scroll'><table><tr><th>Case / seed</th><th>Status</th><th>Actual DPS before → after</th><th>Resolved DPS before → after</th><th>Actual change</th><th>Hits</th><th>Kills</th><th>Control seconds</th></tr>"]
    for row in summary["neutral"]:
        before, after = row["arms"].get("Before", {}), row["arms"].get("After", {})
        comparison = row["comparisons"]["Before_to_After"]
        def pair(key):
            return format_number(before.get(key)) + " → " + format_number(after.get(key))
        change = comparison.get("metrics", {}).get("damage_per_second", {}).get("percent_change")
        parts.append(f"<tr class='case'><td>{esc(row['case_id'])}<br><small>seed {row['seed']}</small></td><td>{comparison['status']}</td><td>{pair('damage_per_second')}</td><td>{pair('resolved_damage_per_second')}</td><td>{format_number(change)}{'%' if change is not None else ''}</td><td>{pair('hits')}</td><td>{pair('kills')}</td><td>{pair('controlled_target_seconds')}</td></tr>")
    parts += ["</table></div><h2>Reported Keiana: four independent arms</h2><p>Before = old powers + old health; HealthOnly = old powers + new health; PowerOnly = new powers + old health; Combined = both changes. Supporting DPS is separate from focal DPS.</p>",
              "<div class='scroll'><table><tr><th>Case / seed</th><th>Arm</th><th>Actual DPS</th><th>Resolved DPS</th><th>Supporting DPS</th><th>Hits / kills</th><th>Control / slow-weighted seconds</th><th>Target HP</th><th>Mean completed life / samples</th></tr>"]
    for row in summary["reported"]:
        for arm in ARMS:
            measurement = row["arms"].get(arm, {})
            parts.append(f"<tr class='case'><td>{esc(row['case_id'])}<br><small>seed {row['seed']}</small></td><td>{arm}{' — pending' if not measurement else ''}</td><td>{format_number(measurement.get('damage_per_second'))}</td><td>{format_number(measurement.get('resolved_damage_per_second'))}</td><td>{format_number(measurement.get('supporting_dps'))}</td><td>{format_number(measurement.get('hits'))} / {format_number(measurement.get('kills'))}</td><td>{format_number(measurement.get('controlled_target_seconds'))} / {format_number(measurement.get('slow_weighted_target_seconds'))}</td><td>{format_number(measurement.get('target_hp'))}</td><td>{format_number(measurement.get('mean_completed_victim_life_seconds'))}s / {measurement.get('completed_victim_lives', 0)}</td></tr>")
    parts += ["</table></div><details><summary>Rejected or pending measurements</summary><pre>"]
    parts.append(esc(json.dumps([{k: run[k] for k in ("label", "status", "errors", "rejected_cases")} for run in summary["runs"] if run["errors"] or run["rejected_cases"] or run["status"] == "pending"], indent=2)))
    parts.append("</pre></details>")
    (output / "Review.html").write_text("\n".join(parts), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT / "Saved/Validation/EvolutionMaxDamage")
    parser.add_argument("--prefix", action="append", help="Ordered run prefixes; later valid cases supersede earlier cases")
    parser.add_argument("--output", type=Path, default=ROOT / "Saved/Validation/PassageBalance-20261002")
    parser.add_argument("--expected-neutral-pairs", type=int, default=96)
    parser.add_argument("--expected-reported-cases", type=int, default=12)
    parser.add_argument("--visual-dir", type=Path, default=ROOT / "Saved/Validation/MourningCauseway/Runs/PassageVisual02/User/Saved/Validation/MourningCauseway/Visual/PassageVisual02")
    args = parser.parse_args()
    prefixes = args.prefix or ["Passage01", "Passage02", "Passage03"]
    paths = []
    for prefix in prefixes:
        paths += [path for path in sorted(args.root.glob(prefix + "-*")) if path.is_dir() and path not in paths]
    runs, candidates = [], []
    for path in paths:
        run, measurements = load_run(path)
        runs.append(run)
        candidates.extend(measurements)
    summary = summarize(runs, candidates, args.expected_neutral_pairs, args.expected_reported_cases)
    summary["prefix_order"] = prefixes
    summary["visuals"] = [dict(path=str(args.visual_dir / (name + ".png")), caption=caption) for name, caption in (
        ("19-West-Chalice", "Western Divine Spark, sealed and surrounded by its guardians"),
        ("48-Far-West-Court-Damaged-Crowd", "Far western court with damaged enemies and health bars"),
        ("51-Far-East-Court-Streamed-Join", "Far eastern court and the streamed bridge join"),
        ("52-Mobile-Idol-First-Step", "Mourning Idol: first movement sample"),
        ("53-Mobile-Idol-Second-Step", "Mourning Idol: later movement sample")) if (args.visual_dir / (name + ".png")).exists()]
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "Comparison.json").write_text(json.dumps(summary, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    write_html(summary, args.output)
    print(json.dumps(summary["counts"], indent=2))


if __name__ == "__main__":
    main()
