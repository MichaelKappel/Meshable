import contextlib
import io
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch
from check_project import binary, check_simulator, main


class CheckProjectTests(unittest.TestCase):
    def test_missing_binary(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaises(ValueError):
                binary(Path(temp), 'nonexistent')

    def test_empty_simulator_transcript_rejected(self):
        with patch('check_project.run', return_value=subprocess.CompletedProcess([], 0, '', '')):
            with self.assertRaises(ValueError):
                check_simulator(Path('mock'))

    def test_refuse_evidence_without_embedded(self):
        with patch('sys.argv', ['check_project', '--evidence-dir', 'unused']), contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(main(), 1)

    def test_refuse_overwrite(self):
        with tempfile.TemporaryDirectory() as temp:
            (Path(temp)/'meshable-receipt.json').write_text('preserved')
            with patch('sys.argv', ['check_project', '--embedded', '--evidence-dir', temp]), contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(main(), 1)
            self.assertEqual((Path(temp)/'meshable-receipt.json').read_text(), 'preserved')
