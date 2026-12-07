import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile
from public_review import selected, write_review, verify_review


class ReviewSelectionTests(unittest.TestCase):
    def test_excludes_private_and_unclassified(self):
        for name in ('.uai/totem.uai', 'HANDOFF-PROMPT.md', 'docs/long-term-memory/research/raw/abc.md',
                     'docs/long-term-memory/reports/evidence/v0.1.95/LOG.txt',
                     'agent-file-handoff/Content/private.py', 'tools/unreviewed.py',
                     'firmware/example.bin', 'firmware/.private/example.cpp',
                     'backend/app/../../private.py', '/firmware/example.cpp',
                     'backend/app/config.json', 'backend/app/private.txt', 'firmware/.private.cpp'):
            with self.subTest(name=name):
                self.assertFalse(selected(name))

    def test_includes_native_host_and_website(self):
        for name in ('CMakeLists.txt', 'LICENSE', 'firmware/native-idf/sdkconfig.defaults',
                     'firmware/native-idf/main/CMakeLists.txt', 'firmware/tests/check_native_config.cmake',
                     'simulator/main.cpp', 'tools/build_native_idf.py', 'tools/check_public_source.py',
                     'backend/app/domain/flash_validation.py', 'backend/tests/test_http.py', 'backend/DEPLOY.md'):
            with self.subTest(name=name):
                self.assertTrue(selected(name))

    def test_archive_exact_and_rejects_changes(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            files = {'Meshable/CMakeLists.txt': b'project', 'Meshable-Web/index.html': b'web'}
            with patch('public_review.payload', return_value=('0.1.101', files)):
                archive = write_review(root)
                self.assertEqual(verify_review(archive), 2)
                with self.assertRaises(FileExistsError):
                    write_review(root)
                with ZipFile(archive, 'w') as changed:
                    for name, data in sorted(files.items()):
                        changed.writestr(name, data + b'changed')
                with self.assertRaisesRegex(ValueError, 'payload changed'):
                    verify_review(archive)
                with ZipFile(archive, 'a') as changed:
                    changed.writestr('.uai/private.uai', b'excluded')
                with self.assertRaisesRegex(ValueError, 'inventory'):
                    verify_review(archive)
