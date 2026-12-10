"""Exact deployable file identity. Checksums detect drift, not authenticity."""
import hashlib
import json
import re
from pathlib import Path

FIXED = ('.htaccess', 'DEPLOY.md', 'START-HERE.md', 'passenger_wsgi.py', 'requirements.txt',
         'review_candidate.py', 'run.py', 'setup_admin.py', 'setup_diagnostics.py', 'verify_deployment.py')
SUFFIXES = frozenset(('.py', '.html', '.css', '.js'))
BRAND_ASSETS = frozenset(('app/static/meshable-logo.png', 'app/static/favicon-16.png', 'app/static/favicon-32.png', 'app/static/meshable-hero.webp'))
MANIFEST = 'DEPLOYMENT-ID.txt'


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


def manifest(root):
    root = Path(root)
    files = {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
             for p in payload_files(root)}
    version = re.search(r'^SOURCE_VERSION = "(\d+\.\d+\.\d+)"$',
                        (root / 'app/interfaces/http.py').read_text(encoding='utf-8'), re.M)
    if not version:
        raise ValueError('Missing project version')
    encoded = json.dumps(files, sort_keys=True, separators=(',', ':')).encode('ascii')
    return {'schema': 1, 'project_version': version[1], 'build_id': hashlib.sha256(encoded).hexdigest(), 'files': files}


def read_expected(root):
    try:
        expected = json.loads((Path(root) / MANIFEST).read_text(encoding='utf-8'))
        if not isinstance(expected, dict) or expected.get('schema') != 1:
            return None
        return expected
    except (OSError, ValueError):
        return None


def verify(root, version=None):
    actual = manifest(root)
    if actual != read_expected(root) or (version is not None and actual['project_version'] != version):
        raise ValueError('Website package identity mismatch; regenerate manifest from canonical source before packaging')
    return actual


def public_identity(root, loaded_version):
    try:
        actual = manifest(root)
    except (OSError, ValueError):
        return {'project_version': loaded_version, 'build_id': 'unavailable', 'package_match': False}
    return {'project_version': loaded_version, 'build_id': actual['build_id'],
            'package_match': actual == read_expected(root) and actual['project_version'] == loaded_version}
