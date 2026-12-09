"""End-to-end public Meshtastic queue fixture checks; no RF or private data."""
import re
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
VECTORS = dict(re.findall(r'char (\w+)\[\]="([0-9a-f]+)"',
                          (ROOT/'firmware/tests/mt_direct_vectors.hpp').read_text()))
DEST = 'public-fixture-peer'
QUEUE = f'compose mt\nto {DEST}\ntext X\nreview\nconfirm\n'
START = 'networks\nmt\n'+QUEUE
ARM = 'tx-fixture 1 16909060\n'
VIEW = 'outbox\ntype r\nframe\n'


def rx(name):
    return 'pki-fixture '+VECTORS[name]+'\n'


def check(executable):
    def run(commands, expected=(), absent=(), counts=(), args=()):
        result = subprocess.run([str(executable), *args], input=commands+'quit\n', text=True,
                                capture_output=True, check=True, timeout=20)
        out = result.stdout
        if (any(x not in out for x in expected) or any(x in out for x in absent) or
                any(out.count(x) != n for x,n in counts)):
            raise AssertionError('Queued public fixture scenario failed:\n'+out+'\n'+result.stderr)
        return out
    forbidden = ('SIMULATED adapter accepted', 'SIMULATED tone start', 'Archived RX')
    encoded = 'Public MT encoded fixture: '+VECTORS['text_1']
    admitted = 'Public MT queue fixture admitted | local #1 | request 16909060'
    staged = 'Public MT queue fixture report staged; no delivery proof'
    awaiting = 'Awaiting public MT fixture routing'
    positive = 'Public MT fixture response; no delivery'
    negative = 'Public MT fixture negative response'
    timeout = 'Public MT fixture timeout; no replay'
    ended = 'Public MT fixture tracking ended; no replay'
    # Unarmed and wrong-network uses are definitively rejected, never fake success.
    run(START+'pump\n'+VIEW, ('Outcome #1: rejected',), forbidden+(encoded,admitted,staged,awaiting))
    run('networks\nmc\n'+QUEUE.replace('compose mt','compose mc')+'tx-fixture 1 16909060\npump\n'+VIEW,
        ('Outcome #1: rejected',), forbidden+(encoded,admitted,staged,awaiting))
    # Wrong request and mutated ciphertext cannot publish; exact positive response
    # arrives with the screen off; a conflicting authenticated duplicate is ignored.
    damaged = bytearray.fromhex(VECTORS['early']); damaged[16] ^= 1
    run(START+ARM+'pump\n'+VIEW+'screen-off\n'+rx('wrong')+'pki-fixture '+damaged.hex()+'\ntick\n'+rx('early')+'tick\n'+rx('match')+'tick\nwake\nframe\n'+rx('early')+'tick\nframe\n',
        (encoded, admitted, awaiting, positive, 'PKI fixture: authentication failed', 'PKI fixture: fixture replay'),
        forbidden+(negative,timeout), ((encoded,1),(admitted,1),(staged,1),(positive,2)))
    run(START+ARM+'pump\n'+rx('match')+'tick\n'+VIEW+'tx-report mt response\ntick\nframe\n',
        (encoded,admitted,negative), forbidden+(positive,timeout), ((staged,1),(negative,2)))
    # At exact expiry the timer wins, including an authenticated late response.
    run(START+ARM+'pump\n'+VIEW+'screen-off\nadvance 5000\n'+rx('early')+'tick\nwake\nframe\n',
        (awaiting,timeout), forbidden+(positive,negative), ((staged,1),))
    run(START+ARM+'pump\n'+VIEW+'tx-grant-change mt\n'+rx('match')+'tick\nframe\n',
        (ended,), forbidden+(positive,negative,timeout,staged))
    run(START+ARM+'pump\nnetworks\nmc\nnetworks\nmt\n'+rx('match')+'tick\n'+VIEW,
        (ended,), forbidden+(positive,negative,timeout,staged))
    # Explicitly modeled busy leaves the exact arm and queue available for one
    # later attempt. Definitive sink refusal and uncertain sink never retry.
    run(START+ARM+'tx-busy mt\npump\npump\n'+VIEW,
        ('Outcome #1: deferred',encoded,admitted,awaiting), forbidden, ((encoded,1),(admitted,1)))
    for fault,outcome in [('fixture-sink-reject','rejected'),('fixture-sink-uncertain','uncertain')]:
        run(START+ARM+fault+'\npump\npump\n'+VIEW,
            ('Outcome #1: '+outcome,), forbidden+(encoded,admitted,staged,awaiting))
    # A mounted owner must reserve IDs before publishing; no implicit fallback,
    # no reuse after rejection or restart, and replay ledger is separate.
    with tempfile.TemporaryDirectory(prefix='meshable-queued-fixture-') as root:
        args=('--state-dir',root)
        run(START+ARM+'pump\n'+VIEW, ('Outcome #1: rejected',), forbidden+(admitted,encoded),args=args)
        init='pki-ledger-init INITIALIZE PUBLIC FIXTURE\nmt-direct-id-init INITIALIZE PUBLIC OUTGOING\n'
        run(init+START+ARM+'pump\n'+rx('match')+'tick\n'+VIEW+'mt-direct-id-status\n',
            (encoded,admitted,negative,'highest 16909060 | reserved 1/64'), forbidden,args=args)
        run(START+ARM+'pump\n'+rx('match')+'tick\n'+VIEW+'mt-direct-id-status\n',
            ('Outcome #1: rejected','PKI fixture: fixture replay','highest 16909060 | reserved 1/64'), forbidden+(encoded,admitted,staged),args=args)
    print('Queued public MT fixture: positive/negative, malformed and duplicate ingress, deadline, grant/session retirement, busy/refusal/uncertainty, persistent no-reuse and no fallback passed.')


if __name__ == '__main__':
    if len(sys.argv)!=2:
        raise SystemExit('Usage: check_queued_fixture.py PATH_TO_HOST_PAGER_SIMULATOR')
    check(Path(sys.argv[1]).resolve())
