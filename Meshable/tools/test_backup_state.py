import json
from pathlib import Path
import tempfile
import unittest
from backup_state import backup, restore, verify, FILES, MANIFEST


class BackupTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        self.source, self.backup, self.target = (root / name for name in ('source', 'backup', 'target'))
        for path in (self.source, self.backup, self.target):
            path.mkdir()
        (self.source / FILES[0]).write_bytes(b'fixture preference')
        (self.source / FILES[2]).write_bytes(b'torn workspace')
        (self.source / 'unrelated.map').write_bytes(b'not included')

    def test_backup_restore_exact_bytes(self):
        self.assertEqual(backup(self.source, self.backup), 2)
        self.assertEqual(set(verify(self.backup)), {FILES[0], FILES[2]})
        self.assertEqual(restore(self.backup, self.target), 2)
        self.assertEqual((self.target / FILES[2]).read_bytes(), b'torn workspace')
        self.assertFalse((self.target / 'unrelated.map').exists())
        with self.assertRaises(ValueError):
            restore(self.backup, self.target)
        with self.assertRaises(ValueError):
            backup(self.source, self.backup)

    def test_tampered_backup_rejected_before_restore(self):
        backup(self.source, self.backup)
        (self.backup / FILES[0]).write_bytes(b'tampered')
        with self.assertRaises(ValueError):
            restore(self.backup, self.target)
        self.assertEqual(list(self.target.iterdir()), [])

    def test_unknown_path_manifest_rejected(self):
        backup(self.source, self.backup)
        path = self.backup / MANIFEST
        obj = json.loads(path.read_text())
        obj['files']['../unrelated'] = obj['files'][FILES[0]]
        path.write_text(json.dumps(obj))
        with self.assertRaises(ValueError):
            verify(self.backup)

    def test_nonempty_destination_and_oversized_source(self):
        (self.backup / 'existing').write_bytes(b'keep')
        with self.assertRaises(ValueError):
            backup(self.source, self.backup)
        (self.source / FILES[1]).write_bytes(b'x'*65537)
        with self.assertRaises(ValueError):
            backup(self.source, self.target)
        self.assertEqual(list(self.target.iterdir()), [])

    def test_symlink_rejected(self):
        try:
            (self.source / FILES[1]).symlink_to(self.source / FILES[0])
        except (OSError, NotImplementedError):
            self.skipTest('symlinks unavailable')
        with self.assertRaises(ValueError):
            backup(self.source, self.target)

    def test_unexpected_backup_file_rejected(self):
        backup(self.source, self.backup)
        (self.backup / 'extra').write_bytes(b'extra')
        with self.assertRaises(ValueError):
            verify(self.backup)
