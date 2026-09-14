# Echoes combat presentation and encounter pass

Approved September 12, 2026. Development version: 0.11.0-echoes.

Implement the approved combat feedback, mid-run miniboss and distinctive unique-build presentation recommendations. New map landmarks, locations and discovery events are deferred until a separate map-art refinement pass.

## Scope

- Find free sound effects whose licenses allow commercial game use and distribution. Integrate selected recordings for basic weapons, physical and magical impacts, wolves, Earthsplitter, and identifiable elite/boss tells. Keep source URLs, creator credits, license evidence and reproducible editing recipes. Bound concurrent sounds and prioritize danger cues over repeated friendly attacks. Preserve the existing XP sound mixer.
- Add Asterion, the Exiled Bull, around minute five of the normal run. Replace one scheduled elite formation with this encounter. Give him a clearly signaled charge and outward shockwave with recovery openings, visible arrival, and a worthwhile reward through the normal death path. Respect trials, pauses, terrain, pursuit, final-boss scheduling and one-time rewards. The encounter must not end the run.
- Earthsplitter gets sparse, terrain-limited ground fractures that follow its real attack shape. Packwarden's Bond gets distinct bonded-wolf presentation while keeping existing damage, health, lifetime and summon limits. Enemy warning outlines must stay visible through friendly effects.
- Compile, run relevant regression and rendered checks, preserve the player's saves, and reopen the normal game in the foreground. No distributable build is requested in this pass.

## Sources and reproduction

Sound provenance is in `AudioSource/Combat/sources.json`; the processed-sample manifest includes input hashes, editing parameters and output hashes in `AudioSource/Combat/processed.json`. The shipped voluntary creator credits are `AudioSource/Combat/CombatAudio-Credits.txt`. All selected source licenses are CC0-1.0, including the CC0 option where an uploader offers multiple licenses.

`Scripts/fetch_combat_audio.py` downloads the sources and their license pages. `Scripts/prepare_combat_audio.py` prepares mono PCM16 files with short fades, restrained normalized peaks, selected sections and documented layers. It uses project-local soundfile 0.13.1 and the bundled Python/numpy runtime. `Scripts/import_echoes_assets.py` imports the prepared sounds and original fracture texture into Unreal. `/Game/Audio` is explicitly included in cooking, and creator credits are staged alongside the executable for future distributions.

The original fracture sheet and its generation notes are under `ArtSource/Unbound`. The image was generated with the built-in image tool and imported without reconstructing transparency or changing source pixels.

Executed checks, screenshot review and save preservation are recorded in `Docs/Validation-Echoes.md`.
