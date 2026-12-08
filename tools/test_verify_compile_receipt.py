import contextlib
import copy
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from compile_probe import APP_LIMIT, CORE, FQBN, source_hashes
from verify_compile_receipt import MAX_RECEIPT_BYTES, main, read_receipt, verify


class VerifyReceiptTests(unittest.TestCase):
    def setUp(self):
        self.data = b'synthetic test bytes, not firmware'
        self.receipt = dict(schema=1, kind='compile-only-diagnostic', core_version=CORE,
                            fqbn=FQBN, source_sha256=source_hashes(),
                            application_bytes=len(self.data),
                            application_sha256=hashlib.sha256(self.data).hexdigest(),
                            physical_tested=False, release_approved=False)

    def test_matching_receipt(self):
        self.assertEqual(verify(self.receipt), len(source_hashes()))

    def test_wrong_metadata(self):
        for field, value in [('schema', True), ('schema', 2), ('kind', 'release'),
                             ('core_version', '3.3.1'), ('fqbn', 'wrong'),
                             ('physical_tested', True), ('release_approved', 0),
                             ('application_bytes', True), ('application_bytes', 0),
                             ('application_bytes', APP_LIMIT + 1), ('application_sha256', 'invalid')]:
            with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                verify(dict(self.receipt, **{field: value}))
        with self.assertRaises(ValueError):
            verify(dict(self.receipt, unexpected='extra'))

    def test_stale_missing_and_extra_sources(self):
        for change in ('stale', 'missing', 'extra'):
            receipt = copy.deepcopy(self.receipt)
            sources = receipt['source_sha256']
            key = next(iter(sources))
            if change == 'stale':
                sources[key] = '0' * 64
            elif change == 'missing':
                del sources[key]
            else:
                sources['../../untrusted'] = '0' * 64
            with self.subTest(change=change), self.assertRaises(ValueError):
                verify(receipt)

    def test_optional_binary(self):
        with tempfile.TemporaryDirectory() as temp:
            binary = Path(temp)/'test.bin'
            binary.write_bytes(self.data)
            self.assertEqual(verify(self.receipt, binary), len(source_hashes()))
            for data in (b'x', b'x' * len(self.data), b'x' * (APP_LIMIT + 1)):
                binary.write_bytes(data)
                with self.assertRaises(ValueError):
                    verify(self.receipt, binary)

    def test_bounded_json_and_duplicate_keys(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'receipt.json'
            path.write_text(json.dumps(self.receipt), encoding='utf-8')
            self.assertEqual(read_receipt(path), self.receipt)
            for data in (b'', b'x' * (MAX_RECEIPT_BYTES + 1), b'\xff', b'{',
                         b'{"a":1,"a":2}', b'{"a":{"b":1,"b":2}}'):
                path.write_bytes(data)
                with self.assertRaises(ValueError):
                    read_receipt(path)

    def test_cli_reports_limits_and_rejects_without_echo(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'receipt.json'
            path.write_text(json.dumps(self.receipt), encoding='utf-8')
            with patch('sys.argv', ['verify', str(path)]), contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(main(), 0)
            self.assertIn('not independently checked', out.getvalue())
            self.assertIn('no proof of actual compilation', out.getvalue())
            path.write_text(json.dumps(dict(self.receipt, fqbn='unexpected-private-value')), encoding='utf-8')
            with patch('sys.argv', ['verify', str(path)]), contextlib.redirect_stderr(io.StringIO()) as err:
                self.assertEqual(main(), 1)
            self.assertNotIn('unexpected-private-value', err.getvalue())


if __name__ == '__main__':
    unittest.main()
