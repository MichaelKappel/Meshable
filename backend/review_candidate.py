"""Prepare a private compile-only review using an independently held Ed25519 key.
No release, flash, network, or key generation occurs here.
"""
import argparse
from pathlib import Path
if __name__ == "__main__":
    from hashlib import sha256 as _source_sha256
    from pathlib import Path as _SourcePath
    _source_root = _SourcePath(__file__).resolve().parent
    _source_bootstrap = _source_root / 'source_bootstrap.py'
    if _source_bootstrap.is_symlink():
        raise RuntimeError('Invalid Meshable source bootstrap')
    _source_raw = _source_bootstrap.read_bytes()
    _source_namespace = {'__name__': '_meshable_source_bootstrap'}
    exec(compile(_source_raw, str(_source_bootstrap), 'exec', dont_inherit=True), _source_namespace)
    _source_namespace['install'](_source_root, _source_sha256(_source_raw).hexdigest())
from app.domain.candidate_review import (bounded_file, inspect_bundle, payload, canonical,
                                          verify_review, MAX_BUNDLE, MAX_REVIEW)


def write_new(path, data):
    import os
    with os.fdopen(os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),'wb') as stream:
        stream.write(data)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    subs=parser.add_subparsers(dest='action',required=True)
    prep=subs.add_parser('prepare'); prep.add_argument('bundle',type=Path); prep.add_argument('payload',type=Path)
    seal=subs.add_parser('seal'); seal.add_argument('bundle',type=Path); seal.add_argument('signature',type=Path); seal.add_argument('public_key',type=Path); seal.add_argument('review',type=Path)
    check=subs.add_parser('verify'); check.add_argument('bundle',type=Path); check.add_argument('review',type=Path); check.add_argument('public_key',type=Path)
    args=parser.parse_args()
    details=inspect_bundle(bounded_file(args.bundle,MAX_BUNDLE))
    if args.action=='prepare':
        write_new(args.payload,canonical(payload(details)))
        print('Prepared exact compile-only review payload. Inspect before signing; not a release.')
    elif args.action=='seal':
        envelope=canonical({'payload':payload(details),'signature':bounded_file(args.signature,64).hex()})
        verify_review(envelope,details,args.public_key)
        write_new(args.review,envelope)
        print('Verified detached compile-only review. Not approval for flashing.')
    else:
        print('Review key SHA-256:',verify_review(bounded_file(args.review,MAX_REVIEW),details,args.public_key))
        print('Compile-only; not approved for flashing.')


if __name__=='__main__':
    main()
