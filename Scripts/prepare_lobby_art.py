"""Prepare measured native lobby sprites without altering generated originals.

Artwork is authored by built-in ImageGen. This script measures alpha, fits each
complete silhouette proportionally to its documented native canvas, and produces
exact-geometry emission masks. It never substitutes pixelation for source art.
"""
from pathlib import Path
import hashlib
import json
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "ArtSource/Lobby"
UNITS_PER_PIXEL = 4.0
ASSETS = {
    "AchievementMirror": (64, 96),
    "Forge": (96, 64),
    "Dealer": (96, 96),
    "Armory": (72, 88),
    "TalentShrine": (64, 88),
    "BlessingAltar": (64, 64),
    "DifficultyShrine": (48, 48),
    "Column": (48, 104),
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def prepare(name, size):
    source = ART / f"{name}-Source.png"
    original_hash = digest(source)
    image = Image.open(source).convert("RGBA")
    source_array = np.array(image)
    assert np.any(source_array[:, :, 3] == 0), name + " requires genuine alpha."
    assert np.any(source_array[:, :, 3] > 96), name + " is empty."
    # Ignore only very faint edge coverage when measuring. Preserve the complete
    # substantive silhouette; no masks remove body, weapon, candle or ornaments.
    source_bounds = Image.fromarray((source_array[:, :, 3] > 96).astype("uint8") * 255).getbbox()
    x0, y0, x1, y1 = source_bounds
    assert x0 > 0 and y0 > 0 and x1 < image.width and y1 < image.height, name + " touches the source boundary; re-author complete silhouette before import."
    padded = (max(0, x0 - 2), max(0, y0 - 2), min(image.width, x1 + 2), min(image.height, y1 + 2))
    crop = image.crop(padded)
    width, height = size
    padding = 3
    scale = min((width - padding * 2) / crop.width, (height - padding * 2) / crop.height)
    occupied_size = (max(1, round(crop.width * scale)), max(1, round(crop.height * scale)))
    fitted = crop.resize(occupied_size, Image.Resampling.NEAREST)
    native = Image.new("RGBA", size)
    # Bottom-align complete art so all station contact anchors remain consistent.
    placement = ((width - occupied_size[0]) // 2, height - padding - occupied_size[1])
    native.paste(fitted, placement)
    array = np.array(native)
    # Runtime props have crisp coverage. Authored source alpha remains unchanged.
    alpha = np.where(array[:, :, 3] > 96, 255, 0).astype("uint8")
    array[:, :, 3] = alpha
    array[alpha == 0, :3] = 0
    native = Image.fromarray(array)
    production = ART / f"{name}.png"
    native.save(production)
    bounds = Image.fromarray(alpha).getbbox()
    assert bounds and bounds[0] > 0 and bounds[1] > 0 and bounds[2] < width and bounds[3] < height
    assert digest(source) == original_hash, "Generated original changed."
    anchor = [0.5, (bounds[3] - 1) / height]
    entry = {
        "name": name,
        "source": source.name,
        "source_sha256": original_hash,
        "source_dimensions": list(image.size),
        "source_visible_bounds_alpha96": list(source_bounds),
        "source_crop_with_padding": list(padded),
        "production_source": production.name,
        "production_sha256": digest(production),
        "native_dimensions": list(size),
        "native_visible_bounds": list(bounds),
        "fitted_source_dimensions": list(occupied_size),
        "world_canvas_dimensions": [width * UNITS_PER_PIXEL, height * UNITS_PER_PIXEL],
        "world_units_per_native_pixel": UNITS_PER_PIXEL,
        "anchor": anchor,
        "uv_min": [0.0, 0.0],
        "uv_size": [1.0, 1.0],
        "asset": "/Game/Art/Lobby/T_Lobby_" + name,
        "prompt": name + "-Prompt.txt",
    }
    rgb = array[:, :, :3].astype(float)
    # Emission contains only authored luminous pixels, never a generic halo.
    warm = (rgb[:, :, 0] > 145) & (rgb[:, :, 1] > 80) & (rgb[:, :, 0] > rgb[:, :, 2] * 1.5)
    cool = (rgb[:, :, 1] > 85) & (rgb[:, :, 2] > 75) & (rgb[:, :, 1] > rgb[:, :, 0] * 1.2)
    emission_mask = (cool if name == "TalentShrine" else (cool | warm) if name == "AchievementMirror" else warm) & (alpha > 0)
    if name in ("AchievementMirror", "Forge", "Dealer", "TalentShrine", "BlessingAltar", "DifficultyShrine"):
        emission = array.copy()
        emission[~emission_mask] = 0
        emission_source = ART / f"{name}-Emission.png"
        Image.fromarray(emission).save(emission_source)
        assert np.all(emission[:, :, 3] <= alpha)
        entry["emission"] = {
            "production_source": emission_source.name,
            "production_sha256": digest(emission_source),
            "asset": "/Game/Art/Lobby/T_Lobby_" + name + "Emission",
            "native_dimensions": list(size),
            "authored_emission_pixels": int(emission_mask.sum()),
        }
    return entry


def main():
    ART.mkdir(parents=True, exist_ok=True)
    entries = [prepare(name, size) for name, size in ASSETS.items()]
    source = ART / "Stone-Source.png"
    stone = Image.open(source).convert("RGBA").resize((64, 64), Image.Resampling.NEAREST)
    stone.putalpha(255)
    stone.save(ART / "Stone.png")
    entries.append({
        "name": "Stone", "source": source.name, "source_sha256": digest(source),
        "source_dimensions": list(Image.open(source).size),
        "production_source": "Stone.png", "production_sha256": digest(ART / "Stone.png"),
        "native_dimensions": [64, 64], "world_units_per_native_pixel": UNITS_PER_PIXEL,
        "world_canvas_dimensions": [256, 256], "asset": "/Game/Art/Lobby/T_Lobby_Stone",
        "prompt": "Stone-Prompt.txt", "opaque_surface": True,
    })
    # World bonfire is a smaller native derivative of the approved real eight
    # poses. The original64px UI atlas and generated authoring source stay intact.
    campfire_manifest = json.loads((ROOT / "ArtSource/CampfireUI/Campfire-Manifest.json").read_text())
    campfire_source = ROOT / "ArtSource/CampfireUI/Campfire.png"
    campfire_original = ROOT / "ArtSource/CampfireUI/Campfire-Generated.png"
    assert digest(campfire_source) == campfire_manifest["production_sha256"]
    assert digest(campfire_original) == campfire_manifest["source_sha256"]
    campfire = Image.open(campfire_source).convert("RGBA").resize((160, 80), Image.Resampling.NEAREST)
    campfire_path = ART / "Campfire-World.png"
    campfire.save(campfire_path)
    frames = []
    for index in range(8):
        x, y = index % 4 * 40, index // 4 * 40
        frame = campfire.crop((x, y, x + 40, y + 40))
        alpha = np.array(frame)[:, :, 3]
        bounds = Image.fromarray((alpha > 96).astype("uint8") * 255).getbbox()
        assert bounds and bounds[0] > 0 and bounds[1] > 0 and bounds[2] < 40 and bounds[3] < 40
        frames.append({"index": index, "atlas_pixels": [x, y, 40, 40], "native_visible_bounds_alpha96": list(bounds),
                       "uv_min": [x / 160, y / 80], "uv_size": [0.25, 0.5],
                       "native_frame_sha256": hashlib.sha256(frame.tobytes()).hexdigest()})
    assert len({frame["native_frame_sha256"] for frame in frames}) == 8
    baselines = {frame["native_visible_bounds_alpha96"][3] for frame in frames}
    assert len(baselines) == 1, "The world bonfire must keep one stable ground baseline."
    fire_anchor = [0.5, (next(iter(baselines)) - 1) / 40]
    for frame in frames:
        frame["anchor"] = fire_anchor
    entries.append({
        "name": "Campfire", "source": "../CampfireUI/Campfire.png", "source_sha256": digest(campfire_source),
        "source_dimensions": [256, 128], "production_source": campfire_path.name,
        "production_sha256": digest(campfire_path), "native_dimensions": [160, 80],
        "frame_dimensions": [40, 40], "columns": 4, "rows": 2, "frame_count": 8, "frames_per_second": 8,
        "world_canvas_dimensions": [160, 160], "world_units_per_native_pixel": UNITS_PER_PIXEL,
        "anchor": fire_anchor, "frames": frames, "asset": "/Game/Art/Lobby/T_Lobby_Campfire",
        "prompt": "../CampfireUI/Campfire-Prompt.txt", "approved_source_manifest": "ArtSource/CampfireUI/Campfire-Manifest.json",
        "processing": "Whole4-by-2 approved64px atlas proportionally NEAREST sampled to40px per frame; original RGB and genuine alpha retained, all eight poses preserved. UI atlas unchanged.",
    })
    manifest = {
        "generator": "built-in image_gen.imagegen",
        "camera_pitch": -50, "camera_yaw": -45,
        "projected_ground_edge_degrees": 37.45,
        "world_units_per_native_pixel": UNITS_PER_PIXEL,
        "material": "/Game/Art/Lobby/M_LobbySprite",
        "emission_material": "/Game/Art/Lobby/M_LobbyEmission",
        "processing": "Measured alpha96 bounds, 2-source-pixel padding, aspect-preserving NEAREST fit with 3-native-pixel margins, source alpha96 coverage gate, transparent RGB zero, unchanged generated originals. Exact authored-color emission subsets. No painted cleanup, no rescaled scenery pretending to match camera geometry.",
        "reuse": {
            "Campfire": "/Game/Art/CampfireUI/T_Campfire",
            "native_frame_dimensions": [64, 64], "frame_count": 8,
            "frames_per_second": 8, "world_canvas_dimensions": [256, 256],
            "anchor": [0.5, 0.953125],
            "sampling_manifest": "ArtSource/CampfireUI/Campfire-Manifest.json",
        },
        "world_campfire": {"asset": "/Game/Art/Lobby/T_Lobby_Campfire", "native_frame_dimensions": [40, 40],
                           "atlas_dimensions": [160, 80], "frame_count": 8, "frames_per_second": 8,
                           "world_canvas_dimensions": [160, 160], "anchor": fire_anchor,
                           "source": "ArtSource/CampfireUI/Campfire.png", "source_unchanged": True},
        "textures": entries,
        "original_hashes": {**{path.name: digest(path) for path in sorted(ART.glob("*-Source.png"))},
                            "../CampfireUI/Campfire.png": digest(campfire_source),
                            "../CampfireUI/Campfire-Generated.png": digest(campfire_original)},
        "visual_acceptance": "Production derivative inspection is preparation only. Actual game scale, perspective, lighting and moving-camera review are required.",
    }
    (ART / "Lobby-Manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    # Uniform enlarged inspection cells only. Scene placement is reviewed in game.
    review = Image.new("RGB", (1024, math.ceil(len(entries) / 3) * 388), (9, 13, 20))
    draw = ImageDraw.Draw(review)
    for index, entry in enumerate(entries):
        xx, yy = (index % 3) * 340, (index // 3) * 388
        native = Image.open(ART / entry["production_source"]).convert("RGBA")
        if "frame_dimensions" in entry:
            native = native.crop((0, 0, *entry["frame_dimensions"]))
        enlarged = native.resize((native.width * 3, native.height * 3), Image.Resampling.NEAREST)
        review.paste(enlarged, (xx + (340 - enlarged.width) // 2, yy + 40), enlarged)
        label = entry["name"] + (" frame " + str(entry["frame_dimensions"]) if "frame_dimensions" in entry else " " + str(entry["native_dimensions"]))
        draw.text((xx + 12, yy + 8), label, fill=(222, 215, 198))
    review.save(ART / "Sampling-Review.png")
    print(json.dumps({"textures": len(entries), "world_units_per_native_pixel": UNITS_PER_PIXEL, "manifest": str(ART / "Lobby-Manifest.json")}))


if __name__ == "__main__":
    main()
