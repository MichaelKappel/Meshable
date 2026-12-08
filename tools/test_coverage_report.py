import json
import tempfile
import unittest
from pathlib import Path
from subprocess import CompletedProcess
from unittest.mock import patch
import coverage_report as report

class CoverageReportTests(unittest.TestCase):
    def test_merge_headers_and_exclude_test_code(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); build=root/'build'; build.mkdir()
            for name in ('a.gcno','b.gcno'):(build/name).touch()
            def output(count):
                return CompletedProcess([],0,json.dumps({'current_working_directory':td,'files':[
                    {'file':'firmware/core/a.hpp','lines':[{'line_number':1,'count':count},{'line_number':2,'count':0}]},
                    {'file':'firmware/tests/fake.cpp','lines':[{'line_number':1,'count':9}]}]}),'')
            with patch.object(report,'ROOT',root),patch.object(report.subprocess,'run',side_effect=[output(0),output(1)]):
                self.assertEqual(report.collect(build),{'firmware/core/a.hpp':{1:True,2:False}})
    def test_simulator_metric_does_not_mix_firmware_or_test_lines(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); (root/'a.gcno').touch()
            result=CompletedProcess([],0,json.dumps({'current_working_directory':td,'files':[
                {'file':'simulator/pki_replay_file.hpp','lines':[{'line_number':1,'count':1},{'line_number':2,'count':0}]},
                {'file':'firmware/core/a.hpp','lines':[{'line_number':1,'count':1}]},
                {'file':'firmware/tests/test_replay.cpp','lines':[{'line_number':1,'count':9}]}]}),'')
            with patch.object(report,'ROOT',root),patch.object(report.subprocess,'run',return_value=result):
                self.assertEqual(report.collect(root,('simulator/',)),{'simulator/pki_replay_file.hpp':{1:True,2:False}})
    def test_empty_notes_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            with self.assertRaisesRegex(ValueError,'No GCC coverage notes'):
                report.collect(Path(td))
