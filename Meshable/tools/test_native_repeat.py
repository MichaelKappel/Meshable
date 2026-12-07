"""Synthetic receipt-format tests; NEVER evidence of native compilation."""
import contextlib
import io
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from build_native_idf import SDK_COMMIT, SDK_VERSION, POLICY, TOOL_NAMES, MAP, check_outputs, digest, inventory, run, build_probe, selected_tools
from verify_native_receipt import verify_receipt, compare_receipts
from prepare_native_candidate import prepare
from test_native_flash_plan import fixture


def synthetic(base):
    base.mkdir(exist_ok=True); b=base/'build';b.mkdir();c=base/'sdkconfig'
    c.write_text('CONFIG_IDF_TARGET="esp32s3"\nCONFIG_SPIRAM=y\nCONFIG_SPIRAM_MODE_QUAD=y\nCONFIG_ESPTOOLPY_FLASHSIZE_16MB=y\nCONFIG_APP_REPRODUCIBLE_BUILD=y\nCONFIG_FATFS_LFN_HEAP=y\nCONFIG_FATFS_MAX_LFN=64\nCONFIG_FATFS_VOLUME_COUNT=1\n')
    fixture(b,c)
    elf=bytearray(52);elf[:6]=b'\x7fELF\x01\x01';struct.pack_into('<H',elf,18,94);(b/'meshable_native_probe.elf').write_bytes(elf)
    log=base/'build.log';log.write_text('Synthetic fixture; NOT compiler evidence\n')
    obj={'schema':2,'classification':'compile-only; no physical approval','sdk_version':SDK_VERSION,'sdk_commit':SDK_COMMIT,
         'sdk_submodules':' '+'0'*40+' synthetic','sdk_tools_sha256':'a'*64,'target':'esp32s3','policy':POLICY,
         'tools':{n:{'sha256':'b'*64,'version':'ESP-IDF v'+SDK_VERSION if n=='idf' else 'synthetic tool'} for n in TOOL_NAMES},
         'sources':inventory(),'artifacts':check_outputs(b,c),'build_log_sha256':digest(log)}
    write(base,obj);return obj


def write(base,obj): (base/'native-receipt.json').write_text(json.dumps(obj))


class NativeRepeatTests(unittest.TestCase):
    def test_repeat_and_staging(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d); a=p/'first';b=p/'second';synthetic(a); obj=synthetic(b)
            result=compare_receipts(a,b);self.assertTrue(result['elf_identical']);self.assertTrue(result['map_identical'])
            (b/'build'/MAP).write_text('Different synthetic map')
            obj['artifacts']=check_outputs(b/'build',b/'sdkconfig');write(b,obj)
            self.assertFalse(compare_receipts(a,b)['map_identical'])
            # A repeat comparison is not a claim that all debug outputs are identical.
            out=p/'out';out.mkdir(mode=0o700);prepare(out,a,b)
            self.assertTrue((out/'meshable-candidate.zip').is_file());self.assertFalse(json.loads((out/'repeat-comparison.json').read_text())['map_identical'])
            for bad in (a,a/'build'):
                with self.assertRaisesRegex(ValueError,'separate'):compare_receipts(a,bad)

    def test_repeat_rejects_changed_inputs_and_outputs(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);a=p/'first';b=p/'second';synthetic(a);obj=synthetic(b)
            write(b,dict(obj,sdk_tools_sha256='c'*64))
            with self.assertRaisesRegex(ValueError,'input mismatch'):compare_receipts(a,b)
            write(b,obj)
            binfile=b/'build/meshable_native_probe.bin';binfile.write_bytes(binfile.read_bytes()+b'x')
            obj['artifacts']=check_outputs(b/'build',b/'sdkconfig');write(b,obj)
            verify_receipt(b)
            out=p/'out';out.mkdir(mode=0o700)
            with self.assertRaisesRegex(ValueError,'output mismatch'):prepare(out,a,b)
            self.assertEqual(list(out.iterdir()),[])

    def test_schema_and_map_tamper(self):
        with tempfile.TemporaryDirectory() as d:
            a=Path(d)/'first';obj=synthetic(a)
            for key,value in [('schema',1),('policy',{}),('tools',{}),('sdk_tools_sha256','bad')]:
                write(a,dict(obj,**{key:value}))
                with self.assertRaises(ValueError):verify_receipt(a)
            write(a,obj); m=a/'build'/MAP;m.write_text('tampered')
            with self.assertRaisesRegex(ValueError,'artifact'):verify_receipt(a)
            m.unlink();m.symlink_to(a/'build.log')
            with self.assertRaisesRegex(ValueError,'unsafe'):verify_receipt(a)

    def test_command_logs_both_streams_on_success_and_failure(self):
        with tempfile.TemporaryDirectory() as d:
            log=Path(d)/'log'
            run([sys.executable,'-c','import sys;print("stdout");print("stderr",file=sys.stderr)'],log=log)
            with self.assertRaises(subprocess.CalledProcessError):run([sys.executable,'-c','import sys;print("bad",file=sys.stderr);sys.exit(7)'],log=log)
            for s in ('COMMAND','stdout','stderr','bad','FAILED'):self.assertIn(s,log.read_text())

    def test_preflight_failure_preserves_log_and_no_receipt(self):
        with tempfile.TemporaryDirectory() as d, patch.dict(os.environ,{},clear=True):
            p=Path(d)
            with self.assertRaisesRegex(ValueError,'not installed'):build_probe(p)
            self.assertIn('BLOCKED OR FAILED',(p/'build.log').read_text());self.assertFalse((p/'native-receipt.json').exists())

    def test_cache_rejects_missing_duplicate_or_relative_tools(self):
        with tempfile.TemporaryDirectory() as d:
            cache=Path(d)/'CMakeCache.txt'
            for value in ('','CMAKE_C_COMPILER:FILEPATH=relative','CMAKE_C_COMPILER:FILEPATH=/a\nCMAKE_C_COMPILER:FILEPATH=/b'):
                cache.write_text(value)
                with self.assertRaisesRegex(ValueError,'Missing or ambiguous'):selected_tools(cache,Path('/missing'),{},None)

    def test_default_prepare_runs_two_separate_builds(self):
        with tempfile.TemporaryDirectory() as d:
            work=Path(d)
            # Only synthetic receipt-format fixtures. No SDK, no target compile.
            with patch('prepare_native_candidate.build_probe',side_effect=synthetic) as build:
                prepare(work)
            self.assertEqual([x.args[0] for x in build.call_args_list],[work/'evidence',work/'repeat-evidence'])
            self.assertTrue((work/'repeat-comparison.json').is_file())
            self.assertTrue((work/'meshable-candidate.zip').is_file())

    def test_conflicting_config_rejected_before_receipt(self):
        with tempfile.TemporaryDirectory() as d:
            a=Path(d)/'first';synthetic(a);c=a/'sdkconfig';original=c.read_text()
            for line in ('CONFIG_SPIRAM_MODE_OCT=y','CONFIG_SPIRAM_MODE_QUAD=n','# CONFIG_SPIRAM is not set','CONFIG_IDF_TARGET="esp32"'):
                c.write_text(original+line+'\n')
                with self.assertRaises(ValueError):check_outputs(a/'build',c)
