"""Public documentation is discoverable, versioned and has no broken internal links."""
from html.parser import HTMLParser
from urllib.parse import urlsplit
import unittest
from app import create_app
from app.interfaces.http import PAGE_ROUTES, MANUAL_CHAPTERS, SOURCE_VERSION


class Page(HTMLParser):
    def __init__(self, body):
        super().__init__(); self.ids = []; self.links = []; self.headings = 0
        self.feed(body)
    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        if 'id' in a: self.ids.append(a['id'])
        if tag == 'h1': self.headings += 1
        if tag in ('a', 'link', 'script'):
            link = a.get('href', a.get('src', ''))
            if link: self.links.append(link)


class ManualTests(unittest.TestCase):
    def setUp(self): self.portal = create_app()
    def test_routes_links_and_anchors(self):
        pages = {route: Page(self.portal.page(route)) for route in PAGE_ROUTES}
        for route, page in pages.items():
            with self.subTest(route=route):
                self.assertEqual(page.headings, 1)
                self.assertEqual(len(page.ids), len(set(page.ids)))
                self.assertIn('main', page.ids)
                for link in page.links:
                    target = urlsplit(link)
                    if target.scheme or target.netloc: continue
                    path = target.path or route
                    self.assertTrue(path in pages or path in self.portal.static or path == '/admin' or path.startswith('/api/v1/'), (route, link))
                    if target.fragment and path in pages:
                        self.assertIn(target.fragment, pages[path].ids, (route, link))
    def test_manual_navigation_and_version(self):
        home = self.portal.page('/docs')
        self.assertIn('id="manual-query"', home)
        self.assertEqual(len(MANUAL_CHAPTERS), 5)
        for slug, title, _ in MANUAL_CHAPTERS:
            path = '/docs/' + slug
            self.assertIn(f'href="{path}"', home)
            chapter = self.portal.page(path)
            self.assertIn(f'<h1>{title}</h1>', chapter)
            self.assertIn(f'href="{path}" aria-current="page"', chapter)
            self.assertIn(SOURCE_VERSION, chapter)
            self.assertIn('Host simulator only', chapter)
            self.assertNotIn('<!-- MANUAL_', chapter)
    def test_support_no_upload(self):
        body = self.portal.page('/support')
        self.assertIn('Project version: ' + SOURCE_VERSION, body)
        self.assertNotIn('<form', body)
        self.assertNotIn('type="file"', body)
        self.assertIn('Do not flash', body)
        self.assertIn('Devices and compatibility', self.portal.page('/devices'))
        self.assertNotIn('Different networks.', self.portal.page('/devices'))
    def test_search_local_and_release_lock(self):
        kind, source = self.portal.static['/static/manual.js']
        self.assertEqual(kind, 'application/javascript')
        for forbidden in (b'fetch(', b'XMLHttpRequest', b'localStorage', b'innerHTML'):
            self.assertNotIn(forbidden, source)
        self.assertEqual(self.portal.release_status(), {'releases': [], 'flashing_enabled': False})

    def test_public_readme_onboarding(self):
        body = self.portal.page('/contribute')
        self.assertIn('id="start-contributing"', body)
        self.assertIn('From first visit to first contribution', body)
        self.assertIn('https://github.com/MichaelKappel/Meshable.org#readme', body)
        self.assertIn('https://github.com/MichaelKappel/Meshable.org/security', body)
        self.assertIn('git clone https://github.com/MichaelKappel/Meshable.org.git', self.portal.page('/docs/getting-started'))
        self.assertIn('repository-root README', self.portal.page('/status'))
        self.assertIn('href="/contribute#start-contributing"', self.portal.page('/'))

    def test_queued_correction_discoverable(self):
        page=self.portal.page('/docs/messaging')
        self.assertIn('id="edit-queued"', page)
        self.assertIn('does not freeze the queue', page)
        self.assertIn('href="/learn#lesson-edit-queued"', page)
        self.assertIn('href="/docs/messaging#edit-queued"', self.portal.page('/support'))
        self.assertIn('reviewed return of still-queued messages',self.portal.page('/status'))
        self.assertEqual(self.portal.release_status(), {'releases': [], 'flashing_enabled': False})

    def test_read_cleanup_discoverable(self):
        page=self.portal.page('/docs/messaging')
        self.assertIn('id="read-cleanup"',page)
        self.assertIn('href="/learn#lesson-cleanup"',page)
        self.assertIn('does not clear the missed counter',page)
        self.assertIn('href="/docs/messaging#read-cleanup"',self.portal.page('/support'))
        self.assertIn('reviewed cleanup of exact already-read inbox matches',self.portal.page('/status'))
        self.assertIn('reviewed read-match cleanup',self.portal.page('/status'))
        self.assertIn('safe inbox cleanup',self.portal.page('/'))
        self.assertIn('chapter-messaging--read-cleanup',self.portal.page('/docs/offline'))
        self.assertEqual(self.portal.release_status(),{'releases':[],'flashing_enabled':False})

    def test_contact_workflow_discoverable(self):
        self.assertIn('href="/learn#lesson-contact"',self.portal.page('/docs/storage'))
        self.assertIn('href="/docs/storage#sender-label"',self.portal.page('/docs/messaging'))
        self.assertIn('chapter-storage--sender-label',self.portal.page('/docs/offline'))
        self.assertIn('network-qualified label search',self.portal.page('/status'))

    def test_contact_conversation_discoverable(self):
        self.assertIn('id="contact-conversation"',self.portal.page('/docs/messaging'))
        self.assertIn('href="/docs/messaging#contact-conversation"',self.portal.page('/docs/storage'))
        self.assertIn('chapter-messaging--contact-conversation',self.portal.page('/docs/offline'))
        self.assertIn('reviewed contact-to-conversation navigation',self.portal.page('/status'))

    def test_conversation_draft_discoverable(self):
        self.assertIn('id="conversation-draft"',self.portal.page('/docs/messaging'))
        self.assertIn('href="/docs/messaging#conversation-draft"',self.portal.page('/docs/storage'))
        self.assertIn('chapter-messaging--conversation-draft',self.portal.page('/docs/offline'))
        self.assertIn('reviewed reopening of an exact matching saved conversation draft',self.portal.page('/status'))
        self.assertEqual(self.portal.release_status(),{'releases':[],'flashing_enabled':False})
