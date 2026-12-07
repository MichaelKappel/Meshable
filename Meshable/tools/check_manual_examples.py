"""Execute published manual's command blocks against the real host simulator.
No hardware, RF, network connection or real data. Use a disposable workspace.
"""
import argparse
from html.parser import HTMLParser
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


class Blocks(HTMLParser):
    def __init__(self, html):
        super().__init__(); self.active = False; self.blocks = []; self.feed(html)
    def handle_starttag(self, tag, attrs):
        if tag == 'pre': self.active = True; self.blocks.append('')
    def handle_endtag(self, tag):
        if tag == 'pre': self.active = False
    def handle_data(self, data):
        if self.active: self.blocks[-1] += data


def block(chapter, index):
    path = ROOT / 'backend/app/templates' / f'doc-{chapter}.html'
    return Blocks(path.read_text(encoding='utf-8')).blocks[index].strip()


def check(executable):
    with tempfile.TemporaryDirectory(prefix='meshable-manual-') as workspace:
        scenarios = (
            ('compose', block('messaging', 0), (), ('Queued #1 (not delivered)', 'Outcome #1: submitted; not delivered')),
            ('inbox', block('messaging', 1) + '\nback', (), ('Unread MT:1 MC:1', 'Meshtastic from peer: hello [Unread]')),
            ('paused draft', block('messaging', 2), (), ('Draft paused (RAM only)', 'Meshtastic from other: Incoming while paused', 'Draft MeshCore to peer', 'Keep this draft', 'Discard unsent RAM draft?', 'Keep draft (safe)')),
            ('saver', block('controls', 0), (), ('ENERGY SAVER ON | Screen off', 'Unread MT:1 MC:0')),
            ('workspace', block('storage', 1), ('--state-dir', workspace), ('Workspace saved and read back', 'History 1 | Contacts 1')),
        )
        for name, commands, args, expected in scenarios:
            result = subprocess.run([str(executable), *args], input=commands+'\nquit\n', text=True,
                                    capture_output=True, check=True, timeout=15)
            if 'Rejected or not due' in result.stdout or any(item not in result.stdout for item in expected):
                raise RuntimeError(f'Manual scenario {name} failed:\n{result.stdout}\n{result.stderr}')
            if name == 'paused draft' and ('Queued #' in result.stdout or 'SIMULATED adapter accepted' in result.stdout):
                raise RuntimeError('Paused draft scenario unexpectedly queued or submitted a message')
            print(f'{name}: published commands and expected observations passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('simulator', type=Path)
    check(parser.parse_args().simulator.resolve())
