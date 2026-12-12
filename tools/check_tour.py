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
    ('tx-hold', 'Hold outgoing queues without disconnecting', '/docs/messaging#tx-hold', (
        ('Queue and hold a message', 'networks\nmc\ncompose mc\nto peer\ntext Held example\nreview\nconfirm\noutbox\ntype p\npump', 'TX HOLD blocks new application admission on both networks; no attempt was made.'),
        ('Receive while held and screen off', 'screen-off\nreceive mc peer Incoming while held\ntick\nwake', 'The hold remains and the incoming message is retained; no radio proof.'),
        ('Open the resume review', 'type p', 'Keep held is selected first. Both queue counts and the active network are visible.'),
        ('Explicitly resume and inspect result', 'next\nselect\npump\ntype r', 'Only the queued ID is submitted to the synthetic adapter; acceptance is not delivery.'),
    ), 'Does TX HOLD guarantee radio silence?', 'No. It only stops new application queue admission.', 'Yes. It stops all adapter traffic.'),
    ('tx-results', 'Understand local send results', '/docs/messaging#tx-results', (
        ('Queue a synthetic message', 'networks\nmc\ncompose mc\nto peer\ntext Example\nreview\nconfirm\noutbox', 'The local ID is not a radio delivery receipt.'),
        ('Observe a busy deferral', 'tx-busy mc\npump', 'The item remains queued; no acceptance occurred.'),
        ('Inspect local acceptance', 'pump\ntype r', 'Adapter acceptance does not prove RF delivery.'),
        ('Return without replay', 'back', 'The queue is empty; viewing a result cannot resend.'),
    ), 'Does adapter acceptance prove the recipient got the message?', 'No. Delivery remains unknown.', 'Yes. It is a recipient ACK.'),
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
    ('contact', 'Save and find a local contact', '/docs/storage#sender-label', (
        ('Receive on two networks', 'receive mc same Trail message\nreceive mt same Other network\ninbox', 'The same raw address on two networks is not the same local contact.'),
        ('Open the label-only editor', 'dismiss\nprevious\nselect', 'Capture the exact selected network/address; only the label can be edited.'),
        ('Confirm the local label', 'type R\ntype o\ntype v\ntype e\ntype r\nconfirm', 'The label is in RAM; no verified identity or network action.'),
        ('Find by label', 'type R\ntype o', 'Only the MeshCore entry matches; the original address is still visible.'),
    ), 'Does a local label authenticate a sender?', 'No. It is unverified metadata for the exact network/address.', 'Yes. The label proves the sender’s identity.'),
    ('conversation', 'Find a contact and open retained conversation', '/docs/messaging#contact-conversation', (
        ('Filter local contacts', 'archive-on\nreceive mc same Trail message\nreceive mt same Other network\ncontact mc same Trail\ncontact mt same Other\ncontacts-view\ntype T\ntype r', 'Filter by local label, address or network. Identical addresses on different networks stay separate.'),
        ('Review the exact contact', 'confirm', 'Cancel is selected first. The raw network and address remain visible.'),
        ('Open retained conversation', 'next\nselect', 'Only the selected network and address appear. Queued history is not delivery evidence.'),
        ('Start an empty draft', 'confirm', 'The editor opens to the exact contact. Nothing is replayed, queued or saved.'),
    ), 'Does a conversation draft resend retained messages?', 'No. It starts with an empty body.', 'Yes. It resends the last queued message.'),
    ('selective-history', 'Retain a message without recording everything', '/docs/messaging#selective-history', (
        ('Review the selected inbox entry', 'receive mc same Keep this\nreceive mt same Other message\ninbox\ndraft-save-key', 'Keep inbox only is selected first; continuous recording remains off.'),
        ('Copy to RAM history', 'next\nselect\nhistory-view', 'The selected entry is copied with network and provenance; no SD save.'),
        ('Review one history entry', 'discard', 'Cancel is selected first. Discard here means a single reviewed row.'),
        ('Remove only the reviewed row', 'next\nconfirm', 'The loaded history is empty, while the inbox remains intact. Explicit save is separate.'),
    ), 'Does removing a RAM history row erase old journal slots?', 'No. Old slots and other copies are unaffected.', 'Yes. It securely erases every copy.'),
    ('adapter-reports', 'Inspect adapter reports without assuming delivery', '/docs/messaging#adapter-reports', (
        ('Track a synthetic submission', 'networks\nmc\ntx-track mc\ncompose mc\nto peer\ntext Example\nreview\nconfirm\npump\noutbox\ntype r', 'The adapter accepted the item; an independently correlated report is pending.'),
        ('Service a report while the screen is off', 'screen-off\ntx-report mc response\ntick\nwake', 'The report is retained after wake, but does not prove delivery.'),
        ('Reject a conflicting duplicate', 'tx-report mc timeout\ntick', 'The first matched observation remains unchanged; no new queue item is created.'),
        ('Return to the empty queue', 'back', 'Read-only observation never sends or replays a message.'),
    ), 'Does a synthetic adapter report establish radio delivery?', 'No. It is a local test observation only.', 'Yes. It proves recipient delivery.'),
    ('network-triage', 'Triage mixed-network messages without switching radio', '/docs/messaging#network-triage', (
        ('Start with both networks', 'archive-on\nreceive mt same MT message\nreceive mc same MC message\ninbox', 'Two messages remain in RAM, one on each network.'),
        ('Choose Meshtastic in Control Center', 'control-center\nprevious\nselect', 'The viewing filter changes without activating a radio.'),
        ('Browse MeshCore only', 'view-network', 'Only the MeshCore row is visible; both messages are retained.'),
        ('Open independently filtered history', 'history-view\nview-network', 'The history filter is independent; retained records are not delivery evidence.'),
    ), 'Does the viewing filter switch the active radio?', 'No. It changes only which local rows are visible.', 'Yes. It activates the selected network.'),
    ('contextual-reply', 'Keep replies bound to the conversation', '/docs/messaging#contextual-reply', (
        ('Choose a MeshCore sender', 'archive-on\nreceive mt same Other network\nreceive mc same Field check\ninbox\nview-network\nview-network', 'Same raw address, different network. Only MeshCore is visible.'),
        ('Compose with a fixed recipient', 'select\ntext On my way', 'The original network and address are fixed; only the body is editable.'),
        ('Review and queue locally', 'review\nconfirm', 'The exact inbox view returns. A queue item is not delivery.'),
        ('Visit conversation and start another draft', 'confirm\nconfirm\nconfirm', 'The retained conversation opens a blank locked draft, without replay.'),
    ), 'Does contextual reply change the active radio?', 'No. It captures the exact local recipient and queues only on explicit confirmation.', 'Yes. It activates the recipient network.'),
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
