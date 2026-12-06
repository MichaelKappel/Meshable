"""Local public MeshCore group fixture oracle. Not captured firmware traffic or production security.
Uses Python cryptography AES API (possibly same underlying OpenSSL provider).
"""
import hashlib
import hmac
import re
import struct
from pathlib import Path
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
ROOT=Path(__file__).resolve().parents[1]
KEY=bytes(range(160,176)) # public project fixture; not actual default channel

def frame(timestamp,text):
    plain=struct.pack('<IB',timestamp,0)+text.encode('ascii')
    plain+=bytes((-len(plain))%16)
    encryptor=Cipher(algorithms.AES(KEY),modes.ECB()).encryptor()
    ct=encryptor.update(plain)+encryptor.finalize()
    return bytes([0x15,0,hashlib.sha256(KEY).digest()[0]])+hmac.digest(KEY+bytes(16),ct,'sha256')[:2]+ct

def main():
    expected=re.search(r'mc_group_vector\[\]="([0-9a-f]+)"',(ROOT/'firmware/tests/mc_group_vector.hpp').read_text()).group(1)
    if frame(0x12345678,'Fixture: hello').hex()!=expected:
        raise ValueError('Public group fixture mismatch')
    for n in range(1,158):
        text='F: '+'x'*n;raw=frame(n,text);ct=raw[5:]
        decryptor=Cipher(algorithms.AES(KEY),modes.ECB()).decryptor();plain=decryptor.update(ct)+decryptor.finalize()
        if hmac.digest(KEY+bytes(16),ct,'sha256')[:2]!=raw[3:5] or plain.rstrip(b'\0')!=struct.pack('<IB',n,0)+text.encode('ascii'):
            raise ValueError('Public group oracle failed')
    print('Public group fixed C++ vector and 157 local boundary vectors passed; local API, not upstream capture.')

if __name__=='__main__':main()
