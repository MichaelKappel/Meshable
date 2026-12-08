"""Synthetic format checks, never target compilation or workflow execution evidence."""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from build_native_idf import ROOT, MAP, SDK_COMMIT
from test_native_repeat import synthetic, write
from public_native_summary import summarize, main


class PublicNativeSummaryTests(unittest.TestCase):
    def test_allowlist_and_optional_differences(self):
        with tempfile.TemporaryDirectory() as td:
            a,b = (Path(td)/x for x in ('first','second'))
            x,y = synthetic(a),synthetic(b)
            for p, obj in ((a,x),(b,y)):
                obj['tools']['cc']['version'] = 'synthetic private path /not-for-publication'
                write(p,obj)
            s=summarize(a,b)
            self.assertEqual(s['sdk_commit'], SDK_COMMIT)
            self.assertIn('CMakeLists.txt', x['sources'])
            self.assertTrue(s['map_identical'])
            encoded=json.dumps(s)
            for forbidden in (td, 'not-for-publication', 'sdk_submodules', 'build_log_sha256', '"tools"', '"sources"'):
                self.assertNotIn(forbidden, encoded)
            from build_native_idf import check_outputs
            (b/'build'/MAP).write_text('different map')
            y['artifacts']=check_outputs(b/'build',b/'sdkconfig');write(b,y)
            self.assertFalse(summarize(a,b)['map_identical'])

    def test_rejects_changed_build_and_same_directory(self):
        with tempfile.TemporaryDirectory() as td:
            a,b = (Path(td)/x for x in ('first','second'))
            synthetic(a);synthetic(b)
            with self.assertRaises(ValueError): summarize(a,a)
            (b/'build'/MAP).write_text('tampered')
            with self.assertRaises(ValueError): summarize(a,b)
            out,err=io.StringIO(),io.StringIO()
            with patch('sys.argv',['summary',str(a),str(b)]), contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                self.assertEqual(main(),1)
            self.assertEqual(out.getvalue(),'')
            self.assertNotIn(td,err.getvalue())

    def test_manual_only_root_recipe(self):
        text=(ROOT/'tools/public-native-workflow.txt').read_text()
        self.assertIn('on:\n  workflow_dispatch:',text)
        self.assertNotIn('\n  push:',text)
        self.assertNotIn('\n  pull_request:',text)
        self.assertIn('inputs.approved == true',text)
        self.assertIn('working-directory: Meshable',text)
        self.assertIn(SDK_COMMIT,text)
        self.assertIn('persist-credentials: false',text)
        self.assertNotIn('uses: actions/upload-artifact',text)
        self.assertNotIn('secrets.',text)
        self.assertEqual(text.count('tools/build_native_idf.py --evidence-dir'),2)
        self.assertIn('tools/public_native_summary.py',text)

    def test_single_root_workflow(self):
        text=(ROOT/'.github/workflows/meshable-native-compile.yml').read_text()
        self.assertIn('working-directory: .',text)
        self.assertIn('inputs.approved == true',text)
        self.assertIn('tools/package.py --check-public-root',text)
        self.assertIn(SDK_COMMIT,text)
        self.assertNotIn('uses: actions/upload-artifact',text)
        self.assertNotIn('\n  push:',text)
        self.assertNotIn('\n  pull_request:',text)
