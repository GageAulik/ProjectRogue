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

## Google Drive release workflow

**Automatic uploads are paused at the user's October 8, 2026 request.** Do not
automatically upload builds or move Drive release files. Resume this workflow
only when the user asks to publish to Drive. Local builds and validation can
continue normally.

When explicitly publishing a successfully packaged Chronicles of Styx build to
Drive, upload the release to [the shared Google Drive build folder](https://drive.google.com/drive/folders/1Qv4l1RKtZuUlEyGuZI9BgeGysmE8ZHdx).
The existing archive is its [`OLD` subfolder](https://drive.google.com/drive/folders/1PmfURLKnCB6mZoZNoqQClhdrjRyIot39).
When the user explicitly requests Drive publication, this is the agent's release
workflow; it is not an automatic feature of the packaging scripts.

1. Confirm the source and archive checks passed. Use the completed playable ZIP,
   its matching checksum file, and versioned patch notes. Keep these newest
   verified release files in the Drive folder's root. Preserve all three files
   byte-for-byte: upload them in their original formats without Drive automatic
   conversion to Google Docs or other formats. In the Drive browser uploader,
   record the user's conversion preference, disable conversion if enabled, and
   open the destination folder in a fresh tab before uploading: an existing tab
   can retain the old setting and still convert `.txt` and `.md` files. Restore
   the user's prior conversion preference after uploads finish.
2. Inspect the destination and its existing `OLD` subfolder before uploading.
   Check file names, sizes, and checksums where available to reuse an already
   completed upload of the same artifact. Recheck after an interrupted or
   uncertain upload before retrying; do not create duplicate uploads. A different
   artifact needs a new version or package suffix, never an overwrite.
3. Upload the new release files, then confirm each upload has completed and is
   present in the intended folder. Compare the remote byte size with the local
   file and compare matching checksum types whenever Drive exposes them. If
   size or checksum metadata is unavailable, report that verification limit;
   do not claim it was checked. Resolve any mismatch before archiving anything.
4. Only after the new release is verified, move older build ZIPs and the release
   support files that clearly belong to them (such as their checksum files and
   versioned patch notes) from the root into the existing `OLD` subfolder. Move
   the existing Drive files so their names, file IDs, and sharing settings are
   preserved. Leave unrelated files and files with uncertain release association
   in place. Never delete or overwrite files, rename older releases, change
   sharing, or replace the `OLD` folder.
5. Verify the final folder contents and report the new release's Drive link,
   upload verification, and which older artifacts were moved. Report
   authentication, permission, network, or other upload failures accurately;
   preserve the local package and leave older releases in place if the new
   upload cannot be verified. A successful local package is not a successful
   Drive upload.
