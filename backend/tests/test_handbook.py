"""Offline field guide must be self-contained, canonical and version-bound."""
from hashlib import sha256
from base64 import b64encode
from html import escape
from html.parser import HTMLParser
from urllib.parse import urlsplit
import unittest
import source_test_bootstrap  # production entry, once per test interpreter
from app import create_app
from app.handbook import CSS, POLICY, parts
from app.interfaces.http import MANUAL_CHAPTERS, SOURCE_VERSION, Topics
from app.tour_captures import CAPTURES, LESSON_CAPTURES


class Inventory(HTMLParser):
    def __init__(self, html):
        super().__init__(); self.tags=[]; self.links=[]; self.ids=[]; self.attributes=[]; self.feed(html)
    def handle_starttag(self, tag, attrs):
        self.tags.append(tag); self.attributes.extend(attrs)
        values=dict(attrs)
        if 'id' in values: self.ids.append(values['id'])
        if 'href' in values: self.links.append(values['href'])


class HandbookTests(unittest.TestCase):
    def setUp(self):
        self.app=create_app(); self.html=self.app.page('/docs/offline'); self.inventory=Inventory(self.html)
    def test_complete_canonical_reference(self):
        for path,prefix,title in parts(MANUAL_CHAPTERS):
            self.assertIn(prefix,self.inventory.ids)
            self.assertIn(f'href="#{prefix}"',self.html)
        for slug,_,_ in MANUAL_CHAPTERS:
            for anchor,title in Topics(self.app.sections['doc-'+slug]).items:
                self.assertIn('chapter-'+slug+'--'+anchor,self.inventory.ids)
                self.assertIn(escape(title),self.html)
        for capture in CAPTURES:
            self.assertIn(escape(capture[-1]),self.html)
        for lesson in LESSON_CAPTURES:
            for heading,commands,note,frame in lesson[3]:
                for value in (heading,commands,note,frame): self.assertIn(escape(value),self.html)
        self.assertEqual(self.html.count('class="screen-capture"'),58)
        self.assertIn('No approved hardware firmware',self.html)
        self.assertIn('Do not rely on Meshable for emergency communications',self.html)
        self.assertIn('Meshable recovery is not validated',self.html)
    def test_no_active_resources_or_broken_anchors(self):
        inv=self.inventory
        self.assertEqual(inv.tags.count('h1'),1)
        self.assertEqual(inv.tags.count('style'),1)
        self.assertEqual(len(inv.ids),len(set(inv.ids)))
        self.assertFalse(set(inv.tags)&{'script','iframe','object','embed','link','img','audio','video','form','input'})
        self.assertFalse(any(k.startswith('on') or k in {'src','srcset','style','action','formaction','ping'} for k,v in inv.attributes))
        for link in inv.links:
            if link.startswith('#'): self.assertIn(link[1:],inv.ids)
            else: self.assertIn(urlsplit(link).scheme,{'http','https'})
        self.assertNotIn('url(',CSS)
        self.assertNotIn('@import',CSS)
        self.assertIn('sha256-'+b64encode(sha256(CSS.encode()).digest()).decode(),POLICY)
        self.assertIn("connect-src 'none'",POLICY)
        self.assertIn("script-src 'none'",POLICY)
    def test_download_identity_and_http_contract(self):
        self.assertIn('download="Meshable-v'+SOURCE_VERSION+'-Offline-Manual.html"',self.app.page('/docs'))
        self.assertIn('href="/docs/offline"',self.app.page('/'))
        for method in ('GET','HEAD','POST'):
            result=[]; body=b''.join(self.app({'PATH_INFO':'/docs/offline','REQUEST_METHOD':method},lambda s,h: result.extend([s,dict(h)])))
            status,headers=result
            self.assertEqual(headers['X-Meshable-Version'],SOURCE_VERSION)
            if method=='POST': self.assertEqual(status,'405 Method Not Allowed'); continue
            self.assertEqual(status,'200 OK'); self.assertEqual(headers['Content-Security-Policy'],POLICY+"; frame-ancestors 'none'")
            self.assertEqual(headers['Cache-Control'],'no-store')
            self.assertEqual(int(headers['Content-Length']),len(self.html.encode()))
            self.assertEqual(body,self.html.encode() if method=='GET' else b'')
        self.assertEqual(self.app.release_status(),{'releases':[],'flashing_enabled':False})
        self.assertEqual(self.app.page('/docs/offline'),self.html)
    def test_mismatch_visible_in_saved_copy(self):
        self.app.identity['package_match']=False
        self.assertIn('WARNING: package identity mismatch',self.app.page('/docs/offline'))
