# Windows playtest: 0.9.0-pan

Release: `Releases/ChroniclesOfStyx-Windows-Playtest-Pan-2026-09-11.zip`.
Windows x64 Shipping, 463,457,995 bytes compressed; 607,898,748 bytes expanded.
SHA-256: `87a2161c85ea64c6153e0f3aa2d8d75d2105d699728409538addc75730cbe199`.

Includes current gameplay and art, Keiana's display name, Pan, and the additive Silver Volley mechanics and simplified description. ProjectVersion and the friend README identify this release as 0.9.0-pan. The old release is preserved.

Extract the complete ZIP and open Play.bat or ProjectRogue.exe. Play-DX11.bat provides a graphics fallback. Runtime prerequisites, font licenses, notices and controls are included. No Unreal installation is required.

## Verification

- Fresh Shipping BuildCookRun completed successfully in 98.65 seconds; cooking reported zero errors and zero warnings. Log: `Saved/Logs/Package-0.9.0-pan-Shipping.log`.
- Existing bundle script checked required files, excluded development files and saves, and verified ZIP CRC. Manifest: `Saved/FriendBuild/Manifest-Pan-20260911.json`. All 31 files extracted from the actual ZIP matched their SHA-256 manifest entries.
- Packaged DirectX 12 Pan audit: 263 passed, zero failures, 28.566 seconds. Report: `Saved/FriendBuild/QA-Pan-0.9.0/Saved/Validation/Pan/Shipping-Pan-01/Report.json`.
- Packaged DirectX 11 Silver Volley audit: 126 passed and one false screenshot-freshness failure. All gameplay, acquisition, layout and asset assertions passed. Report: `Saved/FriendBuild/QA-Silver-DX11-0.9.0/Saved/Validation/Pan/Shipping-Silver-DX11-01/Report.json`.
- The first screenshot exists and was visually verified. Unreal's Windows file implementation truncates timestamps to whole seconds; the audit compares against fractional-second initialization time. A new image written in that same second therefore fails the audit's freshness comparison. Independent NTFS timestamps confirm all six screenshots were created after their new output directory: `Saved/FriendBuild/Silver-DX11-Screenshot-Freshness.json`. This validation-harness issue does not affect gameplay. The report failure has not been suppressed or relabeled as a clean audit pass.
- The extracted bootstrap was also launched normally, without audit flags, using `Saved/FriendBuild/LocalPlaytest-Pan` as an isolated UserDir. Character selection, Keiana, starting a descent, normal combat and a level-up choice were visually verified. The game remains visible at the paused gift choice for local testing.

The ordinary editor profile remained byte-for-byte unchanged: SHA-256 `ACF630D2E596F141C5E4E18AD08D1E6812E19FF4835CAAE8DEBABFF8F618711E`. No personal profile is included in the ZIP. These checks establish local launch and runtime behavior, not long-session balance or compatibility with every PC.
