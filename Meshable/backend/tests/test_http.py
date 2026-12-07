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
        self.assertEqual(json.loads(body), {'portal_version': '0.1.12', 'kind': 'development-preview', 'documented_source_version': '0.1.92'})
        self.assertIn(b'v0.1.12 installer preview', self.request('/install')[2])
        self.assertEqual(headers['Cache-Control'], 'no-store')
        self.assertEqual(self.request('/api/v1/status', 'POST')[0], '405 Method Not Allowed')

    def test_health_and_routes(self):
        for path in ('/health/live', '/health/ready', '/install', '/devices', '/docs', '/downloads', '/releases', '/recovery'):
            with self.subTest(path=path):
                self.assertEqual(self.request(path)[0], '200 OK')
        self.assertEqual(self.request('/static/site.css')[1]['Content-Type'], 'text/css; charset=utf-8')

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
        self.assertIn(b'Different networks.<br>One connection.', self.request('/')[2])

    def test_public_manual_and_legal_pages(self):
        for path, heading in {'/docs': b'Meshable OS user manual', '/status': b'What works today', '/contribute': b'Developers and hardware testers wanted', '/disclaimer': b'Safety and disclaimer', '/terms': b'Terms of use', '/privacy': b'Privacy notice'}.items():
            with self.subTest(path=path):
                status, headers, body = self.request(path)
                self.assertEqual(status, '200 OK')
                self.assertIn(heading, body)
                self.assertNotIn(b'<!-- SOURCE_VERSION -->', body)
                self.assertIn(b'source 0.1.92', body)
                self.assertIn(b'/terms', body)
                self.assertIn(b'/privacy', body)
                self.assertIn('serial=()', headers['Permissions-Policy'])
                self.assertEqual(self.request(path, 'POST')[0], '405 Method Not Allowed')
        self.assertIn(b'https://github.com/MichaelKappel/Meshable/issues/1', self.request('/contribute')[2])
        self.assertIn(b'DRAFT FOR OPERATOR REVIEW', self.request('/terms')[2])
        self.assertIn(b'DRAFT FOR OPERATOR REVIEW', self.request('/privacy')[2])
