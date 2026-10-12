"""Collect the actual isolated lobby automation report and preserve provenance.

Usage: python Scripts/collect_lobby_native_review.py Saved/Validation/<revision>/Native01
This performs no editor launch and never touches player saves.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import subprocess
from datetime import datetime, timezone

PROJECT = Path(__file__).resolve().parents[1]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def inventory():
    command = ["git", "-c", f"safe.directory={PROJECT.as_posix()}", "-C", str(PROJECT)]
    result = subprocess.run(command + ["ls-files", "-z", "--cached", "--others", "--exclude-standard"],
                            capture_output=True, check=True)
    rows = []
    for name in sorted(set(result.stdout.decode("utf-8").split("\0")) - {""}):
        path = PROJECT / name
        rows.append(dict(path=name, exists=path.is_file(), bytes=path.stat().st_size if path.is_file() else None,
                         sha256=digest(path) if path.is_file() else None))
    return rows


def protected_paths():
    paths = set()
    for saved in (PROJECT / "Saved", PROJECT / "Packaged/Windows/ProjectRogue/Saved"):
        for relative in ("SaveGames", "Reports", "PlaytestReports", "Telemetry"):
            directory = saved / relative
            if directory.is_dir():
                paths.update(path.resolve() for path in directory.rglob("*") if path.is_file())
        for platform in ("Windows", "WindowsEditor"):
            for filename in ("GameUserSettings.ini", "Game.ini"):
                path = saved / "Config" / platform / filename
                if path.is_file():
                    paths.add(path.resolve())
    return paths


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("review", type=Path)
    args = parser.parse_args()
    folder = args.review.resolve()
    folder.relative_to((PROJECT / "Saved/Validation").resolve())
    process = read(folder / "Process.json")
    report = read(Path(process["report"]) / "index.json")
    log = Path(process["log"]).read_text(encoding="utf-8-sig", errors="replace")
    tests = report["tests"]
    paths = [test["fullTestPath"] for test in tests]
    failed = [dict(path=t["fullTestPath"], state=t["state"], warnings=t["warnings"], errors=t["errors"],
                   messages=[e["event"]["message"] for e in t["entries"] if e["event"]["type"] in ("Error", "Warning")])
              for t in tests if t["state"] != "Success" or t["warnings"] or t["errors"]]
    exit_codes = [int(v) for v in re.findall(r"TEST COMPLETE\. EXIT CODE:\s*(-?\d+)", log)]
    # UE's automation shutdown line is evidence of completion. A missing line
    # is incomplete evidence even if a partially written index says success.
    if not exit_codes:
        exit_codes = [int(v) for v in re.findall(r"RequestExitWithStatus\(\d+,\s*(-?\d+),\s*FEngineLoop::Tick.GScopedTestExit", log)]
    protected = read(folder / "ProtectedBefore.json")
    changed = []
    for before in protected:
        path = Path(before["path"])
        if not path.is_file() or digest(path).lower() != before["sha256"].lower() or path.stat().st_size != before["bytes"]:
            changed.append(str(path))
    protected_added = sorted(str(path) for path in protected_paths() - {Path(row["path"]).resolve() for row in protected})
    inputs_before = read(Path(process["source_inventory_before"]))
    inputs_after = inventory()
    before_by_name = {row["path"]: row for row in inputs_before}
    after_by_name = {row["path"]: row for row in inputs_after}
    source_differences = [name for name in sorted(before_by_name.keys() | after_by_name.keys())
                          if before_by_name.get(name) != after_by_name.get(name)]
    module = process.get("module_identity")
    module_unchanged = bool(module and Path(module["path"]).is_file() and
                            digest(Path(module["path"])) == module["sha256"])
    checks = dict(all_tests_cleanly_succeeded=bool(tests) and not failed,
                  unique_test_paths=len(paths) == len(set(paths)),
                  declared_counts_match=(report["succeeded"] == sum(t["state"] == "Success" and not t["warnings"] and not t["errors"] for t in tests)
                                         and len(tests) == sum(report[k] for k in ("succeeded", "succeededWithWarnings", "failed", "notRun", "inProcess"))),
                  completion_logged_with_zero_exit=bool(exit_codes) and all(code == 0 for code in exit_codes),
                  protected_player_files_unchanged=not changed and not protected_added,
                  source_inputs_unchanged=not source_differences,
                  editor_module_unchanged=module_unchanged)
    summary = dict(created_utc=datetime.now(timezone.utc).isoformat(), passed=all(checks.values()),
                   scope="Actual isolated native automation, input provenance and protected-file hashes; rendered artwork and user visual acceptance are separate.",
                   checks=checks, test_count=len(tests), succeeded=report["succeeded"], failed_tests=failed,
                   logged_exit_codes=exit_codes, protected_file_count=len(protected), protected_differences=changed,
                   protected_added=protected_added,
                   source_input_differences=source_differences, source_input_count=len(inputs_after),
                   report=str(Path(process["report"]) / "index.json"), log=process["log"])
    (folder / "InputsAfter.json").write_text(json.dumps(inputs_after, indent=2) + "\n", encoding="utf-8")
    (folder / "NativeSummary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(summary, indent=2))
    return 0 if summary["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
