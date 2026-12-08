"""Local public deterministic outgoing legacy PKI fixture oracle, not upstream captures."""
from pathlib import Path
import hashlib
import sys
from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey
from cryptography.hazmat.primitives.ciphers.aead import AESCCM
from check_pki_fixture_oracle import LOCAL, PEER, le, text

TARGET = Path(__file__).resolve().parents[1] / 'firmware/tests/mt_direct_vectors.hpp'

def generate():
    a = X25519PrivateKey.from_private_bytes(bytes(range(1, 33)))
    b = X25519PrivateKey.from_private_bytes(bytes(range(33, 65)))
    ccm = AESCCM(hashlib.sha256(a.exchange(b.public_key())).digest(), tag_length=8)
    def frame(sender, destination, ident, data, flags):
        extra = le(0x01020304)
        nonce = le(ident) + extra + le(sender) + b'\0'
        ciphertext = ccm.encrypt(nonce, data, None)
        assert ccm.decrypt(nonce, ciphertext, None) == data
        return (le(destination) + le(sender) + le(ident) + bytes([flags, 0, 0, 0]) + ciphertext + extra).hex()
    lines = ['#pragma once', '// Public deterministic local oracle; not captured RF or real credentials.', 'namespace direct_vectors {']
    for n in (1, 127, 128, 160):
        lines.append(f'inline constexpr char text_{n}[]="{frame(LOCAL, PEER, 0x01020304, text(b"X"*n), 11)}";')
    for label, ident, req, reason in [('early', 20, 0x01020304, 0), ('wrong', 21, 0x01020305, 0), ('match', 22, 0x01020304, 3), ('late', 23, 0x01020306, 0)]:
        data = bytes([8, 5, 18, 2, 24, reason, 53]) + le(req)
        lines.append(f'inline constexpr char {label}[]="{frame(PEER, LOCAL, ident, data, 3)}";')
    return '\n'.join(lines + ['}', ''])

if __name__ == '__main__':
    expected = generate()
    if sys.argv[1:] == ['--generate']:
        TARGET.write_text(expected)
    elif sys.argv[1:] or TARGET.read_text() != expected:
        raise SystemExit('Direct public fixture oracle mismatch')
    print('8 local direct/routing fixture vectors checked/generated; not upstream captures')
