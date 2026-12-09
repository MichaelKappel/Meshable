"""Cross-check actual C++ host checkpoint bytes with independent Python parsing.
Only the public synthetic integration test executable is accepted as input.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile
from inspect_checkpoint import inspect, SEALED_FILES


def check(executable):
    lines = subprocess.check_output([str(executable.resolve()), '--checkpoint-oracle'], text=True).splitlines()
    record, a, b = map(bytes.fromhex, lines[-3:])
    expected = (b'MSWCP\x01\x00\x00' + bytes([4, 5, 6])+bytes(13) + (2).to_bytes(4, 'little')
                + hashlib.sha256(a).digest()+hashlib.sha256(b).digest())
    if record != expected+hashlib.sha256(expected).digest() or len(a) != 5179 or len(b) != 5179:
        raise ValueError('Actual C++ record differs from Python canonical bytes')
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        cp, md = root/'witness', root/'media'
        cp.mkdir(mode=0o700); md.mkdir(mode=0o700)
        path = cp/'checkpoint.bin'; path.write_bytes(record); path.chmod(0o600)
        (md/SEALED_FILES[0]).write_bytes(a); (md/SEALED_FILES[1]).write_bytes(b)
        if inspect(cp, md) != 'matching-fingerprints':
            raise ValueError('Matching C++ evidence rejected')
        (md/SEALED_FILES[1]).unlink()
        if inspect(cp, md) != 'mismatch':
            raise ValueError('Older media not detected')
    print('Actual C++ checkpoint bytes, Python fingerprint parsing, exact match and stale-media mismatch passed; no authentication or production rollback proof.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    check(parser.parse_args().executable)
