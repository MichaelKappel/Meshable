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
    def test_only_reviewed_creative_pdf_allowed(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); path=root/"docs/long-term-memory/research"; path.mkdir(parents=True)
            (path/"creative-method-source.pdf").write_bytes(b"reviewed PDF")
            with patch.object(package,"ROOT",root):
                self.assertEqual(len(list(package.source_files())),1)
                (path/"other.pdf").write_bytes(b"unreviewed PDF")
                with self.assertRaisesRegex(ValueError,"Unclassified source file"):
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

    def test_flat_github_update_exact_inventory(self):
        import hashlib
        from zipfile import ZipFile
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); source=root/'memory.uai'; web=root/'index.html'
            source.write_bytes(b'memory'); web.write_bytes(b'website')
            (root/'tools').mkdir(); (root/'tools/public-native-workflow.txt').write_text('manual-only workflow')
            out=root/'out.zip'
            with patch.object(package,'ROOT',root), patch.object(package,'source_files',return_value=[(source,'meshable-os/.uai/memory.uai')]), patch.object(package,'web_files',return_value=[(web,'index.html')]):
                package.write_github_update(out,'0.1.51')
                before=out.read_bytes()
                package.write_github_update(out,'0.1.51')
                self.assertEqual(out.read_bytes(),before)
            with ZipFile(out) as archive:
                self.assertIsNone(archive.testzip())
                self.assertEqual(set(archive.namelist()),{'Meshable/.uai/memory.uai','Meshable-Web/index.html','.github/workflows/meshable-native-compile.yml','START-HERE.md','SHA256SUMS.txt'})
                manifest={line.split('  ',1)[1]:line.split('  ',1)[0] for line in archive.read('SHA256SUMS.txt').decode().splitlines()}
                self.assertEqual(set(manifest),set(archive.namelist())-{'SHA256SUMS.txt'})
                for name,digest in manifest.items():
                    self.assertEqual(hashlib.sha256(archive.read(name)).hexdigest(),digest)

    def test_flat_github_update_rejects_nested_zip(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); source=root/'archive.txt'; web=root/'index.html'
            source.write_bytes(b'PK\x03\x04nested'); web.write_bytes(b'website')
            (root/'tools').mkdir(); (root/'tools/public-native-workflow.txt').write_text('manual-only workflow')
            with patch.object(package,'ROOT',root), patch.object(package,'source_files',return_value=[(source,'meshable-os/docs/archive.txt')]), patch.object(package,'web_files',return_value=[(web,'index.html')]):
                with self.assertRaisesRegex(ValueError,'Nested ZIP'):
                    package.write_github_update(root/'out.zip','0.1.51')

    def test_only_reviewed_native_config_script_allowed(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); path=root/'firmware/tests'; path.mkdir(parents=True)
            (path/'check_native_config.cmake').write_text('reviewed host-only test')
            with patch.object(package,'ROOT',root):
                self.assertEqual(len(list(package.source_files())),1)
                (path/'other.cmake').write_text('unreviewed')
                with self.assertRaisesRegex(ValueError,'Unclassified source file'):
                    list(package.source_files())
