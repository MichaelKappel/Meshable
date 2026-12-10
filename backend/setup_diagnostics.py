"""Owner-only CLI. Never prints or serves the generated access URL."""
import argparse
from app.interfaces.diagnostics import provision


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', help='absolute path to meshable-diagnostics inside the deployed application root; HTTP protection probe required')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--rotate', action='store_true', help='invalidate an existing valid state and issue a fresh URL')
    group.add_argument('--refresh-expired', action='store_true', help='issue only if absent or expired; suitable for owner cron')
    args = parser.parse_args()
    try:
        changed = provision(args.directory, rotate=args.rotate, refresh_expired=args.refresh_expired)
    except (OSError, ValueError, UnicodeError, OverflowError):
        parser.exit(1, 'Diagnostics provisioning failed; privately inspect directory, permissions, state and clock.\n')
    print('Private admin-access.private updated.' if changed else 'Existing unexpired URL retained.')


if __name__ == '__main__':
    main()
