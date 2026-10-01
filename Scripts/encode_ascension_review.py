"""Encode real-game frame sequences with their recorded capture conditions."""
import argparse
import html
import json
import shutil
import subprocess
from pathlib import Path


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def find_launch_record(source, explicit=()):
    """Accept only a launch record that names this exact report, not a label guess."""
    report_path = (source / "Report.json").resolve()
    candidates = list(explicit) + [source / "Process.json", source.parent / "Process.json"]
    candidates += [ancestor / (source.name + "-Process.json") for ancestor in source.parents]
    for path in dict.fromkeys(candidates):
        if not path.is_file():
            continue
        record = read_json(path)
        named_report = record.get("Report")
        if named_report and Path(named_report).resolve() == report_path:
            return record, str(path.resolve())
    return {}, None


def capture_metadata(clip, report, source, explicit=()):
    launch, launch_path = find_launch_record(source, explicit)
    fixture = report.get("fixture", "")
    motion = report.get("target_motion")
    if motion not in ("moving", "stationary"):
        text = fixture.lower()
        motion = "moving" if "moving targets" in text else "stationary" if "stationary enemies" in text else None
    boss = report.get("boss_scene", launch.get("Boss"))
    invested = report.get("invested_scene", launch.get("Invested"))
    reduced = report.get("reduced_effects", launch.get("Reduced"))
    scene = "single boss" if boss is True else "crowd" if boss is False else None
    if scene is None and "enemies including an elite" in fixture.lower():
        scene = "crowd with an elite"
    fps = report.get("capture_fps", launch.get("CaptureFPS"))
    assert isinstance(fps, (int, float)) and fps > 0, (source, "Missing positive capture FPS")
    seconds = clip.get("seconds")
    observations = clip.get("frame_observations", [])
    if seconds is None and observations:
        seconds = observations[-1]["time"] - observations[0]["time"]
    return {
        "source_report": str(source / "Report.json"), "source_process": launch_path,
        "fixture": fixture, "scene": scene, "target_motion": motion,
        "investment": "additional upgrades" if invested is True else "default fixture upgrades" if invested is False else None,
        "effects": "reduced" if reduced is True else "full" if reduced is False else None,
        "seconds": seconds, "capture_fps": fps,
        "simulation_hz": report.get("simulation_hz", launch.get("SimulationHz")),
        "camera_width": report.get("camera_width"),
        "normal_zoom_verified": any(check.startswith("PASS Normal gameplay zoom retained") for check in report.get("checks", [])),
    }


def caption(metadata):
    conditions = []
    if metadata["seconds"] is not None:
        conditions.append(f'{metadata["seconds"]:g} seconds simulated at {metadata["capture_fps"]:g} captured FPS')
    else:
        conditions.append(f'{metadata["capture_fps"]:g} captured FPS; simulation duration unrecorded')
    if metadata["normal_zoom_verified"]:
        conditions.append("normal gameplay zoom verified")
    elif metadata["camera_width"] is not None:
        conditions.append(f'camera width {metadata["camera_width"]:g}; normal-zoom check unrecorded')
    conditions.append(" ".join(filter(None, [metadata["target_motion"], metadata["scene"]])) or "target conditions unrecorded")
    conditions.append(metadata["investment"] or "upgrade conditions unrecorded")
    conditions.append(f'{metadata["effects"]} effects' if metadata["effects"] else "effects setting unrecorded")
    return "; ".join(conditions) + "."


