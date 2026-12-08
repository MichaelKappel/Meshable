import shutil
import tempfile
import unittest
from pathlib import Path
from research_originals import RAW, MANIFEST, verify_originals, reviewed_image_false_positive
from package import SECRET_PATTERN, ROOT, check_file

class ResearchOriginalTests(unittest.TestCase):
    def test_exact_originals_and_packager(self):
        originals = verify_originals(ROOT)
        self.assertEqual(len(originals), 8)
        for p in originals:
            self.assertEqual(check_file(p), p.read_bytes())

    def test_changed_and_extra_original_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            shutil.copytree(ROOT / RAW, root / RAW)
            shutil.copyfile(ROOT / MANIFEST, root / MANIFEST)
            p = next((root / RAW).iterdir())
            data = p.read_bytes()
            p.write_bytes(data + b'changed')
            with self.assertRaisesRegex(ValueError, 'bytes changed'):
                verify_originals(root)
            p.write_bytes(data)
            (root / RAW / 'extra.md').write_text('extra')
            with self.assertRaisesRegex(ValueError, 'inventory differs'):
                verify_originals(root)

    def test_exception_is_digest_and_path_bound(self):
        rel = RAW / 'Meshable OS Embedded Software Architecture.md'
        data = (ROOT / rel).read_bytes()
        match = SECRET_PATTERN.search(data)
        self.assertIsNotNone(match)
        self.assertTrue(reviewed_image_false_positive(rel, data, match))
        self.assertFalse(reviewed_image_false_positive(rel, data + b'x', match))
        self.assertFalse(reviewed_image_false_positive(Path('other.md'), data, match))
