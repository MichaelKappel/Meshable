"""Compile-only native ESP32-S3 probe on a preinstalled, pinned ESP-IDF SDK.
No installer, device access, flash, monitor, format or deployment commands.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / 'firmware/native-idf'
SDK_COMMIT = '880a203ae603d08a94d06aa01e0d6761958e5e9e'
SDK_VERSION = '5.5.6'


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def run(args, cwd=None):
    return subprocess.run([str(x) for x in args], cwd=cwd, check=True,
                          capture_output=True, text=True, timeout=1200).stdout.rstrip('\n')


def inventory():
    from compile_probe import core_sources, board_sources
    paths = [p for _, p in core_sources()] + list(board_sources())
    paths += [p for p in PROJECT.rglob('*') if p.is_file() and
              (p.suffix in ('.cpp', '.hpp', '.txt') or p.name == 'sdkconfig.defaults')]
    paths += [Path(__file__).resolve(), ROOT / "tools/native_flash_plan.py", ROOT / "backend/app/domain/flash_validation.py", ROOT / "tools/prepare_native_candidate.py", ROOT / "backend/app/domain/candidate_review.py"]
    return {p.relative_to(ROOT).as_posix(): digest(p) for p in sorted(set(paths))}


def check_outputs(build, config):
    text = config.read_text()
    for flag in ('CONFIG_IDF_TARGET="esp32s3"', 'CONFIG_SPIRAM_MODE_QUAD=y',
                 'CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y', 'CONFIG_APP_REPRODUCIBLE_BUILD=y'):
        if flag not in text.splitlines():
            raise ValueError('Missing required SDK configuration: ' + flag)
    app = build / 'meshable_native_probe.bin'
    elf = build / 'meshable_native_probe.elf'
    a, e = app.read_bytes(), elf.read_bytes()
    if not 24 <= len(a) <= 3*1024*1024 or a[0] != 0xe9 or struct.unpack_from('<H', a, 12)[0] != 9:
        raise ValueError('Invalid ESP32-S3 application image')
    if len(e) < 52 or e[:6] != b'\x7fELF\x01\x01' or struct.unpack_from('<H', e, 18)[0] != 94:
        raise ValueError('Not a little-endian 32-bit Xtensa ELF')
    from native_flash_plan import inspect, FILES, regular
    inspect(build, config)
    artifacts = {p.name: {'sha256': digest(p), 'bytes': p.stat().st_size} for p in (app, elf, config)}
    for rel in FILES.keys() | {'flasher_args.json'}:
        p = regular(build.resolve(), rel, 16*1024*1024)
        artifacts[rel] = {'sha256': digest(p), 'bytes': p.stat().st_size}
    return artifacts


def build_probe(out):
    out = out.resolve()
    if not out.is_dir() or out.is_relative_to(ROOT) or any(out.iterdir()):
        raise ValueError('Use a new, empty private evidence directory outside the source tree')
    sdk_path = os.environ.get('IDF_PATH')
    if not sdk_path or not shutil.which('idf.py'):
        raise ValueError('ESP-IDF is not installed/exported (IDF_PATH and idf.py required)')
    sdk = Path(sdk_path).resolve()
    if run(['git', 'rev-parse', 'HEAD'], sdk) != SDK_COMMIT:
        raise ValueError('SDK checkout does not match pinned release commit')
    if run(['git', 'status', '--porcelain', '--untracked-files=no'], sdk):
        raise ValueError('SDK tracked files modified')
    submodules = run(['git', 'submodule', 'status', '--recursive'], sdk)
    if not submodules.strip() or any(not line.startswith(' ') for line in submodules.splitlines()):
        raise ValueError('SDK submodules missing or changed')
    if run(['idf.py', '--version']) != 'ESP-IDF v'+SDK_VERSION:
        raise ValueError('Unexpected SDK version')
    before = inventory()
    config = out / 'sdkconfig'
    build = out / 'build'
    command = ['idf.py', '-C', PROJECT, '-B', build, '-D', 'IDF_TARGET=esp32s3',
               '-D', f'SDKCONFIG={config}', '-D', f'SDKCONFIG_DEFAULTS={PROJECT / "sdkconfig.defaults"}']
    try:
        log = run(command + ['build'])
        size = run(command + ['size'])
    except subprocess.CalledProcessError as exc:
        # Private diagnostics, not distributed automatically.
        (out / 'failed-build.log').write_text((exc.stdout or '')+'\n'+(exc.stderr or ''))
        raise
    if before != inventory():
        raise ValueError('Source changed during build')
    artifacts = check_outputs(build, config)
    (out / 'build.log').write_text(log+'\n'+size+'\n')
    receipt = {'schema': 1, 'classification': 'compile-only; no physical approval',
               'sdk_version': SDK_VERSION, 'sdk_commit': SDK_COMMIT, 'sdk_submodules': submodules,
               'target': 'esp32s3', 'sources': before, 'artifacts': artifacts,
               'build_log_sha256': digest(out / 'build.log')}
    (out / 'native-receipt.json').write_text(json.dumps(receipt, indent=2, sort_keys=True)+'\n')
    print('Native compile-only evidence created; no hardware validation or release approval.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--evidence-dir', required=True, type=Path)
    args = parser.parse_args()
    try:
        build_probe(args.evidence_dir)
        return 0
    except (OSError, ValueError, TypeError, KeyError, AttributeError, subprocess.SubprocessError) as exc:
        print('Native compile failed or blocked:', exc, file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
