"""Private device-free SDK acquisition and repeat-build workshop (Linux/WSL2).
No flash, monitor, device enumeration, upload, publication or release operations.
Run only on an independently reviewed build host, with no device attached.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from build_native_idf import ROOT, SDK_COMMIT, SDK_VERSION, inventory, digest, private_evidence, sdk_observation
from verify_native_receipt import compare_receipts

UPSTREAM = 'https://github.com/espressif/esp-idf.git'
# Fixed shell program; paths and commands are positional arguments, never interpolation.
EXPORT = 'source "$1" >&2 && shift && exec "$@"'
CLASSIFICATION = 'private compile-only observations; no physical or release approval'


def stage(work, name, args, env, *, output=None):
    """Capture both streams privately; never overwrite prior evidence."""
    with (work / (name + '.log')).open('xb') as log:
        log.write(('COMMAND ' + json.dumps([str(x) for x in args]) + '\n').encode())
        log.flush()
        if output is None:
            subprocess.run(args, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
        else:
            with output.open('xb') as result:
                subprocess.run(args, cwd=ROOT, env=env, stdout=result, stderr=log, check=True)


def exported(sdk, *args):
    return ['bash', '--noprofile', '--norc', '-c', EXPORT, 'meshable-sdk', str(sdk / 'export.sh'), *map(str, args)]


def workshop(work, *, sdk=None, acquire=False, acknowledged=False, candidate=False):
    if not acknowledged:
        raise ValueError('Explicitly confirm a reviewed private device-free build host')
    if sys.platform != 'linux' or os.geteuid() == 0:
        raise ValueError('Use an unprivileged Linux/WSL2 build account, not root')
    if (sdk is None) == (not acquire):
        raise ValueError('Select exactly one: existing SDK or explicit acquisition')
    work = private_evidence(work)
    if sdk is not None:
        sdk = Path(sdk).resolve(strict=True)
        if not sdk.is_dir() or work.is_relative_to(sdk) or sdk.is_relative_to(work) or sdk.is_relative_to(ROOT) or ROOT.is_relative_to(sdk):
            raise ValueError('Keep SDK, source and private evidence in separate directories')
    else:
        sdk = work / 'esp-idf'
    old_umask = os.umask(0o077)
    current = 'source-inventory'
    env = dict(os.environ)
    # Do not inherit arbitrary SDK selection or shell startup injection. Existing
    # reviewed SDK installations may still require their normal tool-cache path.
    for key in ('IDF_PATH', 'BASH_ENV', 'ENV'):
        env.pop(key, None)
    try:
        before = inventory()
        source_sha = hashlib.sha256(json.dumps(before, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
        with (work / 'source-inventory.json').open('x') as f:
            json.dump(before, f, sort_keys=True, indent=2); f.write('\n')
        if acquire:
            current = 'sdk-acquisition'
            env['IDF_TOOLS_PATH'] = str(work / 'sdk-tools')
            env.pop('IDF_PYTHON_ENV_PATH', None)
            stage(work, current, ['git', 'clone', '--branch', 'v'+SDK_VERSION, '--recursive', UPSTREAM, str(sdk)], env)
        current = 'sdk-pin'
        log = work / 'sdk-pin.log'
        observation = sdk_observation(sdk, env, log)
        if acquire:
            current = 'sdk-install'
            stage(work, current, ['bash', str(sdk / 'install.sh'), 'esp32s3'], env)
            if observation != sdk_observation(sdk, env, log):
                raise ValueError('SDK checkout changed during installation')
        # No scripts are sourced before the SDK identity/cleanliness check.
        for name in ('preflight', 'first', 'second'):
            current = name
            out = work / name; out.mkdir(mode=0o700)
            args = ['python', ROOT/'tools/build_native_idf.py', '--evidence-dir', out]
            if name == 'preflight': args.append('--preflight-only')
            stage(work, name, exported(sdk, *args), env)
        current = 'repeat-comparison'
        left, right = work/'first', work/'second'
        comparison = compare_receipts(left, right)
        with (work/'repeat-comparison.json').open('x') as f:
            json.dump(comparison, f, sort_keys=True, indent=2); f.write('\n')
        # Independently inspect both bootloader and app files with the exported
        # SDK's esptool and inspect selected target ELF symbols. Raw output is private.
        current = 'offline-inspection'
        for name, directory in (('first', left), ('second', right)):
            stage(work, name+'-inspection', exported(sdk, 'python', ROOT/'tools/inspect_native_artifacts.py', directory), env)
        from inspect_native_artifacts import verify_inspection
        for directory in (left,right): verify_inspection(directory)
        current = 'public-summary'
        stage(work, current, exported(sdk, 'python', ROOT/'tools/public_native_summary.py', left, right), env, output=work/'summary.json')
        if candidate:
            current = 'private-candidate'
            out = work/'candidate'; out.mkdir(mode=0o700)
            stage(work, current, exported(sdk, 'python', ROOT/'tools/prepare_native_candidate.py', out, '--evidence', left, '--repeat-evidence', right), env)
        current = 'final-consistency'
        if inventory() != before or compare_receipts(left, right) != comparison or sdk_observation(sdk, env, log) != observation:
            raise ValueError('Source, SDK or repeat evidence changed during workshop')
        # The summary must describe these exact receipts and source inventory.
        from public_native_summary import summarize
        if json.loads((work/'summary.json').read_text()) != summarize(left, right):
            raise ValueError('Summary differs from verified observations')
        for directory in (left,right): verify_inspection(directory)
        result = {'schema':1, 'classification':CLASSIFICATION, 'status':'complete', 'sdk_commit':SDK_COMMIT,
                  'source_inventory_sha256':source_sha, 'receipt_sha256':comparison['receipt_sha256'],
                  'summary_sha256':digest(work/'summary.json'),
                  'inspection_sha256':[digest(p/'offline-inspection.json') for p in (left,right)],
                  'candidate_sha256':digest(work/'candidate/meshable-candidate.zip') if candidate else None}
        with (work/'workshop-result.json').open('x') as f:
            json.dump(result,f,sort_keys=True,indent=2); f.write('\n')
        return result
    except (Exception, KeyboardInterrupt):
        # Fixed stage name only; raw diagnostics stay in the private logs.
        with (work/'workshop-failed.json').open('x') as f:
            json.dump({'schema':1,'classification':CLASSIFICATION,'status':'blocked-or-failed','stage':current},f); f.write('\n')
        raise
    finally:
        os.umask(old_umask)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('work', type=Path, help='Existing empty mode-700 directory outside source')
    route = p.add_mutually_exclusive_group(required=True)
    route.add_argument('--sdk', type=Path, help='Reviewed complete pinned checkout with installed tools')
    route.add_argument('--acquire', action='store_true', help='Explicitly clone pinned upstream and install tools inside private work directory')
    p.add_argument('--device-free', action='store_true', help='Confirm authorized reviewed private host with no devices attached')
    p.add_argument('--candidate', action='store_true', help='Also create private compile-only candidate; no upload or release')
    args = p.parse_args()
    try:
        workshop(args.work, sdk=args.sdk, acquire=args.acquire, acknowledged=args.device_free, candidate=args.candidate)
    except (OSError, ValueError, TypeError, KeyError, AttributeError, subprocess.SubprocessError, KeyboardInterrupt):
        print('Workshop blocked or failed; inspect private stage evidence. No release approval.', file=sys.stderr)
        return 1
    print('Private repeat-build observations complete; review raw diagnostics. No hardware or release approval.')
    return 0


if __name__ == '__main__': sys.exit(main())
