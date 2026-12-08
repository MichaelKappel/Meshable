"""Generate or verify the public tour against actual synthetic simulator output."""
import argparse
from pathlib import Path
import pprint
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / 'backend/app/tour_captures.py'
SCENARIOS = (
    ('home', 'Home and network selection', 'The home view exposes the network, inbox, power, storage and timer controls.', '/docs/getting-started', 'home'),
    ('review', 'Review a message', 'Review the exact destination and message before queueing. Nothing is sent in this example.', '/docs/messaging#compose', 'compose mt\nto demo-peer\ntext Hello from Meshable\nreview'),
    ('inbox', 'Browse your inbox', 'Synthetic messages from both networks retain separate unread counts and unverified sender status.', '/docs/messaging#inbox', 'receive mt demo-peer Hello\nreceive mc other Field check\ninbox'),
    ('draft', 'Pause and resume a draft', 'An unfinished draft stays in RAM while the rest of the home view remains accessible.', '/docs/messaging#pause-draft', 'compose mc\nto demo-peer\ntext Keep this draft\nback'),
    ('saver', 'Messaging-first Energy Saver', 'The simulator receives a synthetic message with the screen off and displays its unread count after wake.', '/docs/controls#saver', 'home\nsaver\nscreen-off\nreceive mt demo-peer Still here\ntick\nwake'),
    ('timer', 'Countdown timer', 'A local RAM-only countdown with independent mute and screen-off continuity. Not a safety alarm.', '/docs/controls#timer', 'timer'),
)


LESSONS = (
    ('draft', 'Keep an unfinished draft', '/docs/messaging#pause-draft', (
        ('Create a MeshCore draft', 'compose mc\nto demo-peer\ntext Keep this draft', 'The editor holds the destination and body in RAM.'),
        ('Pause without sending', 'back', 'Home offers Resume; the draft is not sent or saved.'),
        ('Resume the original draft', 'resume', 'The original network, destination and body are retained.'),
        ('Review before queueing', 'review', 'Review displays the destination and text. Stop before confirming.'),
    ), 'Does pausing a draft save it across reboot?', 'No. It remains in volatile RAM.', 'Yes. It is automatically saved to SD.'),
    ('inbox', 'Mark an inbox message read', '/docs/messaging#inbox', (
        ('Open a synthetic inbox', 'receive mt demo-peer Hello\nreceive mc other Field check\ninbox', 'Both networks have one unread message.'),
        ('Open local actions', 'dismiss', 'The review defaults to Keep; it does not immediately remove the message.'),
        ('Choose Mark read', 'next', 'Review the exact local action before selecting.'),
        ('Apply the local flag', 'select', 'The local unread count changes; no network receipt is sent.'),
    ), 'Does Mark read send a read receipt?', 'No. It changes the local RAM inbox only.', 'Yes. It acknowledges the sender over radio.'),
    ('edit-queued', 'Correct a queued message', '/docs/messaging#edit-queued', (
        ('Queue while offline', 'compose mc\nto demo-peer\ntext Correct this\nreview\nconfirm\noutbox', 'The item is still queued; no adapter accepted it.'),
        ('Review the exact queued ID', 'dismiss', 'Keep queued is selected by default. TX is not frozen by the review.'),
        ('Move into the RAM editor', 'next\nselect', 'The original queue ID is removed; network and body return to the editor.'),
        ('Correct and review again', 'text Corrected message\nreview', 'Stop before confirming. A new queue item requires explicit confirmation.'),
    ), 'Can this retract an already submitted message?', 'No. Only an exact still-queued ID can move to the RAM editor.', 'Yes. It recalls messages already accepted by the adapter.'),
    ('cleanup', 'Free inbox capacity without removing unread messages', '/docs/messaging#read-cleanup', (
        ('Receive two synthetic messages', 'receive mc peer old message\nreceive mt other unread arrival\ninbox', 'Both arrivals start unread.'),
        ('Mark just the selected message read', 'dismiss\nnext\nselect', 'Only the selected local flag changes.'),
        ('Review cleanup of read matches', 'discard', 'Keep all is selected by default; the count and current scope are shown.'),
        ('Remove the reviewed read set', 'next\nconfirm', 'The unread arrival remains. No archive mutation or network receipt occurs.'),
    ), 'Does cleanup erase an unread arrival or saved archive copy?', 'No. Only reviewed already-read RAM matches are removed.', 'Yes. Cleanup clears all stored messages.'),
    ('saver', 'Keep messaging active with screen off', '/docs/controls#saver', (
        ('Enable Energy Saver', 'home\nsaver', 'Saver is an explicit, reversible mode.'),
        ('Receive while the screen is off, then wake', 'screen-off\nreceive mt demo-peer Still here\ntick\nwake', 'After wake the unread count shows the synthetic arrival.'),
        ('Open the inbox', 'inbox', 'The message is available locally in the host simulator.'),
        ('Return home and disable Saver', 'back\nsaver', 'Normal mode returns without requiring a reboot.'),
    ), 'Does this prove physical battery savings or RF reception?', 'No. This is a synthetic host workflow.', 'Yes. It verifies the physical Pager.'),
)


def frame_for(executable, commands, key):
    result = subprocess.run([str(executable)], input=commands+'\nframe\nquit\n', text=True,
                            capture_output=True, check=True, timeout=15)
    if 'Rejected or not due' in result.stdout:
        raise ValueError('Tour commands were rejected: ' + key)
    start = result.stdout.rfind('meshable. |')
    if start < 0:
        raise ValueError('Missing simulator frame: ' + key)
    frame = result.stdout[start:].split('\n\nmeshable. [SIMULATION]', 1)[0].rstrip()
    if len(frame.splitlines()) != 14 or not frame.endswith('Screen on'):
        raise ValueError('Unexpected simulator frame: ' + key)
    return frame


def capture(executable):
    rows = []
    for key, title, desc, guide, commands in SCENARIOS:
        frame = frame_for(executable, commands, key)
        rows.append((key, title, desc, guide, commands+'\nframe', frame))
    lessons = []
    for key, title, guide, steps, question, correct, incorrect in LESSONS:
        cumulative = []
        frames = []
        for heading, commands, note in steps:
            cumulative.append(commands)
            frame = frame_for(executable, '\n'.join(cumulative), key + ':' + heading)
            frames.append((heading, commands+'\nframe', note, frame))
        lessons.append((key, title, guide, tuple(frames), question, correct, incorrect))
    return ('"""Recorded synthetic terminal frames; regenerate with tools/check_tour.py."""\n'
            'CAPTURES = ' + pprint.pformat(tuple(rows), width=100, sort_dicts=False) + '\nLESSON_CAPTURES = ' + pprint.pformat(tuple(lessons), width=100, sort_dicts=False) + '\n')


def check(executable, write=False):
    content = capture(executable)
    if write:
        OUTPUT.write_text(content, encoding='utf-8')
    elif OUTPUT.read_text(encoding='utf-8') != content:
        raise ValueError('Published tour differs from actual simulator captures')
    print(f'{len(SCENARIOS)} recorded interface screens and {sum(len(x[3]) for x in LESSONS)} guided checkpoints match the host simulator')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('simulator', type=Path)
    parser.add_argument('--write', action='store_true')
    args = parser.parse_args()
    check(args.simulator.resolve(), args.write)
