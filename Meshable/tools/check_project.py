"""Run complete local baseline in an isolated build directory; optional real compile.
No dependency installation, device access, publication, or web deployment.
"""
import argparse
import json
import re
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
workspace_lifecycle_integration
network_controls_integration
model_workspace_properties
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
mounted_directory_integration
wire_frame_contract
mt_plaintext_data_contract
mt_pki_fixture_contract
pki_replay_file_integration
fixture_vault_integration
fixture_vault_codec_contract
mc_group_fixture_contract
fixture_scheduler_integration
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


def check_wire_inspector(executable):
    for network, fixture, expected in (
        ('mc', '0945aabbccddeeff0011223344', 'Path bytes 10'),
        ('mt', '78563412efcdab9004030201bb123456aa', 'Packet ID 16909060'),
    ):
        result = run([executable, network, fixture], capture_output=True, text=True)
        if expected not in result.stdout or 'payload unverified; no TX authority' not in result.stdout:
            raise ValueError('Wire fixture inspector mismatch')
    for network, fixture in (('mc', 'ff'), ('mt', '00'), ('unknown', '0100aa'), ('mc', '0g')):
        result = subprocess.run([executable, network, fixture], capture_output=True, text=True, timeout=5)
        if result.returncode != 1 or 'Rejected:' not in result.stderr or result.stdout:
            raise ValueError('Wire fixture rejection mismatch')
    result = run([executable, 'mt-data', '0801120548656c6c6f3d04030201488001'], capture_output=True, text=True)
    if 'Text bytes 5 | Canonical Data bytes 17 | Reply ID 16909060 | Plaintext text budget 226' not in result.stdout or 'unauthenticated; no TX authority' not in result.stdout or 'Hello' in result.stdout:
        raise ValueError('Plaintext fixture inspector mismatch')
    for fixture in ('08011200', '08011201ff', '08011201411801', '08011201410801', '0801120141488000'):
        result = subprocess.run([executable, 'mt-data', fixture], capture_output=True, text=True, timeout=5)
        if result.returncode != 1 or result.stdout or 'Rejected:' not in result.stderr:
            raise ValueError('Plaintext fixture rejection mismatch')
    result = run([executable, 'mt-routing', '0805120218003504030201'], capture_output=True, text=True)
    if 'Request ID 16909060 | Reported reason 0' not in result.stdout or 'not a delivery receipt' not in result.stdout:
        raise ValueError('Routing fixture inspector mismatch')
    for fixture in ('080512003504030201', '08051202180a3504030201', '0805120218003500000000', '080512021800', '0801120141'):
        result = subprocess.run([executable, 'mt-routing', fixture], capture_output=True, text=True, timeout=5)
        if result.returncode != 1 or result.stdout or 'Rejected:' not in result.stderr:
            raise ValueError('Routing fixture rejection mismatch')
    print('Offline wire, text and routing fixture inspector passed; no RF or message publication.')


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
    if sys.platform.startswith('linux'):
        from backup_state import backup, directory_claim
        with tempfile.TemporaryDirectory(prefix='meshable-owned-state-') as state, tempfile.TemporaryDirectory(prefix='meshable-owned-backup-') as dest:
            args = [executable, '--state-dir', state]
            # Hold the exact same directory flock used by the simulator and backup tools.
            with directory_claim(Path(state)):
                blocked = subprocess.run([str(x) for x in args], input='quit\n', capture_output=True, text=True, timeout=10)
                if blocked.returncode != 2 or 'ownership unavailable' not in blocked.stderr:
                    raise ValueError('Concurrent simulator did not fail closed')
            with subprocess.Popen([str(x) for x in args], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True) as proc:
                try:
                    # A verified slot file is the readiness handshake; stdin stays open.
                    proc.stdin.write('settings\nsave\nframe\n'); proc.stdin.flush()
                    import time
                    deadline = time.monotonic()+10
                    while not (Path(state)/'meshable-prefs-a.bin').exists() and proc.poll() is None and time.monotonic()<deadline:
                        time.sleep(.01)
                    if not (Path(state)/'meshable-prefs-a.bin').is_file():
                        raise ValueError('Live simulator did not reach save path')
                    blocked = subprocess.run([str(x) for x in args], input='quit\n', capture_output=True, text=True, timeout=10)
                    if blocked.returncode != 2:
                        raise ValueError('Second live simulator acquired state')
                    try:
                        backup(Path(state), Path(dest))
                    except ValueError as exc:
                        if 'busy' not in str(exc): raise
                    else:
                        raise ValueError('Backup ran against live simulator')
                    if any(Path(dest).iterdir()): raise ValueError('Busy backup wrote files')
                finally:
                    proc.stdin.write('quit\n'); proc.stdin.close()
                    try: proc.wait(timeout=10)
                    except subprocess.TimeoutExpired: proc.kill(); proc.wait(); raise
                if proc.returncode != 0: raise ValueError('Owner simulator failed')
            if backup(Path(state), Path(dest)) != 1: raise ValueError('Stopped-owner backup failed')
        print('Mounted state ownership: second process and backup denied while live; stopped-owner backup passed.')
        # A live pathname swap cannot revive the old session or redirect writes.
        # Keep RX active and preserve both live preference and workspace changes.
        with tempfile.TemporaryDirectory(prefix='meshable-media-change-') as tmp:
            root = Path(tmp)/'state'; root.mkdir(); old = Path(tmp)/'old'
            args = [executable, '--state-dir', root]
            with (Path(tmp)/'stdout.log').open('w') as output, subprocess.Popen([str(x) for x in args], stdin=subprocess.PIPE, stdout=output, stderr=subprocess.PIPE, text=True) as proc:
                try:
                    proc.stdin.write('settings\nsave\nframe\n'); proc.stdin.flush()
                    import time
                    deadline = time.monotonic()+10
                    while proc.poll() is None and time.monotonic()<deadline:
                        if 'Saved and read back' in (Path(tmp)/'stdout.log').read_text(): break
                        time.sleep(.01)
                    else: raise ValueError('Media-change initial save not verified')
                    root.rename(old); root.mkdir()
                    _, err = proc.communicate('archive-on\nmc\nreceive mc peer after-media-loss\nsettings\nselect\nsave\nframe\nworkspace-save\nworkspace-status\nquit\n',timeout=10)
                    out=(Path(tmp)/'stdout.log').read_text()
                    expected = ['State directory inhibited','Storage unavailable','RAM changes; explicit SD save required','Workspace not saved; RAM data retained','Workspace disk: unavailable','SIMULATED alert request MeshCore accepted']
                    if proc.returncode or any(x not in out for x in expected) or any(root.iterdir()): raise ValueError('Media-loss UI, RAM/RX or no-write invariant failed: '+repr([x for x in expected if x not in out]))
                finally:
                    if proc.poll() is None: proc.kill(); proc.communicate()
        print('Mounted state pathname replacement: live RX, unsaved RAM, unavailable UI and no redirected writes passed.')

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
    with tempfile.TemporaryDirectory(prefix='meshable-workspace-lifecycle-') as state:
        args=[executable,'--state-dir',state]
        seed=('archive-on\nreceive mc peer old-history\ncontact mc peer Core\ncontact mt peer Tastic\n'
              'compose mc\nto peer\ntext old-draft\ndraft-save\ndiscard\nworkspace-save\nquit\n')
        out=run(args,input=seed,capture_output=True,text=True).stdout
        if 'Workspace saved and read back' not in out: raise ValueError('Workspace lifecycle seed failed')
        actions=('contacts-view\ndismiss\nframe\nconfirm\nselect\ndismiss\nnext\nconfirm\n'
                 'history-view\nconfirm\nselect\ntext fresh-draft\ndraft-save\nframe\nselect\n'
                 'draft-save\nnext\nconfirm\ndiscard\n'
                 'history-clear\nframe\nnext\nconfirm\ndraft-clear\nnext\nconfirm\nworkspace-save\nquit\n')
        out=run(args,input=actions,capture_output=True,text=True).stdout
        expected=['Remove local RAM data | Not secure erase','Cancel (safe)','Replace existing saved draft?',
                  'Cancel (keep both drafts)','Clear ALL 1 archived entries','Workspace saved and read back']
        if any(v not in out for v in expected) or 'Queued #' in out or 'SIMULATED adapter accepted' in out:
            raise ValueError('Workspace lifecycle review/no-replay scenario failed')
        out=run(args,input='contacts\nhistory\ndraft-open\nquit\n',capture_output=True,text=True).stdout
        if ('Contact Meshtastic peer Tastic' not in out or 'Contact MeshCore peer Core' in out or 'Archived RX' in out
                or 'Draft MeshCore to' in out or 'Draft Meshtastic to' in out or 'Queued #' in out or 'Inbox pending:0' not in out):
            raise ValueError('Workspace lifecycle explicit-save restart failed')
    print('Workspace lifecycle removal, draft replacement and restart/no-replay scenarios passed.')
    controls = ('networks\nselect\nframe\nselect\nselect\nnext\nconfirm\n'
                'compose mc\nto peer\ntext live-editor\ncontrol-center\nframe\nselect\nnext\nselect\n'
                'receive mt peer during-mute\ntick\nnext\nnext\nselect\nframe\nnext\nconfirm\n'
                'frame\nback\nframe\nquit\n')
    out=run([executable],input=controls,capture_output=True,text=True).stdout
    expected=['Network transition review','Cancel (safe)','Control Center | Logical controls only',
              'SIMULATED alert request Meshtastic suppressed','Draft MeshCore to peer','live-editor',
              'Network action applied (not RF proof)','ENERGY SAVER ON']
    if any(x not in out for x in expected) or 'Queued #' in out or 'SIMULATED adapter accepted' in out:
        raise ValueError('Network control overlay and editor preservation scenario failed')
    print('Network transition review, control center, mute and editor preservation scenario passed.')
    if sys.platform.startswith('linux'):
        # Checked-in public fixtures, never real keys or private captured packets.
        fixtures = dict(re.findall(r'inline constexpr char (\w+)\[\]="([0-9a-f]+)";',
                                   (ROOT/'firmware/tests/mt_pki_vectors.hpp').read_text()))
        def inject(name):
            return 'pki-fixture '+fixtures[name]+'\n'
        damaged = fixtures['message'][:-1]+('0' if fixtures['message'][-1]!='0' else '1')
        commands = ('pki-fixture '+fixtures['message']+'\nnetworks\nmt\narchive-on\nsaver\nscreen-off\n'
                    'pki-fixture '+damaged+'\n'+inject('message')+inject('routing')+'tick\n'
                    +inject('message')+'tick\n'+inject('routing')+'tick\nwake\ninbox\nhistory\n'
                    +inject('max_ui')+'networks\nmc\nnetworks\nmt\n'+inject('max_ui')+'tick\n'
                    'receive mt PKI-test:55667788 spoof\nquit\n')
        out=run([executable],input=commands,capture_output=True,text=True).stdout
        expected=['PKI fixture: authentication failed','PKI fixture: verified test text',
                  'PKI fixture: fixture replay','PKI fixture: verified test routing (not delivery)',
                  'Request 16909060 | reason 0 | no delivery update',
                  'Meshtastic from PKI-test:55667788: fixture verified',
                  'Archived RX Meshtastic PKI-test:55667788: fixture verified',
                  'ENERGY SAVER ON | Screen off']
        if (any(v not in out for v in expected) or out.count('PKI fixture: verified test text')!=2
                or out.count('PKI fixture: fixture replay')!=2
                or out.count('PKI fixture blocked:')!=2 or out.count('SIMULATED tone start Meshtastic accepted')!=1
                or 'SIMULATED adapter accepted' in out or 'Queued #' in out or 'spoof' in out
                or 'Inbox pending:2' in out or 'Archived RX Meshtastic PKI-test:55667788: B' in out):
            raise ValueError('Public PKI fixture ingress, replay and lifecycle scenario failed')
        print('Public PKI fixture ingress, screen-off runtime, archive, alert, replay, and switch discard passed; no TX.')
        with tempfile.TemporaryDirectory(prefix='meshable-replay-') as td:
            root=Path(td); state=root/'state'; state.mkdir(); copy=root/'backup'; copy.mkdir(); restored=root/'restored'; restored.mkdir()
            leaf=state/'meshable-pki-replay.bin'
            args=[executable,'--state-dir',state]
            def session(commands, path=args):
                return run(path,input=commands+'quit\n',capture_output=True,text=True).stdout
            out=session('networks\nmt\n'+inject('message')+'tick\n')
            if 'fixture replay storage blocked' not in out or leaf.exists():
                raise ValueError('Missing public fixture ledger must not auto-create')
            out=session('pki-provider\npki-ledger-status\npki-ledger-init INITIALIZE PUBLIC FIXTURE\nnetworks\nmt\n'+inject('message')+'tick\n'+inject('routing')+'tick\n')
            if 'persistent fixture ledger ready' not in out or 'PKI fixture: verified test text' not in out or 'PKI fixture: verified test routing (not delivery)' not in out or leaf.stat().st_size!=80 or 'production disabled' not in out:
                raise ValueError('Explicit persistent fixture initialization/commit failed')
            before=leaf.read_bytes()
            # Independent SHA-256 and little-endian packet ID oracle.
            import hashlib
            if before[:8]!=b'MPKIRP01': raise ValueError('Replay format marker mismatch')
            for pos,name in ((8,'message'),(44,'routing')):
                if before[pos:pos+4]!=bytes.fromhex(fixtures[name])[8:12] or hashlib.sha256(before[:pos+4]).digest()!=before[pos+4:pos+36]:
                    raise ValueError('Replay record independent digest/ID mismatch')
            out=session('pki-ledger-init INITIALIZE PUBLIC FIXTURE\nnetworks\nmt\n'+inject('message')+inject('routing')+'tick\n')
            if out.count('PKI fixture: fixture replay')!=2 or leaf.read_bytes()!=before or 'SIMULATED tone start' in out:
                raise ValueError('Persistent replay after process restart failed')
            from backup_state import backup,restore
            backup(state,copy);restore(copy,restored)
            out=session('networks\nmt\n'+inject('message')+'tick\n',[executable,'--state-dir',restored])
            if 'PKI fixture: fixture replay' not in out: raise ValueError('Backup lost public fixture replay state')
            # Commit precedes staging: process exits without tick, ID remains spent.
            out=session('networks\nmt\n'+inject('max_ui'))
            if 'PKI fixture: verified test text' not in out or 'SIMULATED tone start' in out or leaf.stat().st_size!=116:
                raise ValueError('Pre-publication commit ordering failed')
            before=leaf.read_bytes()
            out=session('networks\nmt\n'+inject('max_ui')+'tick\n')
            if 'PKI fixture: fixture replay' not in out or 'SIMULATED tone start' in out:
                raise ValueError('Consumed but unpublished fixture replayed')
            leaf.write_bytes(before+b'x')
            out=session('pki-ledger-init INITIALIZE PUBLIC FIXTURE\nnetworks\nmt\n'+inject('max_ui')+'tick\n')
            if 'fixture replay storage blocked' not in out or leaf.read_bytes()!=before+b'x': raise ValueError('Torn ledger must not reset or publish')
        print('Persistent public fixture ledger: explicit setup, restart, backup/restore, and torn-state rejection passed.')
        with tempfile.TemporaryDirectory(prefix='meshable-vault-') as td:
            root=Path(td); state=root/'state';state.mkdir();snapshot=root/'backup';snapshot.mkdir();restored=root/'restored';restored.mkdir()
            a=state/'meshable-vault-a.bin';b=state/'meshable-vault-b.bin'
            def vault_session(commands,where=state):
                return run([executable,'--state-dir',where],input=commands+'quit\n',capture_output=True,text=True).stdout
            out=vault_session('vault-open PUBLIC FIXTURE\nvault-edit mt 10\nvault-save\nvault-status\n')
            if a.exists() or b.exists() or 'Public vault: locked' not in out:raise ValueError('Missing vault implicitly created')
            out=vault_session('vault-init INITIALIZE PUBLIC VAULT\nvault-open WRONG\nvault-open PUBLIC FIXTURE\nvault-edit mt 11\nvault-edit mc 22\nvault-lock\nvault-status\nvault-save\nvault-lock\nvault-status\n')
            if 'generation 1 | MT fixture 11 | MC fixture 22 | unsaved' not in out or 'Public vault: locked' not in out or not a.exists() or not b.exists() or a.stat().st_size!=140 or b.stat().st_size!=140:raise ValueError('Explicit public vault lifecycle failed')
            before=(a.read_bytes(),b.read_bytes())
            out=vault_session('vault-open PUBLIC FIXTURE\nvault-status\nvault-edit mt 99\nvault-lock DISCARD PUBLIC EDITS\nvault-open PUBLIC FIXTURE\nvault-status\nvault-edit mc 99\nscreen-off\nwake\nvault-status\nvault-open PUBLIC FIXTURE\nnetworks\nmt\nvault-edit mt 33\nvault-save\nvault-status\n')
            if out.count('generation 2 | MT fixture 11 | MC fixture 22 | saved')!=2 or 'Public vault edits discarded on automatic lock' not in out or 'Public vault maintenance requires awake offline' not in out or out.count('Public vault automatically locked')!=2 or (a.read_bytes(),b.read_bytes())!=before or 'Queued #' in out or 'SIMULATED adapter accepted' in out:raise ValueError('Vault restart, discard, sleep or network isolation failed')
            backup(state,snapshot);restore(snapshot,restored)
            out=vault_session('vault-open PUBLIC FIXTURE\nvault-status\nvault-edit mt 44\nvault-save\nvault-status\n',restored)
            if 'generation 2 | MT fixture 11 | MC fixture 22 | saved' not in out or 'generation 3 | MT fixture 44 | MC fixture 22 | saved' not in out:raise ValueError('Vault backup/restore/save failed')
            b.write_bytes(before[1][:-1]);out=vault_session('vault-init INITIALIZE PUBLIC VAULT\nvault-open PUBLIC FIXTURE\nvault-status\nvault-edit mt 77\nvault-save\n')
            if 'Public vault: blocked' not in out or a.read_bytes()!=before[0] or b.read_bytes()!=before[1][:-1]:raise ValueError('Corrupt vault auto-repair or write')
        print('Public encrypted vault: explicit setup, staged edits, restart, lock, network/sleep gating, backup/restore and torn record rejection passed.')
        group = re.search(r'mc_group_vector\[\]="([0-9a-f]+)"', (ROOT/'firmware/tests/mc_group_vector.hpp').read_text()).group(1)
        invalid = group[:4]+('00' if group[4:6]!='00' else '01')+group[6:]
        commands = ('mc-group-fixture '+group+'\nnetworks\nmc\narchive-on\nsaver\nscreen-off\n'
                    'mc-group-fixture '+invalid+'\nmc-group-fixture '+group+'\ntick\nmc-group-fixture '+group+'\ntick\nwake\ninbox\nhistory\n'
                    'mc-group-schedule 100 3 Local: hello\nscreen-off\ntick\nadvance 100\ntick\nwake\n'
                    'mc-group-schedule 100 4 Stale: forbidden\nnetworks\nmt\nnetworks\nmc\nadvance 100\ntick\n'
                    'mc-group-schedule 0 5 Expired: forbidden\nadvance 5000\ntick\n'
                    'mc-group-schedule 100 6 Cancel: forbidden\nmc-group-cancel\nadvance 100\ntick\n'
                    'receive mc public-mc-fixture spoof\nhistory\nmc-group-status\nquit\n')
        out=run([executable],input=commands,capture_output=True,text=True).stdout
        expected=['MC group fixture blocked:', 'MC group fixture: wrong public channel',
                  'MC group fixture: group fixture replay', 'Archived RX MeshCore public-mc-fixture (unverified): Fixture: hello',
                  'Archived RX MeshCore public-mc-fixture (unverified): Local: hello', 'Public MC local loopback admitted #1 | 37 bytes; no RF',
                  'Public MC local loopback canceled on network transition', 'Public MC local loopback canceled or rejected',
                  'volatile | accepted 2/64 | local schedule empty']
        if (any(x not in out for x in expected) or out.count('accepted public group (sender unverified)')!=2 or
            out.count('SIMULATED tone start MeshCore accepted')!=2 or 'SIMULATED adapter accepted' in out or
            'Queued #' in out or 'forbidden' in out or 'spoof' in out):
            raise ValueError('MeshCore public group receive/scheduled loopback lifecycle failed')
        print('Public MeshCore group: active-network receive, replay, screen-off timed local loopback, archive, expiry and transition cancellation passed; no RF.')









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
            check_wire_inspector(binary(build, 'meshable_frame_inspector'))
            if args.profile == 'coverage':
                run([sys.executable, ROOT/'tools/coverage_report.py', build])
                run([sys.executable, ROOT/'tools/coverage_report.py', build, '--simulator'])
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
