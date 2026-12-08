"""Compare a selected source-review ZIP against a clean local Git checkout.
Read-only review, not rights clearance, staging, deletion, commit or publication.
Keep the JSON report private until its path inventory has been reviewed.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
from zipfile import ZipFile, BadZipFile

MANIFEST = 'REVIEW-SHA256SUMS.txt'
MAX_FILES = 2000
MAX_TOTAL = 32 * 1024 * 1024
ROOT_FILES = {'README.md', 'CONTRIBUTING.md', 'SECURITY.md', 'LICENSE', 'SOURCE-REVIEW.md'}
WORKFLOW = '.github/workflows/meshable-native-compile.yml'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def safe_name(name):
    if not re.fullmatch(r'[A-Za-z0-9_./-]+', name) or any(
            p.lower() == '.git' or p in ('', '.', '..') for p in name.split('/')):
        raise ValueError('Unsafe archive path')
    if not (name in ROOT_FILES | {MANIFEST, WORKFLOW} or name.startswith(('Meshable/', 'Meshable-Web/'))):
        raise ValueError('Unexpected root member: ' + name)
    if name.casefold().startswith(('meshable/.uai/', 'meshable/docs/', 'meshable/agent-file-handoff/')):
        raise ValueError('Private material is not a selected source-review input')
    return name


def read_review(archive, expected_sha):
    if not re.fullmatch(r'[0-9a-f]{64}', expected_sha):
        raise ValueError('Supply the exact expected archive SHA-256')
    if archive.stat().st_size > MAX_TOTAL:
        raise ValueError('Archive exceeds review size limit')
    raw = archive.read_bytes()
    if sha(raw) != expected_sha:
        raise ValueError('Archive SHA-256 differs from expected')
    from io import BytesIO
    with ZipFile(BytesIO(raw)) as z:
        entries = z.infolist()
        if len(entries) > MAX_FILES or sum(i.file_size for i in entries) > MAX_TOTAL:
            raise ValueError('Archive exceeds review inventory limits')
        files = {}
        folded = set()
        for i in entries:
            name = safe_name(i.filename)
            if i.is_dir() or (i.external_attr >> 16) != 0o100644 or name.casefold() in folded:
                raise ValueError('Archive must contain unique regular non-executable files')
            folded.add(name.casefold())
            files[name] = z.read(i)
    required = ROOT_FILES | {MANIFEST, WORKFLOW, 'Meshable/CMakeLists.txt',
                             'Meshable/backend/app/interfaces/http.py', 'Meshable-Web/app/interfaces/http.py',
                             'Meshable-Web/DEPLOYMENT-ID.txt'}
    if not required <= files.keys():
        raise ValueError('Missing selected source-review members')
    directory_case = {}
    file_case = {name.casefold() for name in files}
    for name in files:
        for parent in PurePosixPath(name).parents:
            key = str(parent).casefold()
            if key in file_case or directory_case.setdefault(key, str(parent)) != str(parent):
                raise ValueError('Archive file/directory conflict')
    expected = ''.join(f'{sha(data)}  {name}\n' for name, data in sorted(files.items()) if name != MANIFEST)
    if files[MANIFEST] != expected.encode():
        raise ValueError('Review inventory or checksums differ')
    cmake = re.findall(rb'project\(Meshable VERSION (\d+\.\d+\.\d+) LANGUAGES CXX\)', files['Meshable/CMakeLists.txt'])
    if len(cmake) != 1:
        raise ValueError('Missing canonical source version')
    version = cmake[0].decode()
    if f'Project version: {version}'.encode() not in files['README.md']:
        raise ValueError('Root README version differs')
    for name, data in files.items():
        if name.startswith('Meshable-Web/') and files.get('Meshable/backend/' + name.removeprefix('Meshable-Web/')) != data:
            raise ValueError('Website copies differ: ' + name)
    http = files['Meshable-Web/app/interfaces/http.py']
    if re.findall(rb'^SOURCE_VERSION = "([0-9.]+)"$', http, re.M) != cmake or re.findall(rb'^PREVIEW_VERSION = (.+)$', http, re.M) != [b'SOURCE_VERSION']:
        raise ValueError('Website source version differs')
    ident = json.loads(files['Meshable-Web/DEPLOYMENT-ID.txt'])
    web = {n.removeprefix('Meshable-Web/'): sha(data) for n, data in files.items()
           if n.startswith('Meshable-Web/') and n != 'Meshable-Web/DEPLOYMENT-ID.txt'}
    build = sha(json.dumps(web, sort_keys=True, separators=(',', ':')).encode('ascii'))
    if ident != {'schema': 1, 'project_version': version, 'build_id': build, 'files': web}:
        raise ValueError('Website manifest identity differs')
    # The manifest is review metadata, not a repository publication target.
    del files[MANIFEST]
    return version, files


def git(repo, *args):
    # Suppress optional index refresh locks; no write command, network or hooks.
    return subprocess.run(['git', '--no-optional-locks', '-c', 'core.fsmonitor=false', '-C', str(repo), *args], check=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          env={**os.environ, 'GIT_OPTIONAL_LOCKS': '0'}).stdout


def plan(repo, archive, expected_sha):
    repo = repo.resolve(strict=True)
    if Path(os.fsdecode(git(repo, 'rev-parse', '--show-toplevel').rstrip(b'\n'))).resolve() != repo:
        raise ValueError('Use the root of a local Git checkout')
    if git(repo, 'status', '--porcelain=v1', '--untracked-files=all'):
        raise ValueError('Checkout must be clean, including untracked files')
    if any(row[:1] == b'S' or row[:1].islower() for row in git(repo, 'ls-files', '-v', '-z').split(b'\0') if row):
        raise ValueError('Skip-worktree or assume-unchanged paths require manual review')
    before = git(repo, 'rev-parse', 'HEAD').decode().strip()
    fmt = git(repo, 'rev-parse', '--show-object-format').decode().strip()
    if fmt not in ('sha1', 'sha256'):
        raise ValueError('Unsupported Git object format')
    tracked = {}
    for record in git(repo, 'ls-tree', '-r', '-z', before).split(b'\0'):
        if record:
            meta, path = record.split(b'\t', 1)
            mode, kind, oid = meta.decode().split()
            tracked[path.decode('utf-8', errors='strict')] = (mode, kind, oid)
    version, files = read_review(archive, expected_sha)
    folded = {p.casefold(): p for p in tracked}
    if len(folded) != len(tracked):
        raise ValueError('Case-colliding paths in checkout; manual review required')
    dirs = {str(parent) for name in tracked for parent in PurePosixPath(name).parents}
    dirs_folded = {p.casefold(): p for p in dirs}
    changes = {'add': [], 'replace': [], 'unchanged': [], 'conflict': [], 'retained': []}
    for name, data in sorted(files.items()):
        current = tracked.get(name)
        parents = list(PurePosixPath(name).parents)[:-1]
        conflict = (folded.get(name.casefold(), name) != name or name.casefold() in dirs_folded or
                    any(str(p).casefold() in folded or dirs_folded.get(str(p).casefold(), str(p)) != str(p) for p in parents) or
                    (current is not None and current[:2] != ('100644', 'blob')))
        # Ignored/untracked files at targets are not safe to overwrite either.
        path = repo/name
        if path.is_symlink() or any((repo/p).is_symlink() or ((repo/p).exists() and not (repo/p).is_dir()) for p in parents) or (current is None and path.exists()):
            conflict = True
        if conflict:
            key = 'conflict'
        elif current is None:
            key = 'add'
        else:
            oid = hashlib.new(fmt, b'blob ' + str(len(data)).encode() + b'\0' + data).hexdigest()
            key = 'unchanged' if oid == current[2] else 'replace'
        changes[key].append(name)
    changes['retained'] = sorted(tracked.keys() - files.keys())
    def old_version(name, pattern):
        if name not in tracked or tracked[name][:2] != ('100644', 'blob'):
            return None
        matches = re.findall(pattern, git(repo, 'show', before + ':' + name), re.M)
        return matches[0].decode() if len(matches) == 1 else None
    base = {'firmware_version': old_version('Meshable/CMakeLists.txt', rb'project\(Meshable VERSION (\d+\.\d+\.\d+) LANGUAGES CXX\)'),
            'website_version': old_version('Meshable-Web/app/interfaces/http.py', rb'^SOURCE_VERSION = "([0-9.]+)"$'),
            'root_readme_present': 'README.md' in tracked,
            'root_workflow_present': WORKFLOW in tracked}

    if git(repo, 'rev-parse', 'HEAD').decode().strip() != before or git(repo, 'status', '--porcelain=v1', '--untracked-files=all'):
        raise ValueError('Checkout changed during review')
    return {'project_version': version, 'archive_sha256': expected_sha, 'base_commit': before,
            'git_object_format': fmt, 'base': base, 'counts': {key: len(value) for key, value in changes.items()},
            'paths': changes, 'publication_authorized': False,
            'notice': 'Read-only plan. Retained paths remain tracked; history remains. Review rights, privacy, actual diff and conflicts independently. No changes made.'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('checkout', type=Path)
    p.add_argument('review_zip', type=Path)
    p.add_argument('--sha256', required=True, help='Expected SHA-256 from independently obtained verification report')
    a = p.parse_args()
    try:
        result = plan(a.checkout, a.review_zip, a.sha256)
        print(json.dumps(result, sort_keys=True, indent=2))
        return 2 if result['counts']['conflict'] else 0
    except (OSError, ValueError, KeyError, TypeError, BadZipFile, subprocess.CalledProcessError) as e:
        p.exit(1, f'Review refused: {e}\n')


if __name__ == '__main__':
    raise SystemExit(main())
