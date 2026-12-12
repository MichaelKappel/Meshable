"""Compile-only native ESP32-S3 probe on a preinstalled, pinned ESP-IDF SDK.
No installation, device access, flash, monitor, format or deployment commands.
Receipts are local consistency evidence, not authenticated build attestations.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / 'firmware/native-idf'
SDK_COMMIT = '880a203ae603d08a94d06aa01e0d6761958e5e9e'
SDK_VERSION = '5.5.6'
POLICY = {'IDF_TARGET':'esp32s3', 'IDF_COMPONENT_MANAGER':'0',
          'CCACHE_DISABLE':'1', 'SOURCE_DATE_EPOCH':'1760486400'}
CACHE_TOOLS = {'cc':'CMAKE_C_COMPILER', 'cxx':'CMAKE_CXX_COMPILER',
               'ninja':'CMAKE_MAKE_PROGRAM', 'cmake':'CMAKE_COMMAND'}
TOOL_NAMES = frozenset((*CACHE_TOOLS, 'python', 'idf'))
MAP = 'meshable_native_probe.map'
STACK_COMPONENT = 'esp-idf/main/CMakeFiles/__idf_main.dir'
STACK_UNITS = frozenset(('main.cpp', 'messaging.cpp', 'inbox.cpp', 'wire_frame.cpp', 'sealed_workspace.cpp', 'idf_sealed_probe.cpp'))
STACK_LIMIT = 4 * 1024 * 1024
STACK_MODES = ('static', 'dynamic,bounded', 'dynamic')


def digest(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''): h.update(chunk)
    return h.hexdigest()


def run(args, cwd=None, env=None, log=None):
    args = [str(x) for x in args]
    if log is not None:
        with log.open('a') as f:
            f.write('\nCOMMAND '+json.dumps(args)+'\n')
    try:
        result = subprocess.run(args, cwd=cwd, env=env, check=True,
                                capture_output=True, text=True, errors='replace', timeout=1200)
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as exc:
        if log is not None:
            with log.open('a') as f:
                for data in (exc.stdout, exc.stderr):
                    f.write(data.decode(errors='replace') if isinstance(data, bytes) else data or '')
                f.write('\nFAILED: '+str(exc)+'\n')
        raise
    if log is not None:
        with log.open('a') as f:
            f.write(result.stdout+'\nSTDERR:\n'+result.stderr+'\n')
    return result.stdout.rstrip('\n')


def inventory():
    from compile_probe import core_sources, board_sources
    paths = [p for _, p in core_sources()] + list(board_sources())
    paths += [p for p in PROJECT.rglob('*') if p.is_file() and
              (p.suffix in ('.h','.cpp','.hpp','.txt','.cmake','.yml','.yaml','.csv') or p.name == 'sdkconfig.defaults')]
    paths += [ROOT / p for p in ('CMakeLists.txt','tools/build_native_idf.py','tools/verify_native_receipt.py',
              'tools/compile_probe.py','tools/native_flash_plan.py','tools/prepare_native_candidate.py',
              'tools/native_build_host.py','tools/inspect_native_artifacts.py','tools/public_native_summary.py',
              'backend/app/domain/flash_validation.py','backend/app/domain/candidate_review.py')]
    for p in paths:
        if p.resolve() != p or not p.is_file():
            raise ValueError('Unsafe native source inventory path: '+str(p))
    return {p.relative_to(ROOT).as_posix(): digest(p) for p in sorted(set(paths))}


def check_outputs(build, config):
    from native_flash_plan import inspect, FILES, regular
    build = Path(build).resolve(); config = Path(config)
    config = regular(config.parent.resolve(), config.name, 2*1024*1024)
    text = config.read_text()
    for flag in ('CONFIG_IDF_TARGET="esp32s3"', 'CONFIG_SPIRAM=y', 'CONFIG_SPIRAM_MODE_QUAD=y',
                 'CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y', 'CONFIG_APP_REPRODUCIBLE_BUILD=y', 'CONFIG_FATFS_LFN_HEAP=y', 'CONFIG_FATFS_MAX_LFN=64', 'CONFIG_FATFS_VOLUME_COUNT=1',
                 'CONFIG_MBEDTLS_AES_C=y', 'CONFIG_MBEDTLS_GCM_C=y', 'CONFIG_MBEDTLS_HKDF_C=y'):
        name=flag.split('=',1)[0]
        values=[line for line in text.splitlines() if line.startswith(name+'=') or line=='# '+name+' is not set']
        if values != [flag]:
            raise ValueError('Missing or duplicate required SDK configuration: ' + flag)
    oct_values=[line for line in text.splitlines() if line.startswith('CONFIG_SPIRAM_MODE_OCT=') or line=='# CONFIG_SPIRAM_MODE_OCT is not set']
    if oct_values not in ([], ['# CONFIG_SPIRAM_MODE_OCT is not set'], ['CONFIG_SPIRAM_MODE_OCT=n']):
        raise ValueError('Contradictory OCT PSRAM configuration')
    app = regular(build, 'meshable_native_probe.bin', 3*1024*1024)
    elf = regular(build, 'meshable_native_probe.elf', 128*1024*1024)
    with app.open('rb') as f: a=f.read(24)
    with elf.open('rb') as f: e=f.read(52)
    if len(a) != 24 or a[0] != 0xe9 or struct.unpack_from('<H', a, 12)[0] != 9:
        raise ValueError('Invalid ESP32-S3 application image')
    if len(e) != 52 or e[:6] != b'\x7fELF\x01\x01' or struct.unpack_from('<H', e, 18)[0] != 94:
        raise ValueError('Not a little-endian 32-bit Xtensa ELF')
    inspect(build, config)
    artifacts = {p.name: {'sha256': digest(p), 'bytes': p.stat().st_size} for p in (app, elf, config)}
    for rel in FILES.keys() | {'flasher_args.json', MAP}:
        p = regular(build, rel, 128*1024*1024 if rel == MAP else 16*1024*1024)
        artifacts[rel] = {'sha256': digest(p), 'bytes': p.stat().st_size}
    return artifacts


def stack_report(data):
    """Parse GCC -fstack-usage records; individual functions, not call chains."""
    if not data or len(data) > STACK_LIMIT:
        raise ValueError('Missing or oversized stack report')
    counts = dict.fromkeys(STACK_MODES, 0)
    maxima = dict.fromkeys(STACK_MODES, 0)
    for line in data.decode('utf-8', errors='strict').splitlines():
        fields = line.split('\t')
        if (len(fields) != 3 or not fields[0].strip() or
                not re.fullmatch(r'[0-9]{1,10}', fields[1]) or fields[2] not in counts):
            raise ValueError('Malformed GCC stack-usage record')
        size = int(fields[1]); mode = fields[2]
        if size > 0xffffffff:
            raise ValueError('Out-of-range GCC stack-usage record')
        counts[mode] += 1
        maxima[mode] = max(maxima[mode], size)
    if not sum(counts.values()):
        raise ValueError('Empty GCC stack-usage report')
    return {'counts': counts, 'max_reported_bytes': maxima}


def check_stack_reports(build):
    """Require all six project component reports; ignore unrelated SDK units.

    The configured GCC/CMake report layout must be observed on a real SDK host.
    Reject uncertain, duplicate or unsafe paths, rather than guessing a report.
    """
    from native_flash_plan import regular
    build = Path(build).resolve()
    component = build / STACK_COMPONENT
    if component.resolve() != component or not component.is_dir():
        raise ValueError('Missing or unsafe native stack-report component')
    result = {}
    def fail_walk(error):
        raise error
    for directory, dirs, files in os.walk(component, followlinks=False, onerror=fail_walk):
        if any((Path(directory)/d).is_symlink() for d in dirs):
            raise ValueError('Unsafe stack-report directory')
        for name in sorted(files):
            if not name.endswith('.su'):
                continue
            # GCC derives the report from the object output name; support both
            # common CMake conventions, never more than one report per unit.
            unit = name[:-3]
            if unit not in STACK_UNITS:
                unit += '.cpp'
            if unit not in STACK_UNITS or unit in result:
                raise ValueError('Unexpected or duplicate component stack report')
            rel = (Path(directory)/name).relative_to(build).as_posix()
            data = regular(build, rel, STACK_LIMIT).read_bytes()
            result[unit] = {'path': rel, 'bytes': len(data),
                            'sha256': hashlib.sha256(data).hexdigest(), **stack_report(data)}
    if set(result) != STACK_UNITS:
        raise ValueError('Incomplete native component stack reports')
    return result


def stack_summary(reports):
    # Fixed unit names and numeric values only; no function names or raw paths.
    return {unit: {key: reports[unit][key] for key in ('counts', 'max_reported_bytes')}
            for unit in sorted(STACK_UNITS)}

def sdk_observation(sdk, env, log):
    def git(*args): return run(['git',*args], sdk, env, log)
    if git('rev-parse','HEAD') != SDK_COMMIT:
        raise ValueError('SDK checkout does not match pinned release commit')
    if git('status','--porcelain','--untracked-files=all','--ignore-submodules=none'):
        raise ValueError('SDK checkout has tracked or untracked changes')
    subs = git('submodule','status','--recursive')
    if not subs.strip() or any(not re.fullmatch(r' [a-f0-9]{40} .+', line) for line in subs.splitlines()):
        raise ValueError('SDK submodules missing or changed')
    tools = sdk/'tools/tools.json'
    if not tools.is_file() or tools.resolve()!=tools:
        raise ValueError('Missing or unsafe SDK tools manifest')
    return {'sdk_submodules':subs, 'sdk_tools_sha256':digest(tools)}


def selected_tools(cache, idf, env, log):
    """Record the *selected* CMake tools, not arbitrary same-named PATH tools."""
    if cache.stat().st_size > 4*1024*1024 or cache.is_symlink():
        raise ValueError('Unsafe or oversized CMake cache')
    lines = cache.read_text().splitlines()
    paths = {'python':Path(sys.executable), 'idf':idf}
    for name,key in CACHE_TOOLS.items():
        values=[m[1] for line in lines if (m:=re.fullmatch(re.escape(key)+r':[^=]+=(.+)',line))]
        if len(values)!=1 or not Path(values[0]).is_absolute():
            raise ValueError('Missing or ambiguous selected CMake tool: '+key)
        paths[name]=Path(values[0])
    tools={}
    for name,raw in paths.items():
        p=raw.resolve(strict=True)
        if not p.is_file(): raise ValueError('Missing selected tool: '+name)
        before=digest(p)
        cmd=[sys.executable,p,'--version'] if name=='idf' else [p,'--version']
        version=run(cmd, env=env, log=log)
        if not version or len(version)>16384 or before!=digest(p):
            raise ValueError('Selected tool changed or has invalid version: '+name)
        tools[name]={'sha256':before,'version':version}
    if tools['idf']['version']!='ESP-IDF v'+SDK_VERSION:
        raise ValueError('Unexpected SDK version')
    for name in ('cc','cxx'):
        if run([paths[name],'-dumpmachine'],env=env,log=log) not in ('xtensa-esp-elf','xtensa-esp32s3-elf'):
            raise ValueError('Not an Xtensa selected compiler: '+name)
    return tools


def private_evidence(out):
    out = Path(out).resolve()
    if not out.is_dir() or out.is_relative_to(ROOT) or any(out.iterdir()):
        raise ValueError('Use a new, empty private evidence directory outside the source tree')
    if os.name=='posix' and out.stat().st_mode & 0o077:
        raise ValueError('Restrict evidence directory to mode 700')
    return out


def sdk_preflight(log):
    sdk_path=os.environ.get('IDF_PATH')
    if not sdk_path or not shutil.which('idf.py'):
        raise ValueError('ESP-IDF is not installed/exported (IDF_PATH and idf.py required)')
    sdk=Path(sdk_path).resolve(); idf=(sdk/'tools/idf.py').resolve()
    if not idf.is_file() or Path(shutil.which('idf.py')).resolve()!=idf:
        raise ValueError('Exported idf.py does not match selected SDK')
    env=dict(os.environ, **POLICY, IDF_PATH=str(sdk))
    observation=sdk_observation(sdk,env,log)
    if run([sys.executable,idf,'--version'],env=env,log=log)!='ESP-IDF v'+SDK_VERSION:
        raise ValueError('Unexpected SDK version')
    return sdk,idf,env,observation


def preflight_only(out):
    """Inspect exported local tools; never emit a build receipt."""
    out=private_evidence(out)
    log=out/'preflight.log'
    try:
        sdk,idf,env,observation=sdk_preflight(log)
        for name in ('cmake','ninja','xtensa-esp-elf-gcc','xtensa-esp-elf-g++'):
            found=shutil.which(name)
            if not found:
                raise ValueError('Missing exported tool: '+name)
            p=Path(found).resolve(strict=True)
            before=digest(p)
            version=run([p,'--version'],env=env,log=log)
            if not version or before!=digest(p):
                raise ValueError('Invalid or changed exported tool: '+name)
            if name.startswith('xtensa-') and run([p,'-dumpmachine'],env=env,log=log) not in ('xtensa-esp-elf','xtensa-esp32s3-elf'):
                raise ValueError('Not an Xtensa exported compiler: '+name)
            with log.open('a') as f:f.write('TOOL '+name+' SHA256 '+before+'\n')
        if observation!=sdk_observation(sdk,env,log):
            raise ValueError('SDK observation changed during preflight')
        with log.open('a') as f:f.write('PREFLIGHT OBSERVED; no compile or physical approval\n')
    except Exception as exc:
        with log.open('a') as f:f.write('\nBLOCKED OR FAILED: '+str(exc)+'\n')
        raise
    print('Exported SDK preflight observed; still requires genuine builds and receipts.')


def build_probe(out):
    out=private_evidence(out)
    log=out/'build.log'
    try:
        sdk,idf,env,observation=sdk_preflight(log)
        before=inventory(); config=out/'sdkconfig'; build=out/'build'
        command=[sys.executable,idf,'-C',PROJECT,'-B',build,'-D','IDF_TARGET=esp32s3',
                 '-D',f'SDKCONFIG={config}','-D',f'SDKCONFIG_DEFAULTS={PROJECT / "sdkconfig.defaults"}']
        run(command+['build'],env=env,log=log)
        tools=selected_tools(build/'CMakeCache.txt',idf,env,log)
        for action in ('size','size-components','size-files'):
            run(command+[action],env=env,log=log)
        if before!=inventory() or observation!=sdk_observation(sdk,env,log):
            raise ValueError('Source or SDK observation changed during build')
        if tools!=selected_tools(build/'CMakeCache.txt',idf,env,log):
            raise ValueError('Selected tool observation changed during build')
        receipt={'schema':3,'classification':'compile-only; no physical approval',
                 'sdk_version':SDK_VERSION,'sdk_commit':SDK_COMMIT,**observation,
                 'target':'esp32s3','policy':POLICY,'tools':tools,'sources':before,
                 'artifacts':check_outputs(build,config),'stack_usage':check_stack_reports(build),
                 'build_log_sha256':digest(log)}
        with (out/'native-receipt.json').open('x') as f:
            json.dump(receipt,f,indent=2,sort_keys=True);f.write('\n')
    except Exception as exc:
        # Preserve preflight, command failure, timeout and post-build validation diagnostics.
        with log.open('a') as f: f.write('\nBLOCKED OR FAILED: '+str(exc)+'\n')
        raise
    print('Native compile-only evidence created; no hardware validation or release approval.')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--evidence-dir',required=True,type=Path)
    parser.add_argument('--preflight-only',action='store_true',help='Inspect local exported tools; no build or receipt')
    args=parser.parse_args()
    try:
        (preflight_only if args.preflight_only else build_probe)(args.evidence_dir)
        return 0
    except (OSError,ValueError,TypeError,KeyError,AttributeError,subprocess.SubprocessError) as exc:
        print('Native compile failed or blocked:',exc,file=sys.stderr);return 1

if __name__=='__main__':sys.exit(main())
