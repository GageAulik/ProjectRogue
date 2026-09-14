# Echoes validation — September 12, 2026

Development version: `0.11.0-echoes`, Unreal Engine 5.8.2, Windows Editor. This pass implements combat sound, the scheduled Asterion encounter and named-build presentation. New map landmarks remain deferred. No distributable package was built.

## Source and asset verification

Eight source packs offered the CC0-1.0 license. The selected license, source URLs, authors and archive hashes are recorded in `AudioSource/Combat/sources.json`; saved source pages and the CC0 legal text are retained under `AudioSource/Combat/Licenses`. Edited samples have reproducible trimming, fades, layering and level recipes in `processed.json`.

Imported 28 mono sound samples, totaling 20.32 seconds, at `/Game/Audio/Combat`. `Saved/EchoesAssetImport.json` records the import results. The original four-frame Earthsplitter sheet is imported whole with measured transparent frame regions. `/Game/Audio` is explicitly cooked, and voluntary source credits are configured to stage beside future packaged executables. Shipping staging has not been exercised in this editor-only pass.

## Executed checks

- Development Editor compilation: successful (`Saved/Logs/Build-Echoes-02.log`); subsequent audit changes and final HUD refinement also compile (`Build-Echoes-03.log`, `Build-Echoes-04.log`).
- Entire native suite: **78 passed, zero failures or warnings**, including new audio scheduling, named-build presentation and Asterion tests. Report: `Saved/Validation/Echoes-Native-01/index.json`.
- Actual audio device audit: **93 passed, zero failures**, with all 28 authored samples accepted for playback. It checks deterministic variation, ten-voice saturation, warning priority and ducking, 24 protected pickup cues, completion of 500 queued XP notes, recovery, garbage collection and teardown. No voices or XP notes remain. Report and three captures: `Saved/Validation/AudioAudit/Echoes-03`.
- Initial real-runtime combat and build fixture: **242 passed, zero failures**, including one full-damage hit on each of 48 enemies, sparse fractures below hostile warnings, the actual bonded pair in a mixed army, and elite patterns. Report and ten captures: `Saved/Validation/Unbound/Echoes-Standard`.
- Final build presentation fixture: **260 passed, zero failures**. The additional open-ground scene uses the actual Earthsplitter with three Common Titan's Reach upgrades and one outer-edge victim, exposing all five cracks for visual inspection. Report and eleven captures: `Saved/Validation/Unbound/Echoes-OpenGround`.
- Final Asterion fixtures: **57 passed, zero failures at each of 100% and 135% text size**, covering scheduled visible arrival, charge and stomp, recovery and normal physical rewards. Reports and six captures each: `Saved/Validation/Unbound/Asterion-Final-Standard` and `Asterion-Final-Large`. Initial screenshots exposed a duplicate arrival toast over the health rail; inspected final captures show separated title, slim engraved health rail and attack instruction without the large solid rectangle.

The first audio audit exposed two validation timing errors: Windows file timestamps truncate fractional seconds, and stopped sounds retain their owner until the audio thread processes the stop. The corrected audit clears only its own capture targets and strictly checks cleanup after bounded audio-thread settling. Audio runtime ownership was not weakened to pass the test.

## Practical limits and save protection

These are transient, instrumented runtime fixtures, not a human balance playthrough. Sound-component starts verify engine acceptance and mixer behavior, not subjective listening quality. Captures intentionally freeze selected animation frames; the large crowd and open-ground scenes serve different coverage/readability checks.

Rendered fixtures use detached profiles and compare player saves/settings before and after execution. After all captures, the main editor save's SHA-256 remains `ACF630D2E596F141C5E4E18AD08D1E6812E19FF4835CAAE8DEBABFF8F618711E`, matching `Saved/BeforeEchoesSaveHashes.json`.

The normal game was reopened without audit flags and brought to the foreground. The inspected window shows Keiana in the Sanctuary of the Exile. Startup log: `Saved/Logs/Play-Echoes.log`.
