import io
import json
import unittest
from wsgiref.util import setup_testing_defaults
from wsgiref.validate import validator
from app import create_app
from app.application.catalog import CatalogService
from app.domain.catalog import Device
from app.interfaces.http import Portal


class PortalTests(unittest.TestCase):
    def setUp(self):
        self.app = validator(create_app())

    def request(self, path, method='GET'):
        env = {}
        setup_testing_defaults(env)
        env.update(PATH_INFO=path, REQUEST_METHOD=method, QUERY_STRING='', **{'wsgi.input': io.BytesIO()})
        result = []
        def start(status, headers, exc_info=None):
            result.extend((status, dict(headers)))
            return lambda data: None
        response = self.app(env, start)
        try:
            body = b''.join(response)
        finally:
            response.close()
        return result[0], result[1], body

    def test_home(self):
        status, headers, body = self.request('/')
        self.assertEqual(status, '200 OK')
        self.assertIn(b'Installation is locked', body)
        self.assertIn(b'T-LoRa Pager LR1121', body)
        self.assertIn('serial=()', headers['Permissions-Policy'])
        self.assertIn('frame-ancestors', headers['Content-Security-Policy'])
        self.assertEqual(int(headers['Content-Length']), len(body))

    def test_build_readiness_workshop(self):
        status, headers, body = self.request('/build-readiness')
        self.assertEqual(status, '200 OK')
        for item in (b'review_public_overlay.py', b'--preflight-only', b'public_native_summary.py', b'G0 is blocked', b'no deletion inferred', b'<!-- SOURCE_VERSION -->'):
            if item == b'<!-- SOURCE_VERSION -->':
                self.assertNotIn(item, body)
            else:
                self.assertIn(item, body)
        for route in ('/contribute', '/docs/developer', '/status', '/support'):
            self.assertIn(b'/build-readiness', self.request(route)[2])
        self.assertEqual(self.request('/build-readiness', 'POST')[0], '405 Method Not Allowed')

    def test_devices(self):
        status, _, body = self.request('/api/v1/devices')
        self.assertEqual(status, '200 OK')
        self.assertEqual(json.loads(body)['devices'][0]['status'], 'development')

    def test_releases_locked(self):
        status, _, body = self.request('/api/v1/releases')
        self.assertEqual(status, '200 OK')
        self.assertEqual(json.loads(body), {'releases': [], 'flashing_enabled': False})

    def test_portal_version(self):
        status, headers, body = self.request('/api/v1/status')
        self.assertEqual(status, '200 OK')
        self.assertEqual(json.loads(body), {'portal_version': '0.1.113', 'kind': 'development-preview', 'documented_source_version': '0.1.113'})
        self.assertIn(b'Meshable OS v0.1.113', self.request('/install')[2])
        self.assertEqual(headers['Cache-Control'], 'no-store')
        self.assertEqual(self.request('/api/v1/status', 'POST')[0], '405 Method Not Allowed')

    def test_health_and_routes(self):
        for path in ('/health/live', '/health/ready', '/install', '/devices', '/docs', '/downloads', '/releases', '/recovery'):
            with self.subTest(path=path):
                self.assertEqual(self.request(path)[0], '200 OK')
        self.assertEqual(self.request('/static/site.css')[1]['Content-Type'], 'text/css; charset=utf-8')

    def test_public_page_slash_aliases(self):
        from app.interfaces.http import PAGE_ROUTES
        for path in sorted(PAGE_ROUTES - {'/'}):
            with self.subTest(path=path):
                self.assertEqual(self.request(path), self.request(path + '/'))
                self.assertEqual(self.request(path, 'HEAD'), self.request(path + '/', 'HEAD'))
                self.assertEqual(self.request(path + '/', 'POST')[0], '405 Method Not Allowed')

    def test_slash_alias_does_not_expand_file_or_api_access(self):
        for path in ('/docs//', '/docs/long-term-memory/', '/docs/../',
                     '/tools/', '/tools/package.py/', '/.uai/', '/static/site.css/',
                     '/api/v1/status/', '/health/live/', '/Docs/'):
            with self.subTest(path=path):
                self.assertEqual(self.request(path)[0], '404 Not Found')
                self.assertEqual(self.request(path, 'HEAD')[2], b'')

    def test_unknown_and_write_requests(self):
        self.assertEqual(self.request('/.env')[0], '404 Not Found')
        self.assertEqual(self.request('/api/v1/releases', 'POST')[0], '405 Method Not Allowed')

    def test_head(self):
        _, headers, body = self.request('/', 'HEAD')
        self.assertEqual(body, b'')
        self.assertGreater(int(headers['Content-Length']), 0)

    def test_escape(self):
        class Repository:
            def list_devices(self):
                return [Device('test', '<script>', 'test', 'test', 'test', 'development')]
        page = Portal(CatalogService(Repository())).page()
        self.assertIn('&lt;script&gt;', page)
        self.assertNotIn('<script>', page)

    def test_meshable_public_brand(self):
        for path in ('/', '/install', '/devices', '/docs', '/downloads', '/releases', '/recovery'):
            with self.subTest(path=path):
                status, _, body = self.request(path)
                self.assertEqual(status, '200 OK')
                self.assertIn(b'| Meshable OS</title>', body)
                self.assertIn(b'MESHABLE<span>.</span>', body)
                self.assertNotIn(b'DualMesh', body)
                self.assertNotIn(b'mesh.builttoresist.com', body)
        self.assertIn(b'Stay connected.<br><em>Beyond the internet.</em>', self.request('/')[2])

    def test_owner_brand_assets(self):
        from pathlib import Path
        from hashlib import sha256
        from app.deployment import verify
        root = Path(__file__).resolve().parents[1]
        identity = verify(root)
        for name, kind in (('meshable-hero.webp','image/webp'),('meshable-logo.png','image/png'),('favicon-16.png','image/png'),('favicon-32.png','image/png')):
            status, headers, body = self.request('/static/' + name)
            self.assertEqual(status,'200 OK')
            self.assertEqual(headers['Content-Type'],kind)
            self.assertEqual(sha256(body).hexdigest(),identity['files']['app/static/'+name])
            self.assertLess(len(body),100_000)
            if kind == 'image/png':
                # PNG IHDR color type 6: actual RGBA, not a white matte.
                self.assertEqual(body[:8], b'\x89PNG\r\n\x1a\n')
                self.assertEqual(body[25], 6)
        for path in ('/','/docs','/install'):
            page=self.request(path)[2]
            for name in ('meshable-logo.png','favicon-16.png','favicon-32.png'):
                self.assertIn(('/static/'+name+'?v='+identity['build_id']).encode(),page)
        home=self.request('/')[2]
        self.assertIn(('/static/meshable-hero.webp?v='+identity['build_id']).encode(),home)
        self.assertIn(b'no live bridging',home)
        self.assertEqual(self.request('/favicon.ico')[2],self.request('/static/favicon-32.png')[2])
        self.assertNotIn(b'/static/meshable-logo.png',self.request('/docs/offline')[2])

    def test_public_manual_and_legal_pages(self):
        for path, heading in {'/docs': b'Meshable OS user manual', '/status': b'What works today', '/contribute': b'Developers and hardware testers wanted', '/disclaimer': b'Safety and disclaimer', '/terms': b'Terms of use', '/privacy': b'Privacy notice'}.items():
            with self.subTest(path=path):
                status, headers, body = self.request(path)
                self.assertEqual(status, '200 OK')
                self.assertIn(heading, body)
                self.assertNotIn(b'<!-- SOURCE_VERSION -->', body)
                self.assertIn(b'Meshable OS v0.1.113', body)
                self.assertIn(b'/terms', body)
                self.assertIn(b'/privacy', body)
                self.assertIn('serial=()', headers['Permissions-Policy'])
                self.assertEqual(self.request(path, 'POST')[0], '405 Method Not Allowed')
        self.assertIn(b'https://github.com/MichaelKappel/Meshable/issues/1', self.request('/contribute')[2])
        self.assertIn(b'DRAFT FOR OPERATOR REVIEW', self.request('/terms')[2])
        self.assertIn(b'DRAFT FOR OPERATOR REVIEW', self.request('/privacy')[2])

    def test_display_strip_evidence_truth_boundary(self):
        for path, text in (('/docs/controls', b'four-scanline strips'),
                           ('/status', b'four-scanline logical display refresh'),
                           ('/api/v1/capabilities', b'four-scanline bounded pixel updates')):
            status, _, body = self.request(path)
            self.assertEqual(status, '200 OK')
            self.assertIn(text, body)
        self.assertIn(b'Physical refresh latency', self.request('/docs/controls')[2])
        self.assertIn(b'"flashing_enabled": false', self.request('/api/v1/releases')[2])

    def test_display_admission_truth_boundary(self):
        for path, text in (('/docs/controls', b'a pixel strip is deferred'),
                           ('/status', b'shared-bus display deferral'),
                           ('/api/v1/capabilities', b'shared-bus deferral'),
                           ('/docs/developer', b'Light controls must be independent of SPI')):
            status, _, body = self.request(path)
            self.assertEqual(status, '200 OK')
            self.assertIn(text, body)
        self.assertIn(b'"flashing_enabled": false', self.request('/api/v1/releases')[2])

    def test_detached_panel_transport_truth_boundary(self):
        for path, text in (('/docs/controls', b'detached ST7796-family byte transport'),
                           ('/status', b'detached ST7796-family strip transport'),
                           ('/api/v1/capabilities', b'detached ST7796-family transport SDK-double tested'),
                           ('/docs/developer', b'Polling may block')):
            status, _, body = self.request(path)
            self.assertEqual(status, '200 OK')
            self.assertIn(text, body)
        self.assertIn(b'"flashing_enabled": false', self.request('/api/v1/releases')[2])

    def test_native_stack_evidence_truth_boundary(self):
        for path, text in (('/docs/developer', b'schema 3 native receipt'),
                           ('/support', b'Native receipt rejects a stack report'),
                           ('/status', b'native receipt now requires and verifies')):
            status, _, body = self.request(path)
            self.assertEqual(status, '200 OK')
            self.assertIn(text, body)
        _, _, body = self.request('/api/v1/capabilities')
        self.assertIn(b'receipt-bound stack report checks', body)
        self.assertIn(b'no genuine target build receipt', body)
        self.assertIn(b'"flashing_enabled": false', self.request('/api/v1/releases')[2])
