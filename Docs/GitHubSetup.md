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
