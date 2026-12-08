import unittest
from html import escape
from app import create_app
from app.tour_captures import LESSON_CAPTURES

class GuidedPracticeTests(unittest.TestCase):
    def test_replay_content_and_fallback(self):
        portal = create_app(); page = portal.page('/learn')
        self.assertEqual(len(LESSON_CAPTURES), 5)
        self.assertEqual(page.count('class="screen-capture"'), 20)
        self.assertEqual(page.count('class="lesson-stage"'), 20)
        self.assertEqual(page.count('class="lesson-controls" hidden'), 5)
        for key, title, guide, steps, question, correct, incorrect in LESSON_CAPTURES:
            self.assertIn(f'id="lesson-{key}"', page)
            for heading, commands, note, frame in steps:
                for text in (heading, commands, note, frame): self.assertIn(escape(text), page)
            self.assertIn(escape(question),page)
            self.assertIn(f'href="{guide}"',page)
        self.assertIn('Guided recordings, not a running emulator.',page)
        self.assertNotIn('<form',page)
        source=portal.static['/static/learn.js'][1]
        for forbidden in (b'fetch(',b'XMLHttpRequest',b'localStorage',b'innerHTML',b'WebSocket'):
            self.assertNotIn(forbidden,source)
        self.assertIn('href="/learn"',portal.page('/'))
        self.assertEqual(portal.release_status(),{'releases':[],'flashing_enabled':False})

    def test_checkpoint_semantics(self):
        drafts, inbox, queued, cleanup, saver = [x[3] for x in LESSON_CAPTURES]
        self.assertEqual(drafts[0][3], drafts[2][3])
        self.assertIn('Resume MeshCore draft (RAM)', drafts[1][3])
        self.assertIn('Review before queueing | MeshCore',drafts[3][3])
        self.assertIn('Unread MT:1 MC:1',inbox[0][3])
        self.assertIn('Keep (safe)',inbox[1][3])
        self.assertIn('Read | Unread MT:0 MC:1',inbox[3][3])
        self.assertIn('Keep queued (safe)',queued[1][3]); self.assertIn('MC:0',queued[2][3])
        self.assertIn('Corrected message',queued[3][3]); self.assertIn('Review before queueing | MeshCore',queued[3][3])
        self.assertIn('Keep all (safe)',cleanup[2][3]); self.assertIn('1 read matches in current view',cleanup[2][3])
        self.assertIn('unread arrival',cleanup[3][3]); self.assertIn('Unread MT:1 MC:0',cleanup[3][3])
        self.assertIn('ENERGY SAVER ON',saver[1][3]); self.assertIn('Still here',saver[2][3])
        self.assertIn('Energy Saver OFF',saver[3][3])
        self.assertIn('Unread MT:1 MC:0',saver[3][3])
