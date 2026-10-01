"""Measure immutable Causeway sources; writes JSON/C++ metadata, never image pixels.

Use the bundled Python with Pillow and NumPy. Default mode requires the complete
17-enemy/four-prop delivery. --allow-partial supports concurrent asset authoring.
Connected alpha components, rather than nominal cell edges, own each silhouette.
Optional MeasurementsOverrides.json supplies visually reviewed bounds/pivots.
"""
from pathlib import Path
import argparse
import hashlib
import json
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "ArtSource/MourningCauseway"
ENEMIES = ["OathboundHoplite", "SepulchralArbalist", "WingedKeres", "MourningIdol",
           "ChainBearer", "FuneraryColossus", "GorgonSeer", "PhalanxMarshal", "GraveCantor",
           "ErinysExecutioner", "GatebreakerTitan", "EclipseHierophant", "OathbreakerCaptain",
           "FuneralCharioteer", "GorgonOracle", "CerberanGatekeeper", "Aeacus"]
PROPS = ["MemorialBrazier", "FuneraryAlcove", "CausewayBell", "Chalice"]


def components(mask):
    """Eight-connected run labels, avoiding an external image-processing dependency."""
    parents = [0]
    labels = np.zeros(mask.shape, dtype=np.int32)
    previous = []

    def find(i):
        while parents[i] != i:
            parents[i] = parents[parents[i]]
            i = parents[i]
        return i

    for y, row in enumerate(mask):
        edges = np.flatnonzero(np.diff(np.r_[False, row, False]))
        current = []
        old = 0
        for left, right in zip(edges[::2], edges[1::2]):
            label = len(parents)
            parents.append(label)
            while old < len(previous) and previous[old][1] < left:
                old += 1
            for prior_left, prior_right, prior_label in previous[old:]:
                if prior_left > right:
                    break
                a, b = find(label), find(prior_label)
                if a != b:
                    parents[a] = b
            labels[y, left:right] = label
            current.append((left, right, label))
        previous = current
    lookup = np.asarray([find(i) for i in range(len(parents))], dtype=np.int32)
    return lookup[labels]


