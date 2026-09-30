"""Bind a fresh Shipping build to clean Git source, including materialized LFS files."""
from pathlib import Path, PurePosixPath
from datetime import datetime, timezone
import argparse
import hashlib
import json
import re
import subprocess


SCHEMA_VERSION = 1
RUNTIME_ROOTS = {'source', 'config', 'content', 'plugins', 'build'}


def utc_now():
    return datetime.now(timezone.utc).isoformat()


def sha256_file(path):
    digest = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()


def git(project, *args, input=None):
    # Trust only this explicitly selected checkout; never change global Git settings.
    result = subprocess.run(
        ['git', '-c', f'safe.directory={project.as_posix()}', '-C', str(project), *args],
        input=input, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    if result.returncode:
        raise RuntimeError(result.stderr.decode('utf-8', errors='replace').strip())
    return result.stdout


def source_identity(project):
    return (git(project, 'rev-parse', 'HEAD').decode().strip(),
            git(project, 'rev-parse', 'HEAD^{tree}').decode().strip())


def require_clean(project):
    status = git(project, 'status', '--porcelain=v1', '-z', '--untracked-files=no')
    if status:
        raise RuntimeError('Tracked source is dirty; commit all intended changes before building.\n'
                           + status.decode('utf-8', errors='replace').replace('\0', '\n'))


def runtime_input(relative):
    parts = PurePosixPath(relative).parts
    lower = [part.lower() for part in parts]
    if not parts:
        return False
    # UAT writes these cook ordering logs; they are output, not authored build inputs.
    if lower[0] == 'build' and 'fileopenorder' in lower[1:-1]:
        return False
    return (lower[0] in RUNTIME_ROOTS or
            (len(parts) == 1 and (PurePosixPath(relative).suffix.lower() in
             {'.uproject', '.uplugin', '.ini'} or lower[0].endswith(('.build.cs', '.target.cs')))))


def require_no_untracked_inputs(project):
    # Without --exclude-standard this includes ignored files, such as local Config overrides.
    paths = git(project, 'ls-files', '--others', '-z').decode('utf-8').split('\0')
    unexpected = [path for path in paths if path and runtime_input(path)]
    if unexpected:
        raise RuntimeError('Untracked runtime/build inputs must be committed or removed before '
                           'building:\n' + '\n'.join(unexpected))


def checked_path(project, relative):
    parts = PurePosixPath(relative).parts
    if not parts or PurePosixPath(relative).is_absolute() or any(p in {'.', '..'} for p in parts):
        raise RuntimeError(f'Invalid tracked path: {relative}')
    path = project.joinpath(*parts)
    if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(project):
        raise RuntimeError(f'Missing or redirected tracked file: {relative}')
    return path


def snapshot(project):
    project = Path(project).resolve(strict=True)
    root = Path(git(project, 'rev-parse', '--show-toplevel').decode().strip()).resolve()
    if project != root:
        raise RuntimeError('The project must be the Git repository root.')
    require_clean(project)
    require_no_untracked_inputs(project)
    commit, tree = source_identity(project)
    files = []
    for entry in git(project, 'ls-tree', '-r', '-z', 'HEAD').split(b'\0'):
        if not entry:
            continue
        metadata, raw_path = entry.split(b'\t', 1)
        mode, kind, blob = metadata.decode().split()
        relative = raw_path.decode('utf-8')
        if kind != 'blob' or mode not in {'100644', '100755'}:
            raise RuntimeError(f'Unsupported symlink or submodule source input: {relative}')
        path = checked_path(project, relative)
        before = path.stat()
        with path.open('rb') as stream:
            if stream.read(150).startswith(b'version https://git-lfs.github.com/spec/v1'):
                raise RuntimeError(f'Unresolved Git LFS pointer; run git lfs pull: {relative}')
        digest = sha256_file(path)
        after = path.stat()
        if (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
            raise RuntimeError(f'Source changed while hashing: {relative}')
        files.append({'path': relative, 'bytes': after.st_size, 'sha256': digest,
                      'git_blob': blob, 'git_mode': mode})
    # Git filters account for checkout line endings and LFS pointers. This also catches
    # changes hidden from git status by assume-unchanged/skip-worktree index flags.
    quoted_paths = []
    for item in files:
        quoted = item['path'].replace('\\', '\\\\').replace('"', '\\"')
        quoted = quoted.replace('\n', '\\n').replace('\r', '\\r').replace('\t', '\\t')
        quoted_paths.append('"' + quoted + '"')
    hashes = git(project, 'hash-object', '--stdin-paths',
                 input=('\n'.join(quoted_paths) + '\n').encode('utf-8')).decode().splitlines()
    if len(hashes) != len(files):
        raise RuntimeError('Git did not verify every tracked source file.')
    changed = [item['path'] for item, blob in zip(files, hashes) if item['git_blob'] != blob]
    if changed:
        raise RuntimeError('Tracked file content differs from HEAD:\n' + '\n'.join(changed))
    require_clean(project)
    require_no_untracked_inputs(project)
    if source_identity(project) != (commit, tree):
        raise RuntimeError('Git revision changed during source verification.')
    return {'source_commit': commit, 'source_tree': tree, 'tracked_files': files}


def load_manifest(path):
    path = Path(path).resolve(strict=True)
    data = json.loads(path.read_text(encoding='utf-8'))
    if (not isinstance(data, dict) or data.get('schema_version') != SCHEMA_VERSION or
            data.get('kind') != 'chronicles-of-styx-source-inputs'):
        raise RuntimeError('Unsupported source manifest.')
    if not all(isinstance(data.get(key), str) for key in
               ('repository_root', 'run_id', 'source_commit', 'source_tree')):
        raise RuntimeError('Incomplete source manifest.')
    if not isinstance(data.get('tracked_files'), list) or not data['tracked_files']:
        raise RuntimeError('Source manifest has no tracked file inventory.')
    return data


def verify_manifest(path):
    manifest = load_manifest(path)
    current = snapshot(Path(manifest['repository_root']))
    for field in ('source_commit', 'source_tree', 'tracked_files'):
        if current[field] != manifest[field]:
            raise RuntimeError(f'Source no longer matches the before-build manifest: {field}')
    return manifest


def write_json(path, data, exclusive=True):
    with Path(path).open('x' if exclusive else 'w', encoding='utf-8', newline='\n') as stream:
        json.dump(data, stream, indent=2)
        stream.write('\n')


def build_record_path(manifest_path):
    return Path(manifest_path).resolve().parent / 'build-record.json'


def capture(args):
    project = args.project.resolve(strict=True)
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]{0,79}', args.run_id):
        raise RuntimeError('Invalid build run ID.')
    manifest_path = args.manifest.resolve()
    record_path = build_record_path(manifest_path)
    if manifest_path.exists() or record_path.exists():
        raise RuntimeError('Build provenance destination already exists; select a new run ID.')
    archive = args.archive.resolve()
    stage = args.stage.resolve()
    for target in (archive, stage):
        if not target.is_relative_to(project / 'Saved' / 'FriendBuild'):
            raise RuntimeError('Build destinations must be inside Saved/FriendBuild.')
        if target.exists() and any(target.iterdir()):
            raise RuntimeError(f'Build destination is not empty: {target}')
    captured = snapshot(project)
    data = {'schema_version': SCHEMA_VERSION, 'kind': 'chronicles-of-styx-source-inputs',
            'created_utc': utc_now(), 'repository_root': str(project), 'run_id': args.run_id,
            **captured}
    manifest_path.parent.mkdir(parents=True, exist_ok=True)
    write_json(manifest_path, data)
    uat = args.engine_root.resolve() / 'Engine/Build/BatchFiles/RunUAT.bat'
    command = [str(uat), 'BuildCookRun', f'-project={project / "ProjectRogue.uproject"}',
               '-noP4', '-platform=Win64', '-clientconfig=Shipping', '-clean', '-build',
               '-cook', '-stage', '-pak', '-iostore', '-archive', '-prereqs',
               f'-stagingdirectory={stage}', f'-archivedirectory={archive}',
               '-utf8output', '-unattended', '-nocompileeditor']
    record = {'schema_version': SCHEMA_VERSION, 'kind': 'chronicles-of-styx-shipping-build',
              'status': 'running', 'started_utc': utc_now(), 'run_id': args.run_id,
              'input_manifest_sha256': sha256_file(manifest_path),
              'source_commit': data['source_commit'], 'source_tree': data['source_tree'],
              'archive_directory': str(archive), 'archive_runtime_directory': str(archive / 'Windows'),
              'staging_directory': str(stage), 'uat_command': command,
              'uat_exit_code': None, 'source_verified_after_build': False}
    write_json(record_path, record)
    print(json.dumps({'source_manifest': str(manifest_path), 'source_commit': data['source_commit'],
                      'tracked_files': len(data['tracked_files']), 'build_record': str(record_path)}))


def read_build_record(manifest_path, manifest):
    record = json.loads(build_record_path(manifest_path).read_text(encoding='utf-8'))
    if (not isinstance(record, dict) or record.get('schema_version') != SCHEMA_VERSION or
            record.get('kind') != 'chronicles-of-styx-shipping-build' or
            record.get('input_manifest_sha256') != sha256_file(manifest_path) or
            any(record.get(key) != manifest[key] for key in ('run_id', 'source_commit', 'source_tree'))):
        raise RuntimeError('Build record does not match the before-build source manifest.')
    return record


def finish(args):
    manifest = load_manifest(args.manifest)
    record = read_build_record(args.manifest, manifest)
    if record.get('status') != 'running':
        raise RuntimeError('Build record has already been finalized.')
    record.update(finished_utc=utc_now(), uat_exit_code=args.uat_exit_code)
    failure = None
    try:
        verify_manifest(args.manifest)
        record['source_verified_after_build'] = True
        if args.uat_exit_code != 0:
            raise RuntimeError(f'UAT failed with exit code {args.uat_exit_code}.')
        runtime = Path(record['archive_runtime_directory'])
        if not (runtime / 'ProjectRogue.exe').is_file():
            raise RuntimeError('UAT did not produce the expected Windows archive.')
        record['status'] = 'succeeded'
    except (RuntimeError, OSError, ValueError) as error:
        record['status'] = 'failed'
        record['error'] = str(error)
        failure = error
    write_json(build_record_path(args.manifest), record, exclusive=False)
    if failure:
        raise RuntimeError(str(failure))
    print(json.dumps({'build_record': str(build_record_path(args.manifest)), 'status': record['status']}))


def verify_publishable(manifest_path, archive):
    manifest = verify_manifest(manifest_path)
    record = read_build_record(manifest_path, manifest)
    if (record.get('status') != 'succeeded' or type(record.get('uat_exit_code')) is not int or
            record['uat_exit_code'] != 0 or record.get('source_verified_after_build') is not True):
        raise RuntimeError('Publishing requires a successful UAT build and after-build source verification.')
    if Path(record['archive_runtime_directory']).resolve(strict=True) != Path(archive).resolve(strict=True):
        raise RuntimeError('Archive does not belong to the recorded source build.')
    return {'schema_version': SCHEMA_VERSION, 'source_commit': manifest['source_commit'],
            'source_tree': manifest['source_tree'], 'run_id': manifest['run_id'],
            'input_manifest_sha256': record['input_manifest_sha256'],
            'configuration': 'Shipping', 'platform': 'Windows x64',
            'build_finished_utc': record['finished_utc']}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='operation', required=True)
    before = sub.add_parser('capture')
    for name in ('project', 'manifest', 'archive', 'stage', 'engine-root'):
        before.add_argument('--' + name, type=Path, required=True)
    before.add_argument('--run-id', required=True)
    verify = sub.add_parser('verify')
    verify.add_argument('--manifest', type=Path, required=True)
    after = sub.add_parser('finish')
    after.add_argument('--manifest', type=Path, required=True)
    after.add_argument('--uat-exit-code', type=int, required=True)
    args = parser.parse_args()
    try:
        if args.operation == 'capture':
            capture(args)
        elif args.operation == 'finish':
            finish(args)
        else:
            manifest = verify_manifest(args.manifest)
            print(json.dumps({'verified': True, 'source_commit': manifest['source_commit']}))
    except (RuntimeError, OSError, ValueError, KeyError) as error:
        parser.exit(1, f'Source provenance check failed: {error}\n')


if __name__ == '__main__':
    main()
