"""Select a visually reviewed full seven-family native capture without editing pixels.

Run --validate-only first if desired. Selection copies exact original PNG bytes
into a fresh versioned MirroredRed directory and leaves all old sources intact.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import shutil

import import_mirrored_lobby_native_bakes as native


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--capture-dir', required=True, type=Path)
    parser.add_argument('--label', default='Native01')
    parser.add_argument('--review-note', help='Actual inspection note; required before selecting sources for import.')
    parser.add_argument('--validate-only', action='store_true')
    args = parser.parse_args()
    native.require(re.fullmatch(r'[A-Za-z0-9_-]+', args.label), 'Invalid selection label')
    entries, inputs = native.validate_capture(args.capture_dir)
    if args.validate_only:
        print(json.dumps(dict(validation_only=True, family_count=len(entries), input_hashes=inputs,
                              source_pixels_modified=False, visual_acceptance_claimed=False), indent=2))
        return
    native.require(args.review_note and args.review_note.strip(), 'Inspect all seven images and provide --review-note')
    output = native.ART / args.label
    native.require(not output.exists(), 'Selection already exists; choose a fresh label')
    output.mkdir(parents=True)
    selected = []
    for entry in entries:
        source = Path(entry['png'])
        destination = output / (entry['name'] + '-Native.png')
        shutil.copy2(source, destination)
        native.require(native.hashed(destination)['sha256'] == entry['sha256'], 'Selected bytes differ from actual capture')
        selected.append({key: value for key, value in entry.items() if key not in ('png', 'png_inspection')})
        selected[-1].update(reviewed=True, file=destination.name)
    manifest = dict(schema=native.SCHEMA, utc=datetime.now(timezone.utc).isoformat(),
                    reviewed_for_import=True, review_note=args.review_note.strip(),
                    capture_directory=str(args.capture_dir.resolve()),
                    capture_report_sha256=inputs['capture_report']['sha256'], textures=selected,
                    source_pixels_modified=False, final_user_visual_acceptance_claimed=False)
    manifest_path = output / 'Native-Render-Manifest.json'
    native.write(manifest_path, manifest)
    native.validate_manifest(manifest_path)
    print(json.dumps(dict(manifest=str(manifest_path), selected_families=[e['name'] for e in entries],
                          source_pixels_modified=False, historical_native_sources_unchanged=True), indent=2))


if __name__ == '__main__':
    main()
