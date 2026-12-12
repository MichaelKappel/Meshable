"""Owner-only CLI. Never prints or serves the generated access URL."""
import argparse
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
from app import create_app
from app.interfaces.diagnostics import provision


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', help='absolute path to meshable-diagnostics inside the deployed application root; HTTP protection probe required')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--rotate', action='store_true', help='invalidate an existing valid state and issue a fresh URL')
    group.add_argument('--refresh-expired', action='store_true', help='issue only if absent or expired; suitable for owner cron')
    args = parser.parse_args()
    try:
        app = create_app()
        changed = provision(args.directory, rotate=args.rotate, refresh_expired=args.refresh_expired, accepted=app.diagnostics_accepted)
    except (OSError, ValueError, UnicodeError, OverflowError):
        parser.exit(1, 'Diagnostics provisioning failed; privately inspect directory, permissions, state and clock.\n')
    print('Private admin-access.private updated.' if changed else 'Existing unexpired URL retained.')


if __name__ == '__main__':
    main()
