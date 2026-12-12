import struct
import tempfile
import unittest
from pathlib import Path
from build_native_idf import check_outputs, inventory

class NativeBuildTests(unittest.TestCase):
    def test_inventory(self):
        files = inventory()
        self.assertIn('firmware/native-idf/sdkconfig.defaults', files)
        self.assertIn('firmware/native-idf/main/main.cpp', files)
        self.assertIn('firmware/core/src/messaging.cpp', files)
        from build_native_idf import ROOT, digest
        self.assertEqual(files['tools/public_native_summary.py'], digest(ROOT/'tools/public_native_summary.py'))

    def test_missing_crypto_config_fails_closed(self):
        from test_native_repeat import synthetic
        with tempfile.TemporaryDirectory() as temp:
            p=Path(temp)/'receipt';synthetic(p);config=p/'sdkconfig';original=config.read_text()
            for flag in ('AES','GCM','HKDF'):
                entry='CONFIG_MBEDTLS_'+flag+'_C=y'
                for replacement in ('# '+entry[:-2]+' is not set',entry+'\n'+entry):
                    config.write_text(original.replace(entry,replacement))
                    with self.subTest(flag=flag,replacement=replacement),self.assertRaisesRegex(ValueError,'configuration'):
                        check_outputs(p/'build',config)
            config.write_text(original);self.assertEqual(len(check_outputs(p/'build',config)),7)

    def test_wrong_target_or_architecture(self):
        with tempfile.TemporaryDirectory() as temp:
            p = Path(temp); config = p/'sdkconfig'
            config.write_text('CONFIG_IDF_TARGET="esp32s3"\nCONFIG_SPIRAM=y\nCONFIG_SPIRAM_MODE_QUAD=y\nCONFIG_ESPTOOLPY_FLASHSIZE_16MB=y\nCONFIG_APP_REPRODUCIBLE_BUILD=y\nCONFIG_FATFS_LFN_HEAP=y\nCONFIG_FATFS_MAX_LFN=64\nCONFIG_FATFS_VOLUME_COUNT=1\nCONFIG_MBEDTLS_AES_C=y\nCONFIG_MBEDTLS_GCM_C=y\nCONFIG_MBEDTLS_HKDF_C=y\n')
            image = bytearray(24); image[0] = 0xe9; struct.pack_into('<H', image, 12, 9)
            (p/'meshable_native_probe.bin').write_bytes(image)
            elf = bytearray(52); elf[:6] = b'\x7fELF\x01\x01'; struct.pack_into('<H', elf, 18, 94)
            (p/'meshable_native_probe.elf').write_bytes(elf)
            from test_native_flash_plan import fixture
            fixture(p,config)
            self.assertEqual(len(check_outputs(p,config)),7) # synthetic receipt-format fixture, never evidence
            elf[18] = 0; (p/'meshable_native_probe.elf').write_bytes(elf)
            with self.assertRaisesRegex(ValueError,'Xtensa'):
                check_outputs(p,config)
            config.write_text('CONFIG_IDF_TARGET="esp32"\n')
            with self.assertRaisesRegex(ValueError,'configuration'):
                check_outputs(p,config)
