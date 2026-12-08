"""Package/served identity checks and intentional stale deployment failures."""
from contextlib import contextmanager, redirect_stdout
from hashlib import sha256
import io
import json
from pathlib import Path
import shutil
import tempfile
from threading import Thread
import unittest
from wsgiref.simple_server import make_server, WSGIRequestHandler
from app import create_app
from app.deployment import MANIFEST, manifest, public_identity, verify, payload_files
from app.interfaces.http import PAGE_ROUTES, SOURCE_VERSION, Topics, MANUAL_CHAPTERS
from app.tour_captures import CAPTURES
from verify_deployment import check_live

ROOT = Path(__file__).resolve().parents[1]

class QuietHandler(WSGIRequestHandler):
    def log_message(self, *args):
        pass

@contextmanager
def serving(application):
    with make_server('127.0.0.1', 0, application, handler_class=QuietHandler) as server:
        worker = Thread(target=server.serve_forever, kwargs={'poll_interval': .05}, daemon=True)
        worker.start()
        try:
            yield f'http://127.0.0.1:{server.server_port}'
        finally:
            server.shutdown(); worker.join()

class DeploymentTests(unittest.TestCase):
    def setUp(self):
        self.expected = verify(ROOT, SOURCE_VERSION)

    def test_all_public_pages_identify_exact_build(self):
        portal = create_app()
        for route in PAGE_ROUTES:
            with self.subTest(route=route):
                page = portal.page(route)
                self.assertIn(f'name="meshable-project-version" content="{SOURCE_VERSION}"', page)
                self.assertIn(f'name="meshable-build" content="{self.expected["build_id"]}"', page)
                self.assertIn(f'Meshable OS v{SOURCE_VERSION}', page)
                if route == '/docs/offline':
                    from app.handbook import CSS
                    self.assertIn('<style>' + CSS + '</style>', page)
                    self.assertNotIn('/static/site.css', page)
                else:
                    self.assertIn(f'/static/site.css?v={self.expected["build_id"]}', page)
                self.assertNotIn('<!-- BUILD_', page)
        self.assertTrue(portal.identity['package_match'])
        self.assertEqual(set(self.expected['files']), {p.relative_to(ROOT).as_posix() for p in payload_files(ROOT)})
        self.assertIn('Package files match the loaded version', portal.page('/deployment'))

    def test_tamper_missing_and_wrong_version(self):
        with tempfile.TemporaryDirectory() as td:
            dest = Path(td)
            for source in payload_files(ROOT) + [ROOT / MANIFEST]:
                target = dest / source.relative_to(ROOT)
                target.parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(source, target)
            self.assertEqual(verify(dest), self.expected)
            self.assertFalse(public_identity(dest, '0.0.0')['package_match'])
            with self.assertRaises(ValueError): verify(dest, '0.0.0')
            changed = dest / 'app/static/site.css'
            changed.write_bytes(changed.read_bytes() + b'\n/* stale test */')
            self.assertFalse(public_identity(dest, SOURCE_VERSION)['package_match'])
            self.assertNotEqual(public_identity(dest, SOURCE_VERSION)['build_id'], self.expected['build_id'])
            with self.assertRaisesRegex(ValueError, 'identity mismatch'): verify(dest)
            shutil.copyfile(ROOT/'app/static/site.css', changed)
            (dest/MANIFEST).unlink()
            self.assertFalse(public_identity(dest, SOURCE_VERSION)['package_match'])
            with self.assertRaises(ValueError): verify(dest)

    def test_live_http_accepts_exact_deployment(self):
        with serving(create_app()) as origin, redirect_stdout(io.StringIO()):
            check_live(self.expected, origin)

    def test_live_http_accepts_directory_slash_redirect(self):
        app = create_app()
        def wrapped(env, start):
            if env['PATH_INFO'] == '/docs':
                start('301 Moved Permanently', [('Location', '/docs/?' + env['QUERY_STRING']), ('Content-Length', '0')])
                return [b'']
            return app(env, start)
        with serving(wrapped) as origin, redirect_stdout(io.StringIO()):
            check_live(self.expected, origin)

    def test_live_http_rejects_other_redirect(self):
        from urllib.error import HTTPError
        app = create_app()
        def wrapped(env, start):
            if env['PATH_INFO'] == '/docs':
                start('302 Found', [('Location', '/support?' + env['QUERY_STRING']), ('Content-Length', '0')])
                return [b'']
            return app(env, start)
        with serving(wrapped) as origin, self.assertRaises(HTTPError):
            check_live(self.expected, origin)

    def test_live_http_rejects_broken_slash_alias(self):
        app = create_app()
        def wrapped(env, start):
            if env['PATH_INFO'] == '/docs/':
                env = dict(env, PATH_INFO='/support')
            return app(env, start)
        with serving(wrapped) as origin, self.assertRaisesRegex(ValueError, 'slash alias bytes differ'):
            check_live(self.expected, origin)

    def test_live_http_rejects_old_worker_or_stale_asset(self):
        app = create_app()
        def middleware(path, mode):
            def wrapped(env, start):
                if env['PATH_INFO'] != path: return app(env, start)
                status_headers = []
                body = b''.join(app(env, lambda s,h: status_headers.extend([s,h])))
                status, headers = status_headers
                if mode == 'header':
                    headers = [(k, '0.0.0' if k == 'X-Meshable-Version' else v) for k,v in headers]
                else:
                    if mode == 'json':
                        value = json.loads(body); value['capabilities'] = []; body = json.dumps(value).encode()
                    else:
                        body += b'\n/* stale test */'
                    headers = [(k, str(len(body)) if k == 'Content-Length' else v) for k,v in headers]
                start(status, headers)
                return [body]
            return wrapped
        for path, mode, message in (('/api/v1/status', 'header', 'header mismatch'), ('/static/site.css', 'body', 'asset bytes differ'), ('/static/meshable-hero.webp', 'body', 'asset bytes differ'), ('/learn', 'body', 'page bytes differ'), ('/docs/offline', 'body', 'page bytes differ'), ('/api/v1/capabilities', 'json', 'API content differs')):
            with self.subTest(path=path), serving(middleware(path, mode)) as origin:
                with self.assertRaisesRegex(ValueError, message): check_live(self.expected, origin)

    def test_tour_and_manual_topics(self):
        portal = create_app(); tour = portal.page('/tour'); docs = portal.page('/docs')
        self.assertEqual(len(CAPTURES), 6)
        self.assertEqual(tour.count('class="screen-capture"'), 6)
        self.assertEqual(tour.count('Reproduce this screen'), 6)
        self.assertIn('Recorded synthetic data, not a live device emulator.', tour)
        for key, title, desc, guide, commands, frame in CAPTURES:
            self.assertIn('id="tour-'+key+'"', tour)
            self.assertIn(f'href="{guide}"', tour)
        for slug, title, desc in MANUAL_CHAPTERS:
            chapter = portal.page('/docs/' + slug)
            self.assertIn('On this page', chapter)
            self.assertIn('class="chapter-next"', chapter)
            for anchor, topic in Topics(portal.sections['doc-'+slug]).items:
                self.assertIn(f'href="/docs/{slug}#{anchor}"', docs)
                self.assertIn(f'href="#{anchor}"', chapter)
