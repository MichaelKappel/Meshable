"""Exact deployable file identity. Checksums detect drift, not authenticity."""
import hashlib
import json
import re
from pathlib import Path

FIXED = ('.htaccess', 'DEPLOY.md', 'START-HERE.md', 'passenger_wsgi.py', 'requirements.txt',
         'source_bootstrap.py', 'review_candidate.py', 'run.py', 'setup_admin.py', 'setup_diagnostics.py', 'verify_deployment.py')
SUFFIXES = frozenset(('.py', '.html', '.css', '.js'))
BRAND_ASSETS = frozenset(('app/static/meshable-logo.png', 'app/static/favicon-16.png', 'app/static/favicon-32.png', 'app/static/meshable-hero.webp'))
MANIFEST = 'DEPLOYMENT-ID.txt'
# Root launcher digest participates in the backend manifest via this module.
ROOT_LOADER_SHA256 = '8e39e3e639e0b361b1ca5a5bcb52d02c55a4a61f68e5463543e34ef40d293044'
GUARD_BEGIN = b'# BEGIN MESHABLE PORTABLE GUARD\n'
GUARD_END = b'# END MESHABLE PORTABLE GUARD\n'
MAX_GUARD_BYTES = 65536


def guard_content(path):
    """Exact portable block; surrounding host configuration is NOT certified."""
    if path.is_symlink() or not path.is_file() or path.stat().st_size > MAX_GUARD_BYTES:
        raise ValueError('Missing or unsafe Apache guard')
    raw = path.read_bytes()
    if len(raw) > MAX_GUARD_BYTES:
        raise ValueError('Oversized Apache guard')
    lines = raw.splitlines(keepends=True)
    if (raw.count(GUARD_BEGIN.rstrip(b'\n')) != 1 or raw.count(GUARD_END.rstrip(b'\n')) != 1
            or lines.count(GUARD_BEGIN) != 1 or lines.count(GUARD_END) != 1):
        raise ValueError('Missing or ambiguous portable Apache guard')
    first, last = lines.index(GUARD_BEGIN), lines.index(GUARD_END)
    if first >= last:
        raise ValueError('Invalid portable Apache guard boundaries')
    block = b''.join(lines[first:last+1])
    return block, block != raw


def deployment_layout(root, *, isolated_preview=False):
    """The canonical deployment never downgrades to an isolated backend.

    Isolated preview is an explicit caller choice, not a missing-file fallback.
    A shared root decision is used by identity and diagnostic storage.
    """
    root = Path(root)
    if isolated_preview:
        return 'isolated_backend', root, True
    project = root.parent
    markers = (project / 'AGENTS.md', project / 'CMakeLists.txt',
               project / 'passenger_wsgi.py', root / 'passenger_wsgi.py')
    valid = root.name == 'backend' and all(p.is_file() and not p.is_symlink() for p in markers)
    return 'complete_project', project, valid


def root_controls(root, guard_hash, *, exact=False, isolated_preview=False):
    layout, project, valid = deployment_layout(root, isolated_preview=isolated_preview)
    if layout == 'isolated_backend':
        return {'layout': layout, 'layout_requirements_match': valid, 'root_loader_matches': None,
                'root_guard_matches': None, 'root_host_overlay_present': None}
    entry = project / 'passenger_wsgi.py'
    try:
        loader = (not entry.is_symlink() and entry.is_file()
                  and entry.stat().st_size <= 65536
                  and hashlib.sha256(entry.read_bytes()).hexdigest() == ROOT_LOADER_SHA256)
    except OSError:
        loader = False
    try:
        block, overlay = guard_content(project / '.htaccess')
        guard = hashlib.sha256(block).hexdigest() == guard_hash and (not exact or not overlay)
    except (OSError, ValueError):
        guard, overlay = False, None
    return {'layout': layout, 'layout_requirements_match': valid, 'root_loader_matches': loader,
            'root_guard_matches': guard, 'root_host_overlay_present': overlay}



