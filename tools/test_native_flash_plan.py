import hashlib
import json
from pathlib import Path
import struct
import tempfile
import unittest
from native_flash_plan import inspect, partition_factory


def fixture(build, config):
    (build/'bootloader').mkdir(); (build/'partition_table').mkdir()
    config.write_text(config.read_text()+'CONFIG_PARTITION_TABLE_OFFSET=0x8000\n')
    img=bytearray(24); img[0]=0xe9; struct.pack_into('<H',img,12,9)
    (build/'bootloader/bootloader.bin').write_bytes(img)
    (build/'meshable_native_probe.bin').write_bytes(img)
    (build/'meshable_native_probe.map').write_text('Synthetic map format fixture, NOT linker evidence\n')
    entries=struct.pack('<HBBII16sI',0x50aa,1,2,0x9000,0x6000,b'nvs',0)+struct.pack('<HBBII16sI',0x50aa,0,0,0x10000,0x180000,b'factory',0)
    table=entries+b'\xeb\xeb'+b'\xff'*14+hashlib.md5(entries).digest()+b'\xff'*32
    (build/'partition_table/partition-table.bin').write_bytes(table)
    obj={'flash_settings':{'flash_mode':'dio','flash_size':'16MB','flash_freq':'80m'}, 'extra_esptool_args':{'chip':'esp32s3','before':'default_reset','after':'hard_reset','stub':True},'write_flash_args':['--flash_mode','dio','--flash_size','16MB','--flash_freq','80m'],'flash_files':{'0x0':'bootloader/bootloader.bin','0x8000':'partition_table/partition-table.bin','0x10000':'meshable_native_probe.bin'}}
    (build/'flasher_args.json').write_text(json.dumps(obj)); return obj

class FlashPlanTests(unittest.TestCase):
    def test_layout_and_tampering(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); b=root/'build'; b.mkdir(); c=root/'sdkconfig'; c.write_text('')
            obj=fixture(b,c); f=b/'flasher_args.json'; plan=inspect(b,c)
            self.assertEqual([p['offset'] for p in plan['parts']],[0,0x8000,0x10000])
            self.assertIn('not approved',plan['classification'])
            for bad in [{'0x0':'../evil.bin','0x8000':'partition_table/partition-table.bin','0x10000':'meshable_native_probe.bin'}, {'0x0':'bootloader/bootloader.bin','0x8000':'partition_table/partition-table.bin','0x9000':'meshable_native_probe.bin'}, {'0x0':'bootloader/bootloader.bin','0x8000':'partition_table/partition-table.bin','0x10001':'meshable_native_probe.bin'}]:
                f.write_text(json.dumps(dict(obj,flash_files=bad)))
                with self.assertRaises(ValueError): inspect(b,c)
            f.write_text(json.dumps(obj)); table=b/'partition_table/partition-table.bin'; data=bytearray(table.read_bytes()); data[80]^=1; table.write_bytes(data)
            with self.assertRaisesRegex(ValueError,'MD5'): inspect(b,c)
    def test_extra_flags_and_overlapping_sectors(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); c=root/'sdkconfig'; c.write_text(''); b=root/'build'; b.mkdir(); obj=fixture(b,c); f=b/'flasher_args.json'
            f.write_text(json.dumps(dict(obj,write_flash_args=obj['write_flash_args']+['--erase-all'])))
            with self.assertRaisesRegex(ValueError,'options'): inspect(b,c)
            f.write_text(json.dumps(obj)); p=b/'bootloader/bootloader.bin'; p.write_bytes(p.read_bytes()+b'\x00'*0x8000)
            with self.assertRaisesRegex(ValueError,'Overlapping'): inspect(b,c)
