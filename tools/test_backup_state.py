import json
from pathlib import Path
import tempfile
import unittest
from backup_state import backup, restore, verify, FILES, SEALED_FILES, MANIFEST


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

    def test_public_fixture_replay_record_copied_exactly(self):
        data=b'MPKIRP01'+bytes(range(36))
        (self.source / FILES[4]).write_bytes(data)
        self.assertEqual(backup(self.source,self.backup),3)
        self.assertEqual(verify(self.backup)[FILES[4]],data)
        self.assertEqual(restore(self.backup,self.target),3)
        self.assertEqual((self.target/FILES[4]).read_bytes(),data)

    def test_outgoing_id_domain_copied_exactly_even_if_torn(self):
        leaf='meshable-pki-outgoing.bin'
        self.assertEqual(FILES[-1],leaf)
        data=b'MPKITX01'+bytes(range(19))
        (self.source/leaf).write_bytes(data)
        self.assertEqual(backup(self.source,self.backup),3)
        self.assertEqual(verify(self.backup)[leaf],data)
        self.assertEqual(restore(self.backup,self.target),3)
        self.assertEqual((self.target/leaf).read_bytes(),data)

    def test_public_vault_slots_copied_exactly_even_if_torn(self):
        for name,body in zip(FILES[5:7],(b'public encrypted fixture',b'torn fixture')):
            (self.source/name).write_bytes(body)
        self.assertEqual(backup(self.source,self.backup),4)
        self.assertEqual(restore(self.backup,self.target),4)
        for name in FILES[5:7]:
            self.assertEqual((self.source/name).read_bytes(),(self.target/name).read_bytes())

    def test_archive_shelf_exact_copy_including_torn_segment(self):
        names=tuple(f'meshable-archive-{i}.bin' for i in range(8))
        self.assertEqual(FILES[7:15],names)
        for i,name in enumerate(names):
            (self.source/name).write_bytes(bytes([i])*(5087 if i<7 else 64))
        (self.source/'meshable-archive-8.bin').write_bytes(b'outside quota')
        self.assertEqual(backup(self.source,self.backup),10)
        self.assertEqual(restore(self.backup,self.target),10)
        for name in names:
            self.assertEqual((self.source/name).read_bytes(),(self.target/name).read_bytes())
        self.assertFalse((self.target/'meshable-archive-8.bin').exists())

    def test_sealed_workspace_pair_exact_copy_and_no_mixed_domain(self):
        for name in FILES[:3]:
            (self.source / name).unlink(missing_ok=True)
        for name, data in zip(SEALED_FILES, (b'ciphertext', b'torn ciphertext')):
            (self.source / name).write_bytes(data)
        (self.source / 'external-key-not-a-state-record').write_bytes(b'public-test-sentinel')
        self.assertEqual(backup(self.source, self.backup), 2)
        self.assertEqual(set(verify(self.backup)), set(SEALED_FILES))
        self.assertEqual(restore(self.backup, self.target), 2)
        self.assertEqual({p.name for p in self.target.iterdir()}, set(SEALED_FILES))
        self.assertEqual((self.target / SEALED_FILES[1]).read_bytes(), b'torn ciphertext')

    def test_mixed_legacy_and_sealed_workspace_denied_before_copy(self):
        (self.source / SEALED_FILES[0]).write_bytes(b'ciphertext')
        with self.assertRaises(ValueError):
            backup(self.source, self.backup)
        self.assertEqual(list(self.backup.iterdir()), [])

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

    def test_hard_link_rejected(self):
        import os
        os.link(self.source / FILES[0], self.source / FILES[1])
        with self.assertRaises(ValueError):
            backup(self.source, self.backup)
        self.assertEqual(list(self.backup.iterdir()), [])

    def test_busy_source_and_destination_rejected(self):
        import sys
        if not sys.platform.startswith('linux'):
            self.skipTest('Linux advisory directory ownership only')
        from backup_state import directory_claim
        for locked in (self.source, self.backup):
            with directory_claim(locked):
                with self.assertRaises(ValueError):
                    backup(self.source, self.backup)
                self.assertEqual(list(self.backup.iterdir()), [])
        self.assertEqual(backup(self.source, self.backup), 2)
        with directory_claim(self.backup):
            with self.assertRaises(ValueError):
                verify(self.backup)
            with self.assertRaises(ValueError):
                restore(self.backup, self.target)
            self.assertEqual(list(self.target.iterdir()), [])
        with directory_claim(self.target):
            with self.assertRaises(ValueError):
                restore(self.backup, self.target)
            self.assertEqual(list(self.target.iterdir()), [])
