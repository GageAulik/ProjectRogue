"""Bundle a fresh UAT Shipping archive. Never copy from a played development build."""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import zipfile
from release_source_manifest import verify_publishable


def sha256_file(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()

parser = argparse.ArgumentParser()
parser.add_argument('--archive', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--report', type=Path, required=True)
parser.add_argument('--patch-notes', type=Path)
parser.add_argument('--source-manifest', type=Path,
                    help='Required for a publishable package; binds the ZIP to a verified fresh build.')
args = parser.parse_args()
source = args.archive.resolve(strict=True)
output = args.output.resolve()
zip_path = output.parent / (output.name + '.zip')
checksum_path = zip_path.with_suffix('.zip.sha256.txt')
if output.exists() or zip_path.exists() or checksum_path.exists() or args.report.exists():
    raise SystemExit('Release destination already exists; select a new version instead of overwriting it.')
revision = verify_publishable(args.source_manifest, source) if args.source_manifest else None
if revision is None:
    print('WARNING: No source manifest supplied. This compatibility package is not publishable.')
assert (source / 'ProjectRogue.exe').is_file(), 'Missing game bootstrap'
assert (source / 'ProjectRogue/Binaries/Win64/ProjectRogue-Win64-Shipping.exe').is_file(), 'Not a Shipping archive'
blocked_parts = {'saved', 'source', 'intermediate', 'deriveddatacache', '.git', '.codex', '.agents'}
blocked_suffixes = {'.sav', '.pdb', '.log', '.cpp', '.h', '.py', '.ps1', '.sln', '.cs', '.uproject', '.target'}

def forbidden(relative):
    return (any(part.lower() in blocked_parts for part in relative.parts)
            or relative.suffix.lower() in blocked_suffixes
            or relative.name.lower().startswith('manifest_'))

output.mkdir(parents=True)
excluded = []
for file in sorted(source.rglob('*')):
    if file.is_symlink():
        raise RuntimeError(f'Unexpected symlink in archive: {file}')
    if not file.is_file():
        continue
    relative = file.relative_to(source)
    if forbidden(relative):
        excluded.append(str(relative))
        continue
    target = output / relative
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(file, target)
resources = Path(__file__).resolve().parent / 'FriendBuild'
for name in ('README-FRIENDS.txt', 'Play.bat', 'Play-DX11.bat'):
    shutil.copy2(resources / name, output / name)
if args.patch_notes:
    shutil.copy2(args.patch_notes.resolve(strict=True), output / 'PATCH-NOTES.md')
if revision:
    (output / 'SOURCE-REVISION.json').write_text(json.dumps(revision, indent=2) + '\n', encoding='utf-8')
required = [
    'ProjectRogue.exe', 'ProjectRogue/Binaries/Win64/ProjectRogue-Win64-Shipping.exe',
    'NOTICES.txt', 'ProjectRogue/Binaries/Win64/Licenses/Cinzel-OFL.txt',
    'ProjectRogue/Binaries/Win64/Licenses/CrimsonText-OFL.txt',
    'ProjectRogue/Binaries/Win64/Licenses/CombatAudio-Credits.txt',
    'Engine/Extras/Redist/en-us/vc_redist.x64.exe',
    'README-FRIENDS.txt', 'Play.bat', 'Play-DX11.bat',
]
assert all((output / name).is_file() for name in required), 'A required runtime or notice is missing'
files = sorted(file for file in output.rglob('*') if file.is_file())
assert not any(forbidden(file.relative_to(output)) for file in files), 'Private/development file in release'
assert any(file.suffix == '.ucas' for file in files), 'Missing cooked game content'
manifest = []
with zipfile.ZipFile(zip_path, 'x', zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=True) as bundle:
    for file in files:
        relative = file.relative_to(output).as_posix()
        digest = sha256_file(file)
        manifest.append({'path': relative, 'bytes': file.stat().st_size, 'sha256': digest})
        bundle.write(file, 'ChroniclesOfStyx/' + relative)
with zipfile.ZipFile(zip_path) as bundle:
    bad = bundle.testzip()
    if bad is not None:
        raise RuntimeError(f'ZIP CRC error: {bad}')
    expected = {'ChroniclesOfStyx/' + item['path']: item for item in manifest}
    infos = bundle.infolist()
    if len(infos) != len(expected) or {info.filename for info in infos} != set(expected):
        raise RuntimeError('ZIP entry inventory differs from the packaged file manifest.')
    for info in infos:
        digest = hashlib.sha256()
        with bundle.open(info) as stream:
            for chunk in iter(lambda: stream.read(1024 * 1024), b''):
                digest.update(chunk)
        item = expected[info.filename]
        if info.file_size != item['bytes'] or digest.hexdigest() != item['sha256']:
            raise RuntimeError(f'ZIP entry differs from the packaged file manifest: {info.filename}')
if revision and verify_publishable(args.source_manifest, source) != revision:
    raise RuntimeError('Build provenance changed while packaging.')
zip_hash = sha256_file(zip_path)
with checksum_path.open('x', encoding='utf-8') as checksum:
    checksum.write(f'{zip_hash}  {zip_path.name}\n')
report = {
    'configuration': 'Shipping', 'platform': 'Windows x64',
    'zip': str(zip_path), 'zip_bytes': zip_path.stat().st_size, 'zip_sha256': zip_hash,
    'expanded_bytes': sum(item['bytes'] for item in manifest),
    'files': manifest, 'excluded': excluded, 'zip_crc_verified': True,
    'zip_entry_sha256_verified': True, 'publishable': revision is not None,
    'private_or_development_files': [],
}
if revision:
    report.update({key: revision[key] for key in ('source_commit', 'source_tree', 'input_manifest_sha256', 'run_id')})
    report['source_manifest'] = str(args.source_manifest.resolve(strict=True))
args.report.parent.mkdir(parents=True, exist_ok=True)
with args.report.open('x', encoding='utf-8') as report_stream:
    json.dump(report, report_stream, indent=2)
print(json.dumps({key: report[key] for key in ('zip', 'zip_bytes', 'expanded_bytes', 'zip_sha256')}, indent=2))
print(f'Bundled {len(files)} runtime files; excluded {len(excluded)} development metadata files.')
