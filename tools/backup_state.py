"""Offline copy/verify/restore of Meshable state records (not firmware or card image).
Stop the simulator/device writer first. Use trusted private directories; no concurrent writers.
On Linux a nonblocking advisory directory lock additionally excludes cooperating simulators and copy tools.
Copies exact bytes, including corrupt records; the app decides schema validity. No secrets
should be in these files, but messages/contacts and archive exports are sensitive plaintext. No network access. Restoring an older public fixture ledger can permit replay or outgoing ID reuse; no anti-rollback claim.
"""
import argparse
from contextlib import contextmanager
import os
import hashlib
import json
from pathlib import Path
import stat
import sys

FILES = ('meshable-prefs-a.bin', 'meshable-prefs-b.bin',
         'meshable-workspace-a.bin', 'meshable-workspace-b.bin', 'meshable-pki-replay.bin', 'meshable-vault-a.bin', 'meshable-vault-b.bin') + tuple(f'meshable-archive-{i}.bin' for i in range(8)) + ('meshable-pki-outgoing.bin',)
# Separate research-only encrypted workspace domain. Never copy keys or silently
# omit this pair from a legacy backup. Mixed recognized domains are rejected.
SEALED_FILES = ('meshable-sealed-workspace-a.bin', 'meshable-sealed-workspace-b.bin')
MANIFEST = 'meshable-state-manifest.json'
MAX_BYTES = 65536  # bounded forensic copy; schema compatibility checked by firmware, not here


def directory(path):
    if path.is_symlink() or not path.is_dir():
        raise ValueError('Use an existing private directory, not a symlink')
    return path.resolve()


@contextmanager
def directory_claim(path):
    # Match Linux simulator's lifetime advisory directory lock. On other hosts
    # stopped writers remain a documented prerequisite, not verified exclusivity.
    if not sys.platform.startswith('linux'):
        yield
        return
    import fcntl
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as exc:
            raise ValueError('State directory busy; stop the simulator and retry') from exc
        initial = os.fstat(fd)
        current = path.lstat()
        if (initial.st_dev, initial.st_ino) != (current.st_dev, current.st_ino):
            raise ValueError('State directory changed')
        yield
        current = path.lstat()
        if (initial.st_dev, initial.st_ino) != (current.st_dev, current.st_ino):
            raise ValueError('State directory changed during operation')
    finally:
        os.close(fd)


def read_regular(path, limit=MAX_BYTES):
    info = path.lstat()
    if not stat.S_ISREG(info.st_mode) or info.st_nlink != 1 or info.st_size > limit:
        raise ValueError('Nonregular or oversized state file: ' + path.name)
    flags = os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0)
    with os.fdopen(os.open(path, flags), 'rb') as f:
        current = os.fstat(f.fileno())
        if (current.st_dev, current.st_ino) != (info.st_dev, info.st_ino) or not stat.S_ISREG(current.st_mode) or current.st_nlink != 1:
            raise ValueError('State file changed or linked: ' + path.name)
        data = f.read(limit + 1)
    if len(data) != info.st_size or len(data) > limit:
        raise ValueError('File changed or oversized: ' + path.name)
    return data


def collect(source):
    result = {}
    for name in FILES + SEALED_FILES:
        try:
            result[name] = read_regular(source / name)
        except FileNotFoundError:
            continue
    if set(result) & set(SEALED_FILES) and set(result) & set(FILES):
        raise ValueError('Mixed legacy and sealed workspace domains; no automatic migration')
    if not result:
        raise ValueError('No recognized Meshable state records')
    return result


def descriptors(records):
    return {name: {'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()}
            for name, data in records.items()}


def empty_destination(source, destination):
    if source == destination or any(destination.iterdir()):
        raise ValueError('Destination must be a distinct empty private directory')


def write_new(destination, name, data):
    # Exclusive create. No overwrite, no cleanup/delete on failure.
    with os.fdopen(os.open(destination / name, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), 'wb') as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())


def backup(source, destination):
    source, destination = directory(source), directory(destination)
    if source == destination:
        raise ValueError('Source and destination must differ')
    with directory_claim(source), directory_claim(destination):
        return _backup_claimed(source, destination)


def _backup_claimed(source, destination):
    empty_destination(source, destination)
    data = collect(source)
    if collect(source) != data:
        raise ValueError('Source changed during snapshot; stop all writers')
    for name, body in data.items():
        write_new(destination, name, body)
    if collect(destination) != data or collect(source) != data:
        raise ValueError('Snapshot changed or copy failed; no manifest committed')
    manifest = {'schema': 1, 'kind': 'meshable-state-copy', 'files': descriptors(data)}
    write_new(destination, MANIFEST, (json.dumps(manifest, sort_keys=True, indent=2)+'\n').encode())
    return len(data)


def verify(source):
    source = directory(source)
    with directory_claim(source):
        return _verify_claimed(source)


def _verify_claimed(source):
    manifest = json.loads(read_regular(source / MANIFEST, 8192))
    if not isinstance(manifest, dict) or set(manifest) != {'schema', 'kind', 'files'} or type(manifest['schema']) is not int or manifest['schema'] != 1 or manifest['kind'] != 'meshable-state-copy' or not isinstance(manifest['files'], dict):
        raise ValueError('Unrecognized backup manifest')
    if not manifest['files'] or not set(manifest['files']) <= set(FILES + SEALED_FILES):
        raise ValueError('Invalid manifest paths')
    data = collect(source)
    if set(p.name for p in source.iterdir()) != set(data) | {MANIFEST}:
        raise ValueError('Unexpected backup entries')
    for name, item in manifest['files'].items():
        if not isinstance(item, dict) or set(item) != {'bytes', 'sha256'} or type(item['bytes']) is not int:
            raise ValueError('Invalid manifest descriptor')
    if descriptors(data) != manifest['files']:
        raise ValueError('Backup integrity mismatch')
    return data


def restore(source, destination):
    source, destination = directory(source), directory(destination)
    if source == destination:
        raise ValueError('Source and destination must differ')
    with directory_claim(source), directory_claim(destination):
        return _restore_claimed(source, destination)


def _restore_claimed(source, destination):
    empty_destination(source, destination)
    data = _verify_claimed(source)
    for name, body in data.items():
        write_new(destination, name, body)
    if collect(destination) != data:
        raise ValueError('Restore readback mismatch')
    return len(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='action', required=True)
    for action in ('backup', 'verify', 'restore'):
        p = sub.add_parser(action)
        p.add_argument('source', type=Path)
        if action != 'verify':
            p.add_argument('destination', type=Path)
    args = parser.parse_args()
    try:
        count = len(verify(args.source)) if args.action == 'verify' else (backup if args.action == 'backup' else restore)(args.source, args.destination)
        print(f'{args.action}: {count} record files verified; byte integrity only, no schema, RF or durability approval.')
        print('Sealed workspace candidate copies contain ciphertext only; retain keys and identity separately. Byte-copy verification is not authentication or anti-rollback.')
        print('Public fixture replay records are copied exactly if present; old snapshots can permit replay/outgoing ID reuse or roll back the public profile vault; not anti-rollback protection.')
        return 0
    except (OSError, ValueError) as exc:
        print(f'Failed: {exc}. Any partial copy is not a verified backup.', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
