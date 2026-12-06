"""Run complete local baseline in an isolated build directory; optional real compile.
No dependency installation, device access, publication, or web deployment.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run(args, cwd=ROOT, **kwargs):
    print('+', ' '.join(str(x) for x in args), flush=True)
    return subprocess.run([str(x) for x in args], cwd=cwd, check=True, timeout=600, **kwargs)


# Linux CI baseline: additions welcome, removals require explicit reviewed changes.
REQUIRED_LINUX_TESTS = frozenset("""
messaging_contract
inbox_contract
bringup_host_contract
charger_probe_host_contract
fuel_gauge_host_contract
power_monitor_host_contract
wire_power_host_contract
pager_shell_host_contract
energy_runtime_host_contract
pager_io_host_contract
quadrature_host_contract
button_debounce_host_contract
sd_settings_host_contract
workspace_host_contract
sd_initialize_host_contract
native_idf_portable_contract
native_bus_media_host_contract
idf_spi_stub_contract
idf_raw_sd_stub_contract
idf_sd_session_stub_contract
idf_offline_sd_board_stub_contract
idf_sd_detect_stub_contract
native_idf_prepared_sd_platform_stub_contract
mounted_vfs_fault_injection
idf_keyboard_stub_contract
idf_clock_stub_contract
idf_power_stub_contract
regional_admission_synthetic_contract
model_inbox_properties
model_countdown_properties
model_airtime_properties
storage_record_mutation_contract
""".split())

def verify_test_inventory(data):
    tests = data["tests"]
    names = [test["name"] for test in tests]
    if not names or len(names) != len(set(names)):
        raise ValueError("Empty or duplicate CTest inventory")
    if sys.platform.startswith("linux") and not REQUIRED_LINUX_TESTS <= set(names):
        raise ValueError("Missing required CTest cases: " + str(sorted(REQUIRED_LINUX_TESTS - set(names))))
    for test in tests:
        props = {p["name"]: p["value"] for p in test.get("properties", [])}
        if props.get("DISABLED") or "SKIP_RETURN_CODE" in props or "SKIP_REGULAR_EXPRESSION" in props:
            raise ValueError("Disabled or skippable CTest case: " + test["name"])
    print(f"Verified CTest inventory: {len(names)} cases")

def binary(build, name):
    suffix = '.exe' if sys.platform == 'win32' else ''
    for candidate in (build / 'Release' / (name + suffix), build / (name + suffix)):
        if candidate.is_file():
            return candidate
    raise ValueError('Missing native executable: ' + name)


def check_simulator(executable):
    # All synthetic. Test terminal renderer as well as app behavior and state.
    commands = ('networks\nmc\ncompose mt\nto peer\ntext hello\nconfirm\nreview\nconfirm\n'
                'pump\nnetworks\nstop-fail mc\nmt\nstop-fail mc\noffline\nmt\npump\n'
                'receive mc peer synthetic-reply\ninbox\ndismiss\npower\nadvance 5000\n'
                'gauge-fail\npoll\ngauge-fail\nadvance 1000\npoll\nquit\n')
    out = run([executable], input=commands, capture_output=True, text=True).stdout
    expected = ['Queued #1 (not delivered)', 'RADIO RELEASE PENDING',
                'SIMULATED adapter accepted Meshtastic #1', 'Outcome #1: submitted; not delivered',
                'MeshCore from peer: synthetic-reply', 'Inbox empty', 'Battery unknown',
                'Gauge unavailable or expired', 'Synthetic gauge: 3900 mV, -100 mA']
    if any(item not in out for item in expected) or out.count('Queued #1 (not delivered)') != 1 or \
            out.count('SIMULATED adapter accepted') != 1 or 'SIMULATED adapter accepted MeshCore' in out:
        raise ValueError('Pager simulator integration scenario failed')
    print('Pager simulator end-to-end scenario passed (synthetic data only).')
    energy = ('networks\nmt\ncompose mt\nto peer\ntext test\nreview\nconfirm\nsaver\nframe\nscreen-off\n'
              'receive mt peer screen-off-reply\ntick\nframe\nconfirm\nwake\nsaver\nframe\ninbox\nquit\n')
    out = run([executable], input=energy, capture_output=True, text=True).stdout
    expected = ['ENERGY SAVER ON | Screen on', 'ENERGY SAVER ON | Screen off',
                'SIMULATED alert request Meshtastic accepted', 'SIMULATED tone start Meshtastic accepted',
                'Runtime TX #1: submitted; not delivered', '[SCREEN OFF]', 'Screen off: wake first',
                'Energy Saver OFF | Screen on', 'Meshtastic from peer: screen-off-reply']
    if any(item not in out for item in expected) or out.count('Queued #1 (not delivered)') != 1 or out.count('SIMULATED tone start') != 1:
        raise ValueError('Pager screen-off and Energy Saver scenario failed')
    print('Screen-off/Energy Saver end-to-end scenario passed (synthetic data only).')
    countdown = ('networks\nmc\ntimer\nselect\ntick\nsaver\nscreen-off\nadvance 60000\n'
                 'receive mc peer timer-rx\ntick\ntick\ntick\nwake\nframe\nconfirm\nframe\nquit\n')
    out=run([executable],input=countdown,capture_output=True,text=True).stdout
    if (out.count('SIMULATED timer tone accepted')!=1 or 'TIMER EXPIRED' not in out or
            'SIMULATED alert request MeshCore accepted' not in out or 'ENERGY SAVER ON | Screen off' not in out or
            'Wheel: duration | Select: start' not in out):
        raise ValueError('Countdown screen-off, RX and acknowledgment scenario failed')
    print('Countdown, screen-off RX, separate tone and acknowledgment passed (synthetic only).')
    tx = ('networks\nmc\ncompose mc\nto peer\ntext first\nreview\nconfirm\n'
          'compose mc\nto peer\ntext second\nreview\nconfirm\n'
          'tx-busy mc\nscreen-off\ntick\nreceive mc peer during-deferral\n'
          'tx-uncertain mc\nstop-fail mc\ntick\ntick\nwake\ndiagnostics\nframe\n'
          'networks\nmt\nstop-fail mc\noffline\nmc\npump\nquit\n')
    out=run([executable],input=tx,capture_output=True,text=True).stdout
    expected=['Runtime TX #1: deferred; not accepted','Runtime TX #1: uncertain; not retried',
              'Last TX #1: uncertain; not retried','Check destination before sending again',
              'RADIO RELEASE PENDING','SIMULATED alert request MeshCore accepted',
              'SIMULATED adapter accepted MeshCore #2','Outcome #2: submitted; not delivered']
    if any(x not in out for x in expected) or out.count('SIMULATED adapter accepted')!=1:
        raise ValueError('TX backpressure/uncertainty scenario failed')
    print('TX deferral, uncertainty, release lock, continued RX and explicit recovery passed (synthetic only).')
    outbox=('compose mt\nto p\ntext first\nreview\nconfirm\n'
            'compose mc\nto q\ntext second\nreview\nconfirm\n'
            'outbox\nselect\nframe\nback\nnext\nselect\nconfirm\nframe\nquit\n')
    out=run([executable],input=outbox,capture_output=True,text=True).stdout
    if any(x not in out for x in ('Queued outbox | 1/2 | RAM only','Cancel review: queue only; TX may proceed',
                                  'Queued outbox | 0/1 | RAM only','Selected item gone; rotate to select')) or 'SIMULATED adapter accepted' in out:
        raise ValueError('Queue-only outbox cancellation scenario failed')
    print('Queued outbox browse, review/cancel and no-transmit scenario passed (synthetic only).')
    browse = ('receive mt peer first\nreceive mc peer second\ninbox\nnext\n'
              'receive mt new third\nframe\ntype C\ntype O\ntype R\ntype E\nframe\nselect\nframe\nquit\n')
    out = run([executable], input=browse, capture_output=True, text=True).stdout
    expected = ['MeshCore from peer: second', 'Matches 2/3', 'Inbox | 1/1 matches', 'Draft MeshCore to peer']
    if any(item not in out for item in expected) or 'Queued #' in out or 'SIMULATED adapter accepted' in out:
        raise ValueError('Unified inbox browsing/filter/reply scenario failed')
    print('Cross-network inbox browsing, filter and reply-to-draft scenario passed (synthetic data only).')
    scope = ('receive mt same first\nreceive mc same second\nreceive mc same third\n'
             'inbox\nnext\nconfirm\nframe\nnext\nframe\nback\nframe\nquit\n')
    out = run([executable], input=scope, capture_output=True, text=True).stdout
    if any(x not in out for x in ('Sender view | 1/2 matches','Sender view | 2/2 matches','Inbox | 2/3 matches','Sender unverified')) or 'Queued #' in out or 'SIMULATED adapter accepted' in out:
        raise ValueError('Sender scope and Back restoration scenario failed')
    archive = ('archive-on\nreceive mt same camp\nreceive mc same ridge\n'
               'history-view\ntype C\ntype O\ntype R\ntype E\nframe\nselect\nconfirm\nquit\n')
    out = run([executable], input=archive, capture_output=True, text=True).stdout
    if any(x not in out for x in ('Find: CORE','1/1 | MeshCore | RX','ridge','Rejected or not due')) or 'Queued #' in out or 'SIMULATED adapter accepted' in out:
        raise ValueError('Read-only loaded archive filter scenario failed')
    print('Sender scope and read-only loaded archive filtering scenarios passed.')
    # Real host filesystem persistence across separate process lifetimes; no device.
    with tempfile.TemporaryDirectory(prefix='meshable-state-') as state:
        args = [executable, '--state-dir', state]
        commands = 'settings\nselect\nnext\nselect\nnext\nselect\nnext\nselect\nsaver\nsave\nframe\nquit\n'
        out = run(args, input=commands, capture_output=True, text=True).stdout
        if 'Saved and read back' not in out:
            raise ValueError('SD-surrogate save failed')
        out = run(args, input='settings\nframe\nquit\n', capture_output=True, text=True).stdout
        expected = ['Brightness: 100%', 'Alert volume: 80%', 'Keyboard light: OFF',
                    'Explicit mute: ON', 'ENERGY SAVER ON', 'Loaded', 'OFFLINE']
        if any(item not in out for item in expected):
            raise ValueError('SD-surrogate restart restore failed')
        out = run(args, input='settings\nsaver\nsave\nframe\nquit\n', capture_output=True, text=True).stdout
        if 'Saved and read back' not in out or len(list(Path(state).glob('meshable-prefs-*.bin'))) != 2:
            raise ValueError('SD-surrogate alternate slot failed')
        (Path(state)/'meshable-prefs-b.bin').write_bytes(b'torn record')
        out = run(args, input='settings\nframe\nquit\n', capture_output=True, text=True).stdout
        if 'Recovered older SD record' not in out or 'ENERGY SAVER ON' not in out:
            raise ValueError('SD-surrogate interrupted save recovery failed')
        print('SD-surrogate separate-process save/restore and recovery passed.')
    with tempfile.TemporaryDirectory(prefix='meshable-workspace-') as state:
        args = [executable, '--state-dir', state]
        commands = ('archive-on\ncontact mt peer Field team\ncontact mc peer Other network\n'
                    'saver\nscreen-off\nreceive mc peer archived-reply\ntick\nwake\n'
                    'compose mt\nto peer\ntext queued-only\nreview\nconfirm\n'
                    'compose mc\nto peer\ntext recoverable-draft\ndraft-save\nworkspace-save\nquit\n')
        out = run(args, input=commands, capture_output=True, text=True).stdout
        if 'Workspace saved and read back' not in out or 'SIMULATED tone start MeshCore accepted' not in out:
            raise ValueError('Workspace save or screen-off sound failed')
        out = run(args, input='workspace-status\nhistory\ncontacts\ndraft-open\nconfirm\nquit\n', capture_output=True, text=True).stdout
        expected = ['OFFLINE', 'History 2', 'Contacts 2', 'Archived RX MeshCore peer: archived-reply',
                    'Archived queued (not delivered) Meshtastic peer: queued-only', 'Contact Meshtastic peer Field team',
                    'Contact MeshCore peer Other network', 'Draft MeshCore to peer', 'recoverable-draft', 'Rejected or not due']
        if any(item not in out for item in expected) or 'Queued #' in out or 'SIMULATED adapter accepted' in out or 'Inbox pending:0' not in out:
            raise ValueError('Workspace restore or no-replay invariant failed')
        out = run(args, input='archive-off\nworkspace-save\nquit\n', capture_output=True, text=True).stdout
        if 'Workspace saved and read back' not in out:
            raise ValueError('Workspace second generation failed')
        (Path(state)/'meshable-workspace-b.bin').write_bytes(b'torn workspace')
        out = run(args, input='workspace-status\nhistory\nworkspace-save\nquit\n', capture_output=True, text=True).stdout
        if 'recovered; writes locked | Archive OFF' not in out or 'Workspace not saved' not in out or 'Archived RX MeshCore peer: archived-reply' not in out:
            raise ValueError('Workspace interrupted write recovery failed')
        print('Workspace separate-process persistence, no replay, and recovery passed.')
        from backup_state import backup, restore
        with tempfile.TemporaryDirectory(prefix='meshable-backup-') as snapshot, tempfile.TemporaryDirectory(prefix='meshable-restored-') as restored:
            backup(Path(state), Path(snapshot))
            restore(Path(snapshot), Path(restored))
            out = run([executable, '--state-dir', restored], input='workspace-status\nhistory\nquit\n', capture_output=True, text=True).stdout
            if 'recovered; writes locked | Archive OFF' not in out or 'Archived RX MeshCore peer: archived-reply' not in out or 'SIMULATED adapter accepted' in out:
                raise ValueError('Restored backup application check failed')
        print('Offline backup and restore followed by application recovery passed.')

    commands = ('sd-demo corrupt\nsd-review\nsd-demo unsupported\nsd-review\nsd-demo unformatted\n'
                'sd-confirm ERASE SD\nsd-review\nscreen-off\nwake\nsd-confirm ERASE SD\n'
                'networks\nmt\nsd-review\nsd-confirm ERASE SD\noffline\nsd-review\nsd-confirm ERASE SD\nquit\n')
    out = run([executable], input=commands, capture_output=True, text=True).stdout
    if out.count('SIMULATED initialization request accepted; no card or files changed') != 1 or 'No initialization offered' not in out or 'erases ALL card data' not in out:
        raise ValueError('SD initialization confirmation scenario failed')
    print('SD initialization offer and explicit confirmation scenario passed (no media changes).')
    commands=('archive-on\nreceive mc peer archive-ui\ncontact mt peer Field team\ncontact mc peer Other network\n'
              'workspace\nselect\nframe\nback\nnext\nselect\nnext\nframe\nselect\ntext reply-draft\ndraft-save-key\ndiscard\n'
              'home\nnext\nnext\nnext\nnext\nnext\nnext\nnext\nselect\nframe\nquit\n')
    out=run([executable],input=commands,capture_output=True,text=True).stdout
    expected=['History | archived', 'archive-ui', 'Contacts | network-qualified', 'Other network', 'Draft MeshCore to peer', 'Workspace not saved; RAM data retained']
    if any(v not in out for v in expected) or 'SIMULATED adapter accepted' in out or 'Queued #' in out:
        raise ValueError('Native workspace screen scenario failed')
    commands=('sd-demo unsupported\nworkspace\nnext\nnext\nnext\nnext\nnext\nselect\nframe\ntype ERASE SD\nconfirm\nquit\n')
    out=run([executable],input=commands,capture_output=True,text=True).stdout
    if 'ERASES ALL CARD DATA' not in out or out.count('SIMULATED native initialization request; no media changed')!=1:
        raise ValueError('Native SD review scenario failed')
    print('Native workspace navigation and native initialization review scenarios passed.')
    with tempfile.TemporaryDirectory(prefix='meshable-contact-') as state:
        args=[executable,'--state-dir',state]
        create=('contacts-view\nselect\nselect\nnext\ntype p\nnext\ntype L\nconfirm\nframe\ncontacts\n')
        out=run(args,input=create+'quit\n',capture_output=True,text=True).stdout
        if 'Contact MeshCore p L' not in out or 'RAM changes; explicit SD save required' not in out or 'Queued #' in out:
            raise ValueError('Contact creation or explicit-save contract failed')
        out=run(args,input='contacts\nquit\n',capture_output=True,text=True).stdout
        if 'Contact MeshCore p L' in out: raise ValueError('Contact persisted without explicit save')
        out=run(args,input=create+'workspace-save\nquit\n',capture_output=True,text=True).stdout
        if 'Workspace saved and read back' not in out: raise ValueError('Contact save failed')
        out=run(args,input='contacts-view\nconfirm\ntype X\nconfirm\nframe\ncontacts\nworkspace-save\nquit\n',capture_output=True,text=True).stdout
        if 'Contact MeshCore p LX' not in out or 'OFFLINE' not in out or 'Queued #' in out:
            raise ValueError('Contact rename or no replay contract failed')
        out=run(args,input='contacts\nquit\n',capture_output=True,text=True).stdout
        if 'Contact MeshCore p LX' not in out: raise ValueError('Contact rename not persisted')
    print('Standalone contact create/rename, explicit persistence and no-transmit scenarios passed.')





def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--embedded', action='store_true', help='Require actual compile after native checks; no upload')
    parser.add_argument('--evidence-dir', type=Path, help='Existing private directory outside source for NEW receipt/app files; requires --embedded')
    parser.add_argument('--browser', action='store_true', help='Require optional real Chromium smoke test')
    parser.add_argument('--profile', choices=('release', 'ubsan', 'asan', 'coverage'), default='release',
                        help='Host-only CMake test instrumentation profile')
    args = parser.parse_args()
    try:
        if args.evidence_dir and not args.embedded:
            raise ValueError('--evidence-dir requires --embedded')
        if args.evidence_dir:
            dest = args.evidence_dir.resolve()
            if not dest.is_dir() or dest.is_relative_to(ROOT):
                raise ValueError('Evidence directory must exist outside source tree')
            receipt, app = dest/'meshable-receipt.json', dest/'meshable-diagnostic.bin'
            if any(p.exists() or p.is_symlink() for p in (receipt, app)):
                raise ValueError('Evidence files must not already exist')
        for tool in ('cmake', 'ctest', 'node'):
            if not shutil.which(tool):
                raise ValueError('Missing local check dependency: '+tool)
        with tempfile.TemporaryDirectory(prefix='meshable-check-') as temp:
            build = Path(temp)/'build'
            run(['cmake', '-S', ROOT, '-B', build, '-DCMAKE_BUILD_TYPE=Release', '-DMESHABLE_TEST_PROFILE='+args.profile])
            run(['cmake', '--build', build, '--config', 'Release', '--parallel', '2'])
            inventory = run(['ctest', '--test-dir', build, '-C', 'Release', '--show-only=json-v1'], capture_output=True, text=True)
            verify_test_inventory(json.loads(inventory.stdout))
            run(['ctest', '--test-dir', build, '-C', 'Release', '--no-tests=error', '--output-on-failure'])
            run([binary(build, 'dualmesh_simulator')])
            check_simulator(binary(build, 'meshable_pager_simulator'))
            if args.profile == 'coverage':
                run([sys.executable, ROOT/'tools/coverage_report.py', build])
        run([sys.executable, '-m', 'unittest', 'discover', '-s', 'tests', '-v'], ROOT/'backend')
        run([sys.executable, '-m', 'unittest', 'discover', '-s', 'tools', '-p', 'test_*.py', '-v'])
        for script in ('check_installer.js', 'check_file.js', 'check_flash_plan.js'):
            run(['node', ROOT/'backend/tests'/script])
        run([sys.executable, ROOT/'tools/verify_handoff.py'])
        if args.browser:
            run([sys.executable, ROOT/'tools/check_browser.py'])
        else:
            print('NOT RUN: full browser test (use --browser where available).')
        if args.embedded:
            cmd = [sys.executable, ROOT/'tools/compile_probe.py']
            if args.evidence_dir:
                cmd.extend(['--receipt', receipt, '--application', app])
            run(cmd)
            if args.evidence_dir:
                run([sys.executable, ROOT/'tools/verify_compile_receipt.py', receipt, '--application', app])
        else:
            print('NOT RUN: actual ESP32 compilation (use --embedded on an SDK host).')
        print('Requested checks passed. No hardware safety or release approval implied.')
        return 0
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        print('Check failed or blocked:', exc, file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
