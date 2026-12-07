"""Small WSGI interface with private candidate intake. Use a hosting-managed WSGI server in production."""
from dataclasses import asdict
from html import escape
import json
from pathlib import Path
from app.application.catalog import CatalogService
from app.application.capabilities import CAPABILITIES, MATURITY_LABELS

ROOT = Path(__file__).resolve().parents[1]
SOURCE_VERSION = "0.1.101"
PREVIEW_VERSION = SOURCE_VERSION
MANUAL_CHAPTERS = (
    ('getting-started', 'Getting started', 'Build and run the simulator, understand versions and choose a safe starting point.'),
    ('messaging', 'Messages and networks', 'Compose, pause, resume, review, queue, browse the unread inbox and manage network selection.'),
    ('controls', 'Controls, power and alerts', 'Learn logical controls, countdowns, Saver and background messaging.'),
    ('storage', 'Storage, contacts and backups', 'Explicit saves, local history, SD-surrogate boundaries and recovery.'),
    ('developer', 'Developer build and testing', 'ESP-IDF SDK compile-only prerequisites, evidence and contribution boundaries.'),
)
PAGE_ROUTES = frozenset(('/', '/install', '/devices', '/downloads', '/releases', '/recovery', '/docs', '/status', '/contribute', '/disclaimer', '/terms', '/privacy', '/tools/file-check', '/tools/flash-plan', '/support')) | frozenset('/docs/' + slug for slug, _, _ in MANUAL_CHAPTERS)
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
                       for name, kind in [('site.css', 'text/css'), ('installer.js', 'application/javascript'), ('file-check.js', 'application/javascript'), ('flash-plan.js', 'application/javascript'), ('admin.js', 'application/javascript'), ('manual.js', 'application/javascript'), ('support.js', 'application/javascript')]}
        self.sections = {name: (ROOT / 'templates' / f'{name}.html').read_text(encoding='utf-8')
                         for name in ('install', 'recovery', 'releases', 'file-check', 'flash-plan', 'admin', 'docs', 'status', 'contribute', 'disclaimer', 'terms', 'privacy', 'devices', 'support', *('doc-' + slug for slug, _, _ in MANUAL_CHAPTERS))}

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
        titles = {'/': 'Home', '/docs': 'User manual', '/devices': 'Devices and compatibility', '/support': 'Support center', '/tools/file-check': 'Local file check', '/tools/flash-plan': 'Flash plan check', '/downloads': 'Firmware releases', '/releases': 'Firmware releases'}
        titles.update({'/docs/' + slug: title for slug, title, _ in MANUAL_CHAPTERS})
        template = self.template.replace('<!-- PAGE_TITLE -->', escape(titles.get(path, path.strip('/').capitalize())))
        if path != '/':
            current = '/docs' if path.startswith('/docs/') else path
            template = template.replace(f'<a href="{current}">', f'<a href="{current}" aria-current="page">', 1)
        section = {'/install': 'install', '/recovery': 'recovery', '/releases': 'releases', '/downloads': 'releases', '/tools/file-check': 'file-check', '/tools/flash-plan': 'flash-plan', '/admin': 'admin', '/docs': 'docs', '/status': 'status', '/contribute': 'contribute', '/disclaimer': 'disclaimer', '/terms': 'terms', '/privacy': 'privacy', '/devices': 'devices', '/support': 'support'}.get(path)
        if path in {'/docs/' + slug for slug, _, _ in MANUAL_CHAPTERS}:
            section = 'doc-' + path.split('/')[-1]
        nav = '<ul>' + ''.join(f'<li><a href="/docs/{slug}"' + (' aria-current="page"' if path == '/docs/' + slug else '') + f'>{escape(title)}</a></li>' for slug, title, _ in MANUAL_CHAPTERS) + '</ul>'
        chapter_cards = ''.join(f'<article class="panel chapter"><h3><a href="/docs/{slug}">{escape(title)}</a></h3><p>{escape(desc)}</p></article>' for slug, title, desc in MANUAL_CHAPTERS)
        if section:
            rows = ''.join(
                f'<tr id="cap-{escape(c.id)}"><th scope="row"><a href="{escape(c.guide, quote=True)}">{escape(c.title)}</a></th>'
                f'<td>{escape(MATURITY_LABELS[c.maturity])}</td><td>{escape(c.evidence)}</td><td>{escape(c.next_step)}</td></tr>'
                for c in CAPABILITIES)
            tasks = ''.join(
                f'<article class="panel"><h3>{escape(c.title)}</h3><p>{escape(c.contribution)}</p>'
                f'<a href="/status#cap-{escape(c.id)}">Evidence and next requirement</a></article>'
                for c in CAPABILITIES if c.maturity != 'locked')
            options = ''.join(f'<option value="{escape(d.id, quote=True)}">{escape(d.manufacturer)} {escape(d.name)}</option>' for d in devices)
            content = self.sections[section].replace('<!-- DEVICE_OPTIONS -->', options).replace('<!-- RELEASE_COUNT -->', str(len(self.release_status()['releases']))).replace('<!-- MANUAL_NAV -->', nav).replace('<!-- MANUAL_CARDS -->', chapter_cards).replace('<!-- DEVICE_CARDS -->', ''.join(cards)).replace('<!-- CAPABILITY_ROWS -->', rows).replace('<!-- CONTRIBUTION_TASKS -->', tasks)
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
        elif path == '/api/v1/capabilities':
            data = {'project_version': SOURCE_VERSION, 'capabilities': [asdict(c) for c in CAPABILITIES], 'flashing_enabled': False}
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
