"""Control-flow tests only; use the real-library CLI for primitive evidence."""
import ctypes as ct
import unittest
from types import SimpleNamespace
from unittest.mock import Mock
from check_mbedcrypto_host_primitives import check_gcm_self_test


class GcmSelfTestContract(unittest.TestCase):
    def test_real_call_contract(self):
        entry = Mock(return_value=0)
        check_gcm_self_test(SimpleNamespace(mbedtls_gcm_self_test=entry))
        self.assertEqual(entry.argtypes, [ct.c_int])
        self.assertIs(entry.restype, ct.c_int)
        entry.assert_called_once_with(1)

    def test_nonzero_is_failure(self):
        for value in (1, -1, -20):
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, 'self-test failed'):
                check_gcm_self_test(SimpleNamespace(mbedtls_gcm_self_test=Mock(return_value=value)))

    def test_missing_symbol_is_failure(self):
        with self.assertRaisesRegex(ValueError, 'unavailable'):
            check_gcm_self_test(SimpleNamespace())
