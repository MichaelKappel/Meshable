import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import package
class SourceInventoryTests(unittest.TestCase):
    def test_no_silent_omission(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); (root/'docs').mkdir(); (root/'docs'/'figure.png').write_bytes(b'example')
            with patch.object(package,'ROOT',root):
                with self.assertRaisesRegex(ValueError,'Unclassified source file'):
                    list(package.source_files())
    def test_symlink_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); (root/'docs').mkdir(); (root/'docs'/'missing.md').symlink_to(root/'missing')
            with patch.object(package,'ROOT',root):
                with self.assertRaisesRegex(ValueError,'Unexpected symlink'):
                    list(package.source_files())

    def test_workflow_allowlist(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); path=root/'.github/workflows'; path.mkdir(parents=True)
            (path/'ci.yml').write_text('reviewed')
            (path/'embedded.yml').write_text('reviewed')
            with patch.object(package,'ROOT',root):
                self.assertEqual(len(list(package.source_files())),2)
                (path/'unexpected.yml').write_text('unreviewed')
                with self.assertRaisesRegex(ValueError,'Unclassified source file'):
                    list(package.source_files())
