import hashlib
import unittest
import tempfile
from pathlib import Path
from verify_handoff import heading_slugs, verify_report_source, verify, verify_current_versions, verify_execution_logs, verify_version_transition


class HandoffTests(unittest.TestCase):
    def test_report_prefix_integrity(self):
        body = b'# Report\r\nOriginal figure and text\n'
        data = (body + b'\n\n## Repository intake metadata\n\n'
                + b'original_bytes: ' + str(len(body)).encode() + b'\n'
                + b'original_sha256: ' + hashlib.sha256(body).hexdigest().encode() + b'\n')
        verify_report_source(data)
        with self.assertRaisesRegex(ValueError, 'body changed'):
            verify_report_source(data.replace(b'Original', b'Modified'))
        with self.assertRaisesRegex(ValueError, 'length changed'):
            verify_report_source(data.replace(b'figure', b'figures'))
        with self.assertRaisesRegex(ValueError, 'metadata'):
            verify_report_source(body)

    def test_heading_whitespace_and_emphasis(self):
        self.assertEqual(heading_slugs('# Report  \n## **Hardware Architecture**\n'),
                         {'report', 'hardware-architecture'})

    def test_stale_current_version_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root/'.uai').mkdir()
            (root/'backend/app/interfaces').mkdir(parents=True)
            (root/'backend/app/interfaces/http.py').write_text('SOURCE_VERSION = "0.1.21"\nPREVIEW_VERSION = SOURCE_VERSION\n')
            (root/'CMakeLists.txt').write_text('project(Meshable VERSION 0.1.21 LANGUAGES CXX)')
            (root/'.uai/identity.uai').write_text('Source 0.1.20; portal 0.1.21')
            with self.assertRaisesRegex(ValueError,'Stale active version in identity'):
                verify_current_versions(root)

    def test_website_version_mismatch_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root/'backend/app/interfaces').mkdir(parents=True)
            (root/'CMakeLists.txt').write_text('project(Meshable VERSION 0.1.92 LANGUAGES CXX)')
            http = root/'backend/app/interfaces/http.py'
            for body in ('SOURCE_VERSION = "0.1.12"\nPREVIEW_VERSION = SOURCE_VERSION\n',
                         'SOURCE_VERSION = "0.1.92"\nPREVIEW_VERSION = "0.1.12"\n'):
                http.write_text(body)
                with self.assertRaisesRegex(ValueError, 'Website and firmware version mismatch'):
                    verify_current_versions(root)

    def test_version_transition(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root/'.uai').mkdir()
            prior = root/'docs/long-term-memory/research/v059-recursive-prompt.txt'
            prior.parent.mkdir(parents=True)
            prior.write_text('Continue Meshable OS source/diagnostic 0.1.59 and website preview.\n')
            prompt = root/'.uai/next-recursive-prompt.uai'
            prompt.write_text(f'version_predecessor: {prior.relative_to(root)}\n')
            verify_version_transition(root, '0.1.60')
            for version in ('0.1.59', '0.1.58'):
                with self.assertRaisesRegex(ValueError, 'must advance'):
                    verify_version_transition(root, version)
            prompt.write_text('version_predecessor: .uai/next-recursive-prompt.uai\n')
            with self.assertRaisesRegex(ValueError, 'Unsafe or missing'):
                verify_version_transition(root, '0.1.60')
            prompt.write_text('No predecessor\n')
            with self.assertRaisesRegex(ValueError, 'Missing or duplicate'):
                verify_version_transition(root, '0.1.60')

    def test_execution_log_integrity(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp); base=root/'docs/long-term-memory/reports/evidence'
            log=base/'v0.1.30/REGRESSION-LOG.txt';log.parent.mkdir(parents=True)
            body=b'original execution\n';log.write_bytes(body)
            row=f'| 0.1.30 | [REGRESSION-LOG.txt](v0.1.30/REGRESSION-LOG.txt) | {hashlib.sha256(body).hexdigest()} | local |\n'
            manifest=base/'README.md';manifest.write_text(row)
            self.assertEqual(verify_execution_logs(root),1)
            log.write_bytes(b'modified')
            with self.assertRaisesRegex(ValueError,'digest mismatch'):verify_execution_logs(root)
            log.write_bytes(body);manifest.write_text(row+row)
            with self.assertRaisesRegex(ValueError,'duplicate'):verify_execution_logs(root)
            manifest.write_text(row);(base/'unexpected.txt').write_text('unlisted')
            with self.assertRaisesRegex(ValueError,'Incomplete'):verify_execution_logs(root)

    def test_repository_handoff(self):
        verify()

    def test_private_original_visibility_modes(self):
        from verify_handoff import PRIVATE_ORIGINAL, verify_private_original
        from unittest.mock import patch
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp); path = root/PRIVATE_ORIGINAL
            path.parent.mkdir(parents=True)
            verify_private_original(root)
            with self.assertRaisesRegex(ValueError, 'missing or changed'):
                verify_private_original(root, archival=True)
            body = b'synthetic archival source'
            path.write_bytes(body)
            with self.assertRaisesRegex(ValueError, 'must be absent'):
                verify_private_original(root)
            with patch('verify_handoff.PRIVATE_ORIGINAL_SHA256', hashlib.sha256(body).hexdigest()):
                verify_private_original(root, archival=True)
                path.write_bytes(body+b'changed')
                with self.assertRaisesRegex(ValueError, 'missing or changed'):
                    verify_private_original(root, archival=True)
