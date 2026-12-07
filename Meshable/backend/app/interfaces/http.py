"""Small WSGI interface with private candidate intake. Use a hosting-managed WSGI server in production."""
from dataclasses import asdict
from html import escape
import json
from pathlib import Path
from app.application.catalog import CatalogService

ROOT = Path(__file__).resolve().parents[1]
PREVIEW_VERSION = "0.1.12"
SOURCE_VERSION = "0.1.92"
PAGE_ROUTES = frozenset(('/', '/install', '/devices', '/downloads', '/releases', '/recovery', '/docs', '/status', '/contribute', '/disclaimer', '/terms', '/privacy', '/tools/file-check', '/tools/flash-plan'))
HEADERS = (
    ('X-Content-Type-Options', 'nosniff'),
    ('Referrer-Policy', 'no-referrer'),
    ('Content-Security-Policy', "default-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'"),
    ('Permissions-Policy', 'camera=(), microphone=(), geolocation=(), serial=()'),
    ('Cache-Control', 'no-store'),
)


class Portal:
    def __init__(self, catalog: CatalogService):
        self.catalog = catalog
        self.template = (ROOT / 'templates/index.html').read_text(encoding='utf-8').replace('<!-- PREVIEW_VERSION -->', PREVIEW_VERSION).replace('<!-- SOURCE_VERSION -->', SOURCE_VERSION)
        self.static = {f'/static/{name}': (kind, (ROOT / 'static' / name).read_bytes())
                       for name, kind in [('site.css', 'text/css'), ('installer.js', 'application/javascript'), ('file-check.js', 'application/javascript'), ('flash-plan.js', 'application/javascript'), ('admin.js', 'application/javascript')]}
        self.sections = {name: (ROOT / 'templates' / f'{name}.html').read_text(encoding='utf-8')
                         for name in ('install', 'recovery', 'releases', 'file-check', 'flash-plan', 'admin', 'docs', 'status', 'contribute', 'disclaimer', 'terms', 'privacy')}

    @staticmethod
    def release_status():
        # No approved artifacts exist. Never infer firmware releases from portal versions.
        return {'releases': [], 'flashing_enabled': False}

    def page(self, path: str = "/") -> str:
        cards = []
        devices = self.catalog.devices()
        for d in devices:
            status, manufacturer, name, platform, radio = map(escape, (d.status, d.manufacturer, d.name, d.platform, d.radio))
            cards.append(f'<article class="panel"><div class="tag">{status}</div><h3>{manufacturer} {name}</h3><p>{platform} &middot; {radio}</p><p>Hardware integration and RF validation are pending.</p></article>')
        template = self.template.replace('<!-- PAGE_TITLE -->', escape(path.strip('/').capitalize() or 'Home'))
        section = {'/install': 'install', '/recovery': 'recovery', '/releases': 'releases', '/downloads': 'releases', '/tools/file-check': 'file-check', '/tools/flash-plan': 'flash-plan', '/admin': 'admin', '/docs': 'docs', '/status': 'status', '/contribute': 'contribute', '/disclaimer': 'disclaimer', '/terms': 'terms', '/privacy': 'privacy'}.get(path)
        if section:
            options = ''.join(f'<option value="{escape(d.id, quote=True)}">{escape(d.manufacturer)} {escape(d.name)}</option>' for d in devices)
            content = self.sections[section].replace('<!-- DEVICE_OPTIONS -->', options).replace('<!-- RELEASE_COUNT -->', str(len(self.release_status()['releases'])))
            start, _, tail = template.partition('<!-- MAIN_START -->')
            _, _, end = tail.partition('<!-- MAIN_END -->')
            return (start + content + end).replace('<!-- SOURCE_VERSION -->', SOURCE_VERSION).replace('<!-- PREVIEW_VERSION -->', PREVIEW_VERSION)
        return template.replace('<!-- DEVICE_CARDS -->', ''.join(cards) or '<p>No registered devices.</p>').replace('<!-- DEVICE_COUNT -->', f'{len(devices):02d}')

    def __call__(self, environ, start_response):
        path = environ.get('PATH_INFO', '/')
        method = environ.get('REQUEST_METHOD', 'GET')
        status = '200 OK'
        headers = list(HEADERS)
        content_type = 'application/json; charset=utf-8'
        if path == '/admin' or path.startswith('/admin/'):
            from app.interfaces.admin import handle
            status, content_type, data, extra = handle(environ, self.page('/admin'))
            headers.extend(extra)
        elif method not in ('GET', 'HEAD'):
            status, data = '405 Method Not Allowed', {'error': 'method_not_allowed'}
            headers.append(('Allow', 'GET, HEAD'))
        elif path in PAGE_ROUTES:
            content_type, data = 'text/html; charset=utf-8', self.page(path).encode('utf-8')
        elif path in self.static:
            kind, data = self.static[path]
            content_type = kind + '; charset=utf-8'
        elif path == '/api/v1/devices':
            data = {'devices': [asdict(d) for d in self.catalog.devices()]}
        elif path == '/api/v1/releases':
            data = self.release_status()
        elif path == '/api/v1/status':
            data = {'portal_version': PREVIEW_VERSION, 'kind': 'development-preview', 'documented_source_version': SOURCE_VERSION}
        elif path == '/health/live':
            data = {'status': 'ok'}
        elif path == '/health/ready':
            data = {'status': 'ready'}
        else:
            status, data = '404 Not Found', {'error': 'not_found'}
        body = data if isinstance(data, bytes) else json.dumps(data).encode('utf-8')
        headers += [('Content-Type', content_type), ('Content-Length', str(len(body)))]
        start_response(status, headers)
        return [b'' if method == 'HEAD' else body]
