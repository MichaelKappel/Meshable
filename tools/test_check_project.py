import contextlib
import io
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch
from check_project import binary, check_simulator, main, verify_test_inventory, REQUIRED_LINUX_TESTS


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

    def test_missing_required_ctest_rejected(self):
        names = sorted(REQUIRED_LINUX_TESTS)
        with patch('check_project.sys.platform', 'linux'):
            verify_test_inventory({'tests':[{'name':n} for n in names]})
            with self.assertRaisesRegex(ValueError, 'Missing required'):
                verify_test_inventory({'tests':[{'name':n} for n in names[1:]]})

    def test_empty_duplicate_and_disabled_ctest_rejected(self):
        with patch('check_project.sys.platform', 'win32'):
            for cases in ([], [{'name':'a'}, {'name':'a'}], [{'name':'a','properties':[{'name':'DISABLED','value':True}]}], [{'name':'a','properties':[{'name':'SKIP_RETURN_CODE','value':77}]}]):
                with self.assertRaises(ValueError):
                    verify_test_inventory({'tests':cases})
