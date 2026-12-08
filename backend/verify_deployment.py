"""Verify extracted Meshable-Web and (optionally) its served HTTP identity.
No writes, credentials, flash, or remote deployment. --write-manifest is for
canonical development only; never use it to bless a mixed live deployment.
"""
import argparse
import hashlib
import json
from pathlib import Path
from urllib.parse import urlsplit, urljoin
from urllib.error import HTTPError
from urllib.request import Request, build_opener, HTTPRedirectHandler
from app.deployment import MANIFEST, manifest, verify
from app import create_app
from app.interfaces.http import PAGE_ROUTES

ROOT = Path(__file__).resolve().parent


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def check_live(expected, url):
    parts = urlsplit(url)
    if (parts.scheme != 'https' and not (parts.scheme == 'http' and parts.hostname == '127.0.0.1')) or not parts.hostname or parts.username or parts.password or parts.path not in ('', '/') or parts.query or parts.fragment:
        raise ValueError('Use an HTTPS origin or explicit http://127.0.0.1 local test origin')
    origin = url.rstrip('/')
    version, build_id = expected['project_version'], expected['build_id']
    opener = build_opener(NoRedirect())
    def get(path):
        # A build-specific query and no-cache request help expose stale proxies.
        url = origin + path + '?build=' + build_id
        headers = {'Cache-Control': 'no-cache', 'Accept-Encoding': 'identity'}
        def request(target):
            return opener.open(Request(target, headers=headers), timeout=12)
        try:
            response = request(url)
        except HTTPError as exc:
            # Only accept the exact same-origin, same-query directory-slash
            # redirect on a known page. Never follow arbitrary redirects.
            allowed = origin + path + '/?build=' + build_id
            target = urljoin(url, exc.headers.get('Location', ''))
            if (path == '/' or path not in PAGE_ROUTES or
                    exc.code not in (301, 302, 307, 308) or target != allowed):
                raise
            exc.close()
            response = request(allowed)
        with response:
            if response.status != 200 or response.headers.get('X-Meshable-Version') != version or response.headers.get('X-Meshable-Build') != build_id:
                raise ValueError('Served version/build header mismatch: ' + path)
            body = response.read(2_000_001)
            if len(body) > 2_000_000:
                raise ValueError('Unexpected response size: ' + path)
            return body
    local = create_app()
    if local.identity != {'project_version': version, 'build_id': build_id, 'package_match': True}:
        raise ValueError('Local application identity differs from expected package')
    ident = json.loads(get('/api/v1/deployment'))
    if ident != {'project_version': version, 'build_id': build_id, 'package_match': True}:
        raise ValueError('Running deployment does not match the extracted package')
    status = json.loads(get('/api/v1/status'))
    if status.get('portal_version') != version or status.get('documented_source_version') != version:
        raise ValueError('Status versions do not match')
    for path in sorted(PAGE_ROUTES):
        html = get(path)
        if f'name="meshable-project-version" content="{version}"'.encode() not in html or f'name="meshable-build" content="{build_id}"'.encode() not in html:
            raise ValueError('Rendered page identity mismatch: ' + path)
        if html != local.page(path).encode('utf-8'):
            raise ValueError('Served page bytes differ: ' + path)
        if path != '/' and get(path + '/') != html:
            raise ValueError('Served slash alias bytes differ: ' + path)
    for name, digest in expected['files'].items():
        if name.startswith('app/static/'):
            if hashlib.sha256(get('/' + name.removeprefix('app/'))).hexdigest() != digest:
                raise ValueError('Served asset bytes differ: ' + name)
    # JSON object order is not significant. Compare the complete public deterministic APIs.
    for path in ('/api/v1/status', '/api/v1/devices', '/api/v1/capabilities', '/health/live', '/health/ready'):
        response = []
        body = b''.join(local({'PATH_INFO': path, 'REQUEST_METHOD': 'GET'}, lambda status, headers: response.append(status)))
        if response != ['200 OK'] or json.loads(get(path)) != json.loads(body):
            raise ValueError('Served API content differs: ' + path)
    if json.loads(get('/api/v1/releases')) != {'releases': [], 'flashing_enabled': False}:
        raise ValueError('Unexpected release or installer state')
    print('Served pages, assets, status and installer lock match', version, build_id)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--url', help='Check served site after local package verification')
    parser.add_argument('--write-manifest', action='store_true', help='Development only: write canonical build identity')
    args = parser.parse_args()
    try:
        if args.write_manifest:
            if args.url:
                raise ValueError('Manifest generation and live checking are separate')
            (ROOT / MANIFEST).write_text(json.dumps(manifest(ROOT), indent=2, sort_keys=True)+'\n', encoding='utf-8')
        expected = verify(ROOT)
        print('Extracted website matches', expected['project_version'], expected['build_id'])
        if args.url:
            check_live(expected, args.url)
    except (OSError, ValueError) as exc:
        parser.exit(1, f'Deployment verification FAILED: {exc}\n')


if __name__ == '__main__':
    main()
