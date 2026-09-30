# Working from GitHub

Repository: https://github.com/GageAulik/ProjectRogue

## Get the source

Install Git with Git LFS, Unreal Engine 5.8, and Visual Studio with the components listed in `.vsconfig`. Then run:

```powershell
git lfs install
git clone https://github.com/GageAulik/ProjectRogue.git
cd ProjectRogue
git lfs pull
```

Generate Visual Studio project files from `ProjectRogue.uproject`, build the Development Editor target, and open the project in Unreal Engine 5.8. The development map is `/Game/Maps/ShoresOfStyx`.

`Play.bat` and some build or asset scripts currently refer to the original engine installation at `B:\Unreal Engine\UE_5.8`. Adjust those paths when using another machine, or open the `.uproject` directly. Image and audio preparation scripts may require Pillow, NumPy, SciPy, and soundfile; inspect the relevant script before running it.

## What belongs in the repository

Keep `Source`, `Config`, `Content`, `ArtSource`, `AudioSource`, `Scripts`, `Docs`, the `.uproject`, and the repository configuration files. Unreal packages, images, audio, fonts, and original asset archives use Git LFS. Keep `.gitattributes` in every checkout so those assets remain tracked correctly.

Font licenses in `ArtSource/Fonts` and `AudioSource/Combat/CombatAudio-Credits.txt` are required by the game build and must remain available.

Generated caches, IDE output, local tools, packaged builds, and personal saves are ignored. `Build` remains available for authored resources; its generated `FileOpenOrder` logs are ignored. Configure any Android File Server access token locally, not in committed project settings.

## Share playable builds

Attach the completed tester ZIP to a GitHub Release associated with the source commit used to build it. The ZIPs under `Releases` are intentionally excluded from Git. GitHub's automatically generated source ZIP is not a playable Windows build. Releases in a private repository require repository access to download.

Commit the reviewed source, configuration, content, asset sources, build scripts,
and matching patch notes before packaging. Keep local credentials in ignored
configuration; never include the Android File Server security token in Git.
The Android File Server plugin is disabled for this Windows project: its
editor module otherwise creates and writes a token into DefaultEngine.ini
during cooking, which changes the recorded source and embeds local settings.

`Scripts/build_evolutions_shipping.ps1` records the source commit, tree, and
file hashes before a fresh Shipping build and verifies them afterward. Its
staging and archive directories are unique per run. Supply its completed source
manifest to `Scripts/package_friend_build.py --source-manifest` when bundling
the release. The package includes `SOURCE-REVISION.json`; the validation report
associates that revision with the ZIP checksum and each runtime file.

Publish only after both source and archive checks pass. Tag the recorded build
commit, not a later documentation commit or a dirty working tree. Upload the
playable ZIP and checksum alongside the versioned patch notes and known
limitations. Keep existing tags and assets immutable. Use a new package suffix
for a replacement local build and retain earlier validation evidence. Never
launch a finished build automatically.
