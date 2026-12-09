"""Optional real Mbed TLS 3.6 host primitive oracle, public inputs only.
Uses documented C one-shot APIs and an opaque library-owned md descriptor;
optionally invokes the installed library's own GCM self-test. Never guesses
GCM context layout, provides firmware proof or loads user data.
Use only an independently trusted installed library, not a downloaded DLL.
"""
import argparse
import ctypes as ct
import hashlib
from pathlib import Path
import zlib
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from check_sealed_workspace_oracle import KEY, VAULT, INFO, derive


def check_gcm_self_test(lib):
    """Use only the documented int mbedtls_gcm_self_test(int verbose) API.

    The library owns its context and public vectors. Missing support or a
    nonzero result is a failed requested observation, not a fallback.
    This is not a test of Meshable's GCM provider or of the target ABI.
    """
    try:
        test = lib.mbedtls_gcm_self_test
    except AttributeError as exc:
        raise ValueError('Requested real Mbed TLS GCM self-test unavailable') from exc
    test.argtypes = [ct.c_int]
    test.restype = ct.c_int
    result = test(1)
    if result != 0:
        raise ValueError(f'Real Mbed TLS GCM self-test failed: {result}')

def run(path, *, require_gcm=False):
    path = Path(path).resolve(strict=True)
    lib = ct.CDLL(str(path))
    lib.mbedtls_version_get_number.argtypes = []
    lib.mbedtls_version_get_number.restype = ct.c_uint
    number = lib.mbedtls_version_get_number()
    if number >> 24 != 3 or ((number >> 16) & 255) < 6:
        raise ValueError('Reviewed Mbed TLS 3.6+ 3.x runtime required')
    lib.mbedtls_md_info_from_string.argtypes = [ct.c_char_p]
    lib.mbedtls_md_info_from_string.restype = ct.c_void_p
    md = lib.mbedtls_md_info_from_string(b'SHA256')
    if not md:
        raise ValueError('SHA256 descriptor unavailable')
    buf = ct.POINTER(ct.c_ubyte)
    lib.mbedtls_hkdf.argtypes = [ct.c_void_p, buf, ct.c_size_t, buf, ct.c_size_t, buf, ct.c_size_t, buf, ct.c_size_t]
    lib.mbedtls_hkdf.restype = ct.c_int
    lib.mbedtls_sha256.argtypes = [buf, ct.c_size_t, buf, ct.c_int]
    lib.mbedtls_sha256.restype = ct.c_int
    def array(data):
        return (ct.c_ubyte * len(data)).from_buffer_copy(data)
    # This exact deterministic public empty-workspace vector is also in the
    # native compile-only probe. No production entropy or key material.
    plain = bytearray(5087)
    plain[:4] = b'MSW\x01'
    plain[8:12] = (1).to_bytes(4, 'little')
    plain[-4:] = zlib.crc32(plain[:-4]).to_bytes(4, 'little')
    header = b'MSWSEAL\x01' + bytes(4) + (1).to_bytes(4, 'little') + VAULT + bytes([1])*32 + bytes([3])*12
    info = INFO + header[:32]
    output = (ct.c_ubyte * 32)()
    if lib.mbedtls_hkdf(md, array(header[32:64]), 32, array(KEY), len(KEY), array(info), len(info), output, len(output)) != 0 or bytes(output) != derive(header):
        raise ValueError('Real Mbed TLS HKDF public vector mismatch')
    record = header + AESGCM(bytes(output)).encrypt(header[64:76], bytes(plain), header)
    if record[-16:].hex() != '97f2472c9ce1a956885f087780e0adcd':
        raise ValueError('Public reference AES-GCM vector mismatch')
    for data in (b'abc', record, record[:-1]+bytes([record[-1]^1])):
        digest = (ct.c_ubyte * 32)()
        if lib.mbedtls_sha256(array(data), len(data), digest, 0) != 0 or bytes(digest) != hashlib.sha256(data).digest():
            raise ValueError('Real Mbed TLS SHA256 public vector mismatch')
    print(f'Real host Mbed TLS {number>>24}.{(number>>16)&255}.{(number>>8)&255}: HKDF and three SHA256 observations matched; AES-GCM reference via Python, not Mbed TLS GCM or target provider proof.')
    if require_gcm:
        check_gcm_self_test(lib)
        print('Real host library GCM self-test passed; inspect verbose vector output for executed cases. Not Meshable provider integration or target proof.')
    print('Library SHA256:', hashlib.sha256(path.read_bytes()).hexdigest())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', help='Absolute path to reviewed installed libmbedcrypto')
    parser.add_argument('--require-gcm-self-test', action='store_true', help='Also require the actual installed library GCM self-test; no fallback')
    args = parser.parse_args()
    if not Path(args.library).is_absolute():
        parser.error('Use an explicit absolute installed library path')
    run(args.library, require_gcm=args.require_gcm_self_test)