def payload_files(root):
    root = Path(root)
    files = [root / name for name in FIXED]
    for path in (root / 'app').rglob('*'):
        if '__pycache__' in path.parts:
            continue
        if path.is_symlink():
            raise ValueError('Unexpected symbolic link in website')
        if path.is_file() and (path.suffix in SUFFIXES or path.relative_to(root).as_posix() in BRAND_ASSETS):
            files.append(path)
    for path in files:
        if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(root.resolve()):
            raise ValueError('Missing or unsafe website file')
    return sorted(files)


def manifest(root, *, host_overlay=False):
    root = Path(root)
    files = {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
             for p in payload_files(root)}
    if host_overlay:
        block, _ = guard_content(root / '.htaccess')
        files['.htaccess'] = hashlib.sha256(block).hexdigest()
    version = re.search(r'^SOURCE_VERSION = "(\d+\.\d+\.\d+)"$',
                        (root / 'app/interfaces/http.py').read_text(encoding='utf-8'), re.M)
    if not version:
        raise ValueError('Missing project version')
    encoded = json.dumps(files, sort_keys=True, separators=(',', ':')).encode('ascii')
    return {'schema': 1, 'project_version': version[1], 'build_id': hashlib.sha256(encoded).hexdigest(), 'files': files}


def read_expected(root):
    try:
        path = Path(root) / MANIFEST
        if path.is_symlink() or not path.is_file() or path.stat().st_size > 131072:
            return None
        expected = json.loads(path.read_text(encoding='utf-8'))
        if not isinstance(expected, dict) or expected.get('schema') != 1:
            return None
        return expected
    except (OSError, ValueError):
        return None


def verify(root, version=None, *, isolated_preview=False):
    actual = manifest(root)
    if actual != read_expected(root) or (version is not None and actual['project_version'] != version):
        raise ValueError('Website package identity mismatch; regenerate manifest from canonical source before packaging')
    controls = root_controls(Path(root), actual['files']['.htaccess'], exact=True, isolated_preview=isolated_preview)
    if controls['layout'] == 'complete_project' and not (controls['layout_requirements_match'] and controls['root_loader_matches'] and controls['root_guard_matches']):
        raise ValueError('Root deployment controls differ from canonical source')
    return actual


def inspect_identity(root, loaded_version, *, isolated_preview=False):
    """Return existing public identity and bounded, non-secret diagnostic facts."""
    root = Path(root)
    expected = read_expected(root)
    guard_hash = expected.get('files', {}).get('.htaccess') if isinstance(expected, dict) and isinstance(expected.get('files'), dict) else None
    controls = root_controls(root, guard_hash, isolated_preview=isolated_preview)
    detail = dict(controls, on_disk_project_version=None, manifest_matches_disk=False,
                  loaded_version_matches_disk=False, backend_guard_matches=False,
                  backend_host_overlay_present=None)
    try:
        actual = manifest(root, host_overlay=True)
        _, overlay = guard_content(root / '.htaccess')
    except (OSError, ValueError, TypeError):
        return ({'project_version': loaded_version, 'build_id': 'unavailable', 'package_match': False}, detail)
    manifest_matches = actual == expected
    version_matches = actual['project_version'] == loaded_version
    detail.update(on_disk_project_version=actual['project_version'], manifest_matches_disk=manifest_matches,
                  loaded_version_matches_disk=version_matches,
                  backend_guard_matches=actual['files']['.htaccess'] == guard_hash,
                  backend_host_overlay_present=overlay)
    root_matches = controls['layout_requirements_match'] and (controls['layout'] == 'isolated_backend' or (controls['root_loader_matches'] and controls['root_guard_matches']))
    return ({'project_version': loaded_version, 'build_id': actual['build_id'],
             'package_match': bool(manifest_matches and version_matches and root_matches)}, detail)


def public_identity(root, loaded_version, *, isolated_preview=False):
    return inspect_identity(root, loaded_version, isolated_preview=isolated_preview)[0]
