"""Prepare a private compile-only review using an independently held Ed25519 key.
No release, flash, network, or key generation occurs here.
"""
import argparse
from pathlib import Path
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
