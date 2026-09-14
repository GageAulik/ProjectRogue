# Chronicle milestone — 0.7.0-chronicle

The Shores of Styx now revisits enemy roles across six named chapters. Seeded companies approach from one flank, pressure eases between peaks, and active trials take priority over timed formations. The Warden has three health phases with locked anticipation shapes, clear passages and recovery openings. See `EncounterPacing.md` for gameplay timing and coordination.

The combat HUD uses a newly generated original RGBA atlas imported outside the engine. Bronze laurel and wave meters carry ruby health and teal stamina. Endcaps retain their proportions; only straight rails stretch and the fill crops with the current value. The original file, generation prompt, alpha verification and rejected variant rationale are under `ArtSource/ChronicleUI/provenance.json`. `Scripts/import_chronicle_ui.py` imports the unchanged source with nearest sampling, no mipmaps and no streaming.

The portrait, character name, meters, school icons and run counters have separate padded regions. School symbols use diamond clipping and restrained bronze outlines. The location name sits inside a dedicated timer row. World-objective text and announcements have independent boxes. Warden danger outlines project the actual locked attack geometry above crowded spell sprites; green edges mark the Soul Tithe passage.

The results screen has Overview, Damage and Final Build tabs. Loot and contributions paginate; build pages use measured text heights so complete affix lists, powers and talents have room at enlarged text sizes. Copy Playtest Report writes a local plain-text summary to the clipboard on the player's click. No telemetry is transmitted. Its version and seed identify the run; the seed alone is not a replay. `RunReport.md` documents attribution, overkill, bleed and snapshot semantics.

There is no save-format change or reset in this milestone. The earlier friend ZIP remains immutable. The user deferred a new shareable package; this milestone is delivered in the project with editor play validation. Human playtest results are still outstanding; automated outcomes are recorded separately in `Validation-Chronicle.md`.

Warden arrival now chooses terrain-clear ground inside the camera view, with space from the player and the same vulnerable introduction. When no visible location is available it retries safely. This prevents allied armies engaging an unseen boss. Strong builds can still burn through phases quickly; no invulnerability gate or blanket damage nerf was added.

Playable launches explicitly show their game window and bring it forward. This follows the user's preference that game windows always be visible.
