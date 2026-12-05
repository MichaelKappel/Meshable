"""Verify native compile receipt consistency against this exact private source.
This does not authenticate a builder, prove compilation happened, or authorize boot.
"""
import argparse
import json
from pathlib import Path
import sys
from build_native_idf import SDK_COMMIT, SDK_VERSION, check_outputs, digest, inventory


def unique_object(pairs):
    obj = {}
    for k, v in pairs:
        if k in obj:
            raise ValueError('Duplicate JSON field: '+k)
        obj[k] = v
    return obj


def verify_receipt(directory):
    base = Path(directory).resolve()
    def regular(rel):
        p = base/rel
        if p.is_symlink() or p.resolve() != p or not p.is_file():
            raise ValueError('Missing or unsafe native evidence: '+rel)
        return p
    receipt = regular('native-receipt.json')
    if receipt.stat().st_size > 2*1024*1024:
        raise ValueError('Oversized native receipt')
    obj = json.loads(receipt.read_text(), object_pairs_hook=unique_object)
    keys = {'schema', 'classification', 'sdk_version', 'sdk_commit', 'sdk_submodules', 'target', 'sources', 'artifacts', 'build_log_sha256'}
    if not isinstance(obj, dict) or set(obj) != keys or type(obj['schema']) is not int or obj['schema'] != 1:
        raise ValueError('Unexpected native receipt schema')
    if (obj['classification'],obj['sdk_version'],obj['sdk_commit'],obj['target']) != ('compile-only; no physical approval', SDK_VERSION, SDK_COMMIT, 'esp32s3'):
        raise ValueError('Native receipt target, SDK or classification mismatch')
    subs = obj['sdk_submodules']
    if not isinstance(subs,str) or not subs.strip() or any(not line.startswith(' ') for line in subs.splitlines()):
        raise ValueError('Missing or inconsistent SDK submodule status')
    if obj['sources'] != inventory():
        raise ValueError('Native receipt source inventory mismatch')
    for rel in ('sdkconfig','build/meshable_native_probe.bin','build/meshable_native_probe.elf','build.log'):
        regular(rel)
    if obj['artifacts'] != check_outputs(base/'build',base/'sdkconfig'):
        raise ValueError('Native artifact hash, size or configuration mismatch')
    if obj['build_log_sha256'] != digest(base/'build.log'):
        raise ValueError('Native build log hash mismatch')
    return obj


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    args=parser.parse_args()
    try:
        verify_receipt(args.directory)
        print('Native receipt consistency verified; no builder authentication or physical approval.')
        return 0
    except (OSError, ValueError, TypeError, KeyError, AttributeError) as exc:
        print('Native receipt rejected:',exc,file=sys.stderr)
        return 1

if __name__ == '__main__':
    sys.exit(main())
