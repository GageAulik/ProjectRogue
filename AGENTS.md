# Chronicles of Styx project guidance

This repository is the active `ProjectRogue` game project.

Before creating or replacing visual assets or changing the game camera, read `Docs/ArtDirection.md`. It records the approved Spirit Wings reference and the planned illustrated, dimensional art overhaul. Preserve its distinction between the chosen direction and work already implemented.

Before adding or changing player-facing names, descriptions, stats, tooltips, or interface labels, read `Docs/PlayerFacingLanguage.md` and follow its naming and wording conventions. Update that guide when the user deliberately changes a convention.

Use the shared affix description formatter for both gear and talent stat bonuses. Keep descriptions tied to actual effects and preserve conditions, numerical values, and drawbacks. A wording pass must not change gameplay or saved identifiers.

Keiana is the wolf's display name. `StyxWolf` remains the stable code/save identity. Preserve established item, talent, power, and character IDs when changing display text.

After every successfully packaged, publishable build, follow the Google Drive release workflow in `Docs/GitHubSetup.md`: upload and verify the new release in the designated folder before moving older build artifacts into its existing `OLD` subfolder. This is a standing release task for the agent; packaging scripts do not perform the upload.