def atomic_text(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(value, encoding="utf-8")
    temporary.replace(path)


def measure(name, directory, overrides):
    path = SOURCE / directory / (name + ".png")
    raw = path.read_bytes()
    image = Image.open(path)
    if image.mode != "RGBA":
        raise ValueError(f"{name}: source must contain true RGBA transparency")
    alpha = np.asarray(image)[:, :, 3]
    if np.count_nonzero(alpha < 20) < alpha.size * .08:
        raise ValueError(f"{name}: missing transparent gutters/background")
    mask = alpha > 140
    labels = components(mask)
    width, height = image.size
    rows, columns = (1, 1) if directory == "Props" else (6 if name == "Aeacus" else 4, 4)
    count = rows * columns
    owners = np.full(int(labels.max()) + 1, -1, dtype=np.int32)
    counts = np.bincount(labels.ravel())
    ignored = 0
    boxes = {}
    for label in np.flatnonzero(counts[1:]) + 1:
        if counts[label] < 6:
            ignored += int(counts[label])
            continue
        yy, xx = np.where(labels == label)
        boxes[label] = (int(xx.min()), int(yy.min()), int(xx.max()) + 1, int(yy.max()) + 1)
        column = min(columns - 1, int((xx.min() + xx.max()) * .5 / (width / columns)))
        row = min(rows - 1, int((yy.min() + yy.max()) * .5 / (height / rows)))
        owners[label] = row * columns + column
    # Detached pebbles, fingers and effect sparks can cross a nominal cell edge.
    # The nearest large silhouette owns these fragments, not that arbitrary edge.
    anchors = {label: box for label, box in boxes.items() if counts[label] >= 1000}
    for label, (x0, y0, x1, y1) in boxes.items():
        if counts[label] >= 1000:
            continue
        def distance(other):
            a, b, c, d = anchors[other]
            return max(a - x1, x0 - c, 0) ** 2 + max(b - y1, y0 - d, 0) ** 2
        if anchors:
            owners[label] = owners[min(anchors, key=distance)]
    ownership = owners[labels]
    entries = []
    for index in range(count):
        selected = ownership == index
        yy, xx = np.where(selected)
        if len(xx) < 50:
            raise ValueError(f"{name} frame {index}: missing complete silhouette")
        bounds = [int(xx.min()), int(yy.min()), int(xx.max()) + 1, int(yy.max()) + 1]
        override = overrides.get(name, {}).get(str(index), {})
        bounds = override.get("bounds", bounds)
        x0, y0, x1, y1 = bounds
        # Ground-contact band, kept independent of weapon width and atlas padding.
        band_y = max(y0, y1 - max(4, round((y1 - y0) * .08)))
        by, bx = np.where(selected[band_y:y1, x0:x1])
        pivot = [round(float(np.median(bx)) + x0, 3) if len(bx) else (x0 + x1) * .5, float(y1 - 2)]
        pivot = override.get("pivot", pivot)
        local_owners = ownership[y0:y1, x0:x1]
        foreign_mask = (local_owners >= 0) & (local_owners != index)
        foreign = int(np.count_nonzero(foreign_mask))
        cuts = []
        for label in np.unique(labels[y0:y1, x0:x1][foreign_mask]):
            fy, fx = np.where((labels[y0:y1, x0:x1] == label) & foreign_mask)
            cut = [int(fx.min()) + x0, int(fy.min()) + y0, int(fx.max()) + x0 + 1, int(fy.max()) + y0 + 1]
            if np.any(selected[cut[1]:cut[3], cut[0]:cut[2]]):
                raise ValueError(f"{name} frame {index}: foreign silhouette interleaves the body; source needs wider gutters")
            cuts.append(cut)
        if len(cuts) > 4:
            raise ValueError(f"{name} frame {index}: {len(cuts)} foreign fragments; source needs wider gutters")
        entries.append({"index": index, "alphaBounds": bounds, "sourcePivot": pivot,
                        "alphaPixels": int(len(xx)), "foreignAlphaPixelsBeforeClip": foreign,
                        "foreignAlphaPixelsAfterClip": 0, "ownAlphaPixelsClipped": 0, "cuts": cuts,
                        "nativeFacing": float(override.get("facing", 1 if directory == "Props" else -1))})
    # One fixed canvas, world scale and pixel density for every pose in the sheet.
    canvas_w = int(np.ceil(max(max(f["sourcePivot"][0] - f["alphaBounds"][0],
                                    f["alphaBounds"][2] - f["sourcePivot"][0]) * 2 for f in entries))) + 8
    canvas_h = int(np.ceil(max(f["sourcePivot"][1] - f["alphaBounds"][1] for f in entries))) + 8
    for frame in entries:
        px, py = frame["sourcePivot"]
        frame["rect"] = [px - canvas_w * .5, py - canvas_h + 4, canvas_w, canvas_h]
        frame["pivot"] = [canvas_w * .5, canvas_h - 4]
    standing = (entries[0]["alphaBounds"][3] - entries[0]["alphaBounds"][1]) / canvas_h
    budget = 64 if directory == "Props" or name in ENEMIES[12:16] else 80 if name == "Aeacus" else 48
    return {"name": name, "directory": directory, "file": name + ".png", "width": width,
            "height": height, "columns": columns, "rows": rows, "budget": budget,
            "canvas": [canvas_w, canvas_h], "standingFraction": standing,
            "transparentFraction": float(np.mean(alpha < 20)), "opaqueFraction": float(np.mean(alpha > 140)),
            "cornerAlpha": [int(alpha[y, x]) for x, y in [(0, 0), (width - 1, 0), (0, height - 1), (width - 1, height - 1)]],
            "ignoredIsolatedAlphaPixels": ignored, "sha256": hashlib.sha256(raw).hexdigest(), "frames": entries}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--allow-partial", action="store_true")
    args = parser.parse_args()
    expected = [(n, "Animation") for n in ENEMIES] + [(n, "Props") for n in PROPS]
    missing = [n for n, d in expected if not (SOURCE / d / (n + ".png")).is_file()]
    if missing and not args.allow_partial:
        raise SystemExit("Missing source PNGs: " + ", ".join(missing))
    overrides_path = SOURCE / "MeasurementsOverrides.json"
    overrides = json.loads(overrides_path.read_text(encoding="utf-8")) if overrides_path.exists() else {}
    sheets = [measure(n, d, overrides) for n, d in expected if n not in missing]
    report = {"schema": 1, "alphaThreshold": 140, "sourcePixelsUnchanged": True,
              "sourcePolicy": "Connected alpha ownership, fixed canvas, measured ground-band pivots; source PNGs unchanged.",
              "missing": missing, "sheets": sheets}
    lines = ["#pragma once", '#include "CoreMinimal.h"',
             "// Generated by measure_causeway_art.py from immutable source alpha.",
             "namespace RogueCausewayArt {",
             "struct FFrame {float X,Y,W,H,PivotX,PivotY,MinX,MinY,MaxX,MaxY,NativeFacing;float Cuts[4][4];};",
             "struct FSheet {const TCHAR* Name;const TCHAR* Directory;float Width,Height,Budget,StandingFraction;int32 Count;const FFrame* Frames;};"]
    number = lambda x: f"{float(x):.8f}f"
    for sheet in sheets:
        lines.append(f'inline constexpr FFrame {sheet["name"]}Frames[]={{')
        for frame in sheet["frames"]:
            values = frame["rect"] + frame["pivot"] + frame["alphaBounds"] + [frame["nativeFacing"]]
            cuts = frame["cuts"] + [[0, 0, 0, 0]] * (4 - len(frame["cuts"]))
            lines.append("    {" + ",".join(map(number, values)) + ",{" + ",".join("{" + ",".join(map(number, c)) + "}" for c in cuts) + "}},")
        lines.append("};")
    lines.append("inline constexpr FSheet Sheets[]={")
    for sheet in sheets:
        values = [sheet[k] for k in ("width", "height", "budget", "standingFraction")]
        lines.append('    {TEXT("' + sheet["name"] + '"),TEXT("' + sheet["directory"] + '"),' +
                     ",".join(map(number, values)) + f',{len(sheet["frames"])},{sheet["name"]}Frames' + "},")
    lines += ["};", "}"]
    atomic_text(SOURCE / "Measurements.json", json.dumps(report, indent=2) + "\n")
    atomic_text(ROOT / "Source/ProjectRogue/RogueCausewayArtData.h", "\n".join(lines) + "\n")
    print(f"Measured {len(sheets)} sheets / {sum(len(s['frames']) for s in sheets)} frames; missing {len(missing)}; source images unchanged.")


if __name__ == "__main__":
    main()