def validate_replaced_failures(report, root, clips):
    """Only an exact, successfully recaptured damage failure can be superseded."""
    failures = [entry for entry in report.get("checks", []) if entry.startswith("FAIL ")]
    assert len(failures) == report.get("failures", 0), ("Capture failure count/checks disagree", str(root))
    superseded = []
    prefix = "FAIL Recorded actual enemy damage: "
    for failure in failures:
        assert failure.startswith(prefix), ("Capture check cannot be overridden", failure, str(root))
        branch = failure.removeprefix(prefix)
        branch_id = "PowerAscension." + branch
        assert branch_id in clips, ("Failed branch has no captured clip", branch)
        clip, source, replacement = clips[branch_id]
        assert source.resolve() != root.resolve() and replacement.get("failures", 0) == 0, ("Failed branch requires a passing replacement", branch)
        assert clip.get("actual_damage", 0) > 0, ("Replacement must record actual enemy damage", branch)
        superseded.append({"failed_check": failure, "original_report": str(root / "Report.json"),
                           "replacement_report": str(source / "Report.json"), "clip_id": branch_id})
    return superseded


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("--override", type=Path, action="append", default=[])
    parser.add_argument("--output", type=Path)
    parser.add_argument("--process-record", type=Path, action="append", default=[])
    args = parser.parse_args()
    root = args.folder.resolve()
    report = read_json(root / "Report.json")
    destination = (args.output or root).resolve()
    destination.mkdir(parents=True, exist_ok=True)
    previous_path = destination / "Manifest.json"
    previous = read_json(previous_path) if previous_path.is_file() else {}
    previous_clips = {clip["id"]: clip for clip in previous.get("clips", [])}
    ffmpeg = Path(__file__).resolve().parents[1] / ".tools/animation/imageio_ffmpeg/binaries/ffmpeg-win-x86_64-v7.1.exe"
    assert ffmpeg.is_file()
    clips = {clip["id"]: (clip, root, report) for clip in report.get("clips", [])}
    reports = [str(root / "Report.json")]
    ui_root = root
    for override in args.override:
        source = override.resolve()
        replacement = read_json(source / "Report.json")
        assert replacement.get("failures", 0) == 0, ("Replacement capture checks failed", str(source))
        assert not any(check.startswith("FAIL ") for check in replacement.get("checks", [])), ("Replacement contains a failed check", str(source))
        for clip in replacement.get("clips", []):
            assert clip["id"] in clips, ("Unexpected replacement branch", clip["id"])
            clips[clip["id"]] = (clip, source, replacement)
        reports.append(str(source / "Report.json"))
        if len(list(source.glob("UI-*.png"))) == 12:
            ui_root = source
    superseded_failures = validate_replaced_failures(report, root, clips)
    cards, manifest = [], []
    for clip, source, source_report in clips.values():
        name = clip["id"].removeprefix("PowerAscension.")
        frames = sorted(source.glob(name + "-*.png")) or sorted((source / name).glob("*.png"))
        assert frames, (name, "No captured frames")
        assert len(frames) == clip["frames"], (name, len(frames), clip["frames"])
        metadata = capture_metadata(clip, source_report, source, args.process_record)
        fps = metadata["capture_fps"]
        listing = destination / (name + ".frames.txt")
        listing.write_text("".join("file '" + frame.as_posix().replace("'", "'\\''") + f"'\nduration {1 / fps:.12f}\n" for frame in frames), encoding="utf-8")
        output = destination / (name + ".mp4")
        # Run folders are immutable. Keep encoded frames from unchanged evidence.
        if not (output.is_file() and previous_clips.get(clip["id"], {}).get("source_report") == metadata["source_report"]):
            subprocess.run([str(ffmpeg), "-hide_banner", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", str(listing),
                            "-r", f"{fps:g}", "-c:v", "libx264", "-crf", "20", "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(output)], check=True)
        assert output.stat().st_size > 1024
        manifest.append({"id": clip["id"], "video": output.name, "frames": len(frames),
                         "actual_damage": clip.get("actual_damage", 0), **metadata})
        cards.append(f'<article><h2>{html.escape(name)}</h2><video controls preload="none" loop src="{html.escape(output.name)}"></video>'
                     f'<p>{html.escape(caption(metadata))} Observed damage: {clip.get("actual_damage", 0):.1f}.</p>'
                     f'<details><summary>Capture fixture</summary><p>{html.escape(metadata["fixture"] or "No fixture description recorded.")}</p></details></article>')
    shots = sorted(ui_root.glob("UI-*.png"))
    if destination != ui_root:
        for shot in shots:
            shutil.copy2(shot, destination / shot.name)
    ui = "".join(f'<article><h2>{html.escape(shot.stem)}</h2><a href="{html.escape(shot.name)}"><img loading="lazy" src="{html.escape(shot.name)}"></a></article>' for shot in shots)
    page = """<!doctype html><meta charset="utf-8"><title>Power Evolutions review</title>
<style>body{margin:32px;background:#10191d;color:#ebdfc6;font:16px system-ui}h1{color:#e3ba67}main{display:grid;grid-template-columns:repeat(auto-fit,minmax(440px,1fr));gap:24px}article{background:#1c282c;padding:16px;border:1px solid #715c37}h2{font-size:18px}video,img{width:100%}a{color:#e3ba67}summary{cursor:pointer}</style>
<h1>Power Evolutions — gameplay review</h1><p>Recorded game frames. Each clip names the scene, upgrade and effects conditions recorded for its own capture. Missing conditions remain unrecorded. These clips demonstrate delivery and appearance, not full-run balance or survival.</p><main>""" + "".join(cards) + ui + "</main>"
    (destination / "Review.html").write_text(page, encoding="utf-8")
    (destination / "Manifest.json").write_text(json.dumps({"reports": reports, "superseded_failures": superseded_failures, "clips": manifest,
        "ui_source": str(ui_root), "ui_screenshots": [shot.name for shot in shots]}, indent=2), encoding="utf-8")
    print(json.dumps({"clips": len(cards), "ui_screenshots": len(shots), "gallery": str(destination / "Review.html")}))


if __name__ == "__main__":
    main()
