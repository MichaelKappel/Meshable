import unittest
from html import escape
import source_test_bootstrap  # production entry, once per test interpreter
from app import create_app
from app.tour_captures import LESSON_CAPTURES

class GuidedPracticeTests(unittest.TestCase):
    def test_replay_content_and_fallback(self):
        portal = create_app(); page = portal.page('/learn')
        self.assertEqual(len(LESSON_CAPTURES), 13)
        self.assertEqual(page.count('class="screen-capture"'), 52)
        self.assertEqual(page.count('class="lesson-stage"'), 52)
        self.assertEqual(page.count('class="lesson-controls" hidden'), 13)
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
        for title in ('Meshable OS','Meshable Core','Meshable Flash','Meshable.org'):
            self.assertIn('<h3>'+title+'</h3>',portal.page('/'))
        self.assertEqual(portal.release_status(),{'releases':[],'flashing_enabled':False})

    def test_checkpoint_semantics(self):
        drafts, inbox, queued, cleanup, saver, contact, conversation = [x[3] for x in LESSON_CAPTURES[2:9]]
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

    def test_contact_lesson(self):
        contact = LESSON_CAPTURES[7][3]
        self.assertIn('Add sender label | identity unverified', contact[1][3])
        self.assertIn('Local: Rover', contact[2][3])
        self.assertIn('Inbox 1/1 | Local: Rover', contact[3][3])
        self.assertIn('MeshCore | Sender unverified', contact[3][3])

    def test_conversation_lesson(self):
        conversation = LESSON_CAPTURES[8][3]
        self.assertIn('Find: Tr', conversation[0][3])
        self.assertIn('Contact actions | local, unverified', conversation[1][3])
        self.assertIn('1/1 | MeshCore | RX', conversation[2][3])
        self.assertIn('Compose | MeshCore', conversation[3][3])
        self.assertIn('Message (0/160 bytes RAM)', conversation[3][3])

    def test_tx_result_lesson(self):
        tx = LESSON_CAPTURES[1][3]
        self.assertIn('Busy deferrals: 1 | R: results',tx[1][3])
        self.assertIn('Adapter accepted; delivery unknown',tx[2][3])
        self.assertIn('No queued messages',tx[3][3])

    def test_hold_lesson(self):
        hold = LESSON_CAPTURES[0][3]
        self.assertIn('TX HOLD',hold[0][3])
        self.assertIn('In:1',hold[1][3])
        self.assertIn('Keep held (safe)',hold[2][3])
        self.assertIn('Adapter accepted; delivery unknown',hold[3][3])
        self.assertNotIn('TX HOLD',hold[3][3])

    def test_selective_history_lesson(self):
        steps = LESSON_CAPTURES[9][3]
        self.assertIn('Keep inbox only (safe)', steps[0][3])
        self.assertIn('Keep this', steps[1][3])
        self.assertIn('Remove ONE reviewed history entry', steps[2][3])
        self.assertIn('No selected match', steps[3][3])
        self.assertIn('In:2', steps[3][3])

    def test_adapter_report_lesson(self):
        steps = LESSON_CAPTURES[10][3]
        self.assertIn('Awaiting adapter report', steps[0][3])
        self.assertIn('Adapter response; not delivery proof', steps[1][3])
        self.assertEqual(steps[1][3],steps[2][3])
        self.assertIn('No queued messages',steps[3][3])
