"""Synthetic cross-API envelope and backup oracle; not independent primitive or production proof.
No secret keys or user data. All files are disposable and use public test vectors.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from backup_state import backup, restore, verify, SEALED_FILES

KEY = bytes((1, 2, 3)) + bytes(29)
VAULT = bytes((4, 5, 6)) + bytes(13)
INFO = b'Meshable sealed workspace v1'
HEADER = 76


def derive(header):
    return HKDF(algorithm=hashes.SHA256(), length=32, salt=header[32:64],
                info=INFO + header[:32]).derive(KEY)


def run(executable):
    lines = subprocess.check_output([str(executable), '--oracle'], text=True, timeout=20).splitlines()
    if len(lines) != 6:
        raise ValueError('unexpected public oracle output')
    records = []
    for slot in range(2):
        plain, wire, digest = map(bytes.fromhex, lines[3*slot:3*slot+3])
        if hashlib.sha256(wire).digest() != digest:
            raise ValueError("C++ ciphertext fingerprint mismatch")
        header = wire[:HEADER]
        expected = b'MSWSEAL\x01' + bytes((slot, 0, 0, 0)) + (slot+1).to_bytes(4, 'little') + VAULT
        if header[:32] != expected or len(wire) != HEADER + len(plain) + 16:
            raise ValueError('unexpected header or length')
        if AESGCM(derive(header)).decrypt(header[64:76], wire[HEADER:], header) != plain:
            raise ValueError('C++ envelope failed independent API')
        # Deliberately public deterministic salt/nonce for this one oracle vector only.
        header = expected + bytes((slot+1,))*32 + bytes((slot+3,))*12
        records.append(header + AESGCM(derive(header)).encrypt(header[64:76], plain, header))
    with tempfile.TemporaryDirectory(prefix='meshable-sealed-oracle-') as temp:
        root = Path(temp)
        source, copy, target = [root / name for name in ('source', 'copy', 'target')]
        for directory in (source, copy, target): directory.mkdir(mode=0o700)
        for name, record in zip(SEALED_FILES, records):
            (source/name).write_bytes(record)
        if backup(source, copy) != 2 or set(verify(copy)) != set(SEALED_FILES) or restore(copy, target) != 2:
            raise ValueError('ciphertext backup round-trip failed')
        restored = [(target/name).read_bytes() for name in SEALED_FILES]
        if restored != records:
            raise ValueError('ciphertext backup changed bytes')
        subprocess.run([str(executable), '--check-oracle'], input=''.join(x.hex()+'\n' for x in restored), text=True, timeout=20, check=True)
    print('Cross-API HKDF/AES-GCM and SHA-256 fingerprints and actual ciphertext backup/restore passed; underlying crypto provider may be shared.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    run(parser.parse_args().executable.resolve())
