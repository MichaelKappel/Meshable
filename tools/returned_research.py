"""Structural intake gate for N01–N08. Never certifies research truth."""
import hashlib
import re
from pathlib import Path
from urllib.parse import quote

RAW = Path('docs/research-reports')
BASE = Path('docs/long-term-memory/research')
MANIFEST = BASE / 'returned-reports-integration.md'
LEDGER = BASE / 'returned-reports-section-ledger.txt'
NAMES = ('Meshable OS Handheld UX Design.md', 'Meshable OS Product Roadmap Research.md',
         'MeshCore, Meshtastic, Radio Policy.md', 'Meshable OS Build and Portability.md',
         'Meshable OS Low-Power Runtime.md', 'SD-First Storage Security Architecture.md',
         'Embedded QA and Memory Integrity.md', 'Meshable Website and Installer Design.md')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sections(data):
    lines = data.splitlines(keepends=True)
    starts = [i for i, line in enumerate(lines) if re.match(rb'^#{1,6} +', line)]
    if not starts or starts[0] != 0:
        raise ValueError('Returned report missing initial heading')
    return [(a+1, b, lines[a].decode('utf-8').strip(), digest(b''.join(lines[a:b])))
            for a, b in zip(starts, starts[1:]+[len(lines)])]


def verify_returned(root):
    root = Path(root)
    raw = root / RAW
    paths = {raw/name for name in NAMES}
    if raw.is_symlink() or not raw.is_dir() or set(raw.iterdir()) != paths:
        raise ValueError('Returned report inventory mismatch')
    manifest = (root/MANIFEST).read_text(encoding='utf-8')
    expected_rows = []
    expected_spans = ['Stable ID\tStart line\tEnd line\tSHA256 of exact span\tHeading']
    section_map = {}
    figures = 0
    for i, name in enumerate(NAMES, 1):
        path = raw/name
        if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(root.resolve()):
            raise ValueError('Unsafe returned original')
        data = path.read_bytes()
        rid = f'N{i:02}'
        spans = sections(data)
        count = len(re.findall(rb'data:image/[^;]+;base64,', data))
        figures += count
        expected_rows.append(f'| {rid} | [{name}](../../research-reports/{quote(name)}) | {len(data)} | {count} | {len(spans)} | `{digest(data)}` |')
        for j, (a,b,h,sha) in enumerate(spans, 1):
            sid = f'{rid}-S{j:03}'
            expected_spans.append(f'{sid}\t{a}\t{b}\t{sha}\t{h}')
            slug = re.sub(r'[^\w -]', '', h.lstrip('#').strip().lower()).replace(' ', '-')
            section_map[sid] = (a,b,quote(name)+'#'+slug)
    if re.findall(r'^\| N\d\d \| .*$',manifest,re.M) != expected_rows:
        raise ValueError('Returned report manifest bytes/count/hash mismatch')
    if (root/LEDGER).read_text(encoding='utf-8') != '\n'.join(expected_spans)+'\n':
        raise ValueError('Returned report section ledger mismatch')
    routes = re.findall(r'^\| (N\d\d-Q\d\d) \| (N\d\d-S\d{3}) \| (\d+)–(\d+) \| \[([\w-]+)\]\(../../../\.uai/\5\.uai#returned-research-strategies\) \| \[Source\]\(../../research-reports/([^)]+)\) \|$',manifest,re.M)
    wanted = [f'N{i:02}-Q{j:02}' for i in range(1,9) for j in range(1,5)]
    if [r[0] for r in routes] != wanted:
        raise ValueError('Returned research route inventory mismatch')
    owners = {}
    for path in (root/'.uai').glob('*.uai'):
        for line in path.read_text(encoding='utf-8').splitlines():
            m = re.match(r'^- \*\*(N\d\d-Q\d\d)\*\* ',line)
            if m:
                owners.setdefault(m[1],[]).append((path.stem,line))
    if set(owners) != set(wanted):
        raise ValueError('Returned research owner inventory mismatch')
    for rid,sid,a,b,owner,source in routes:
        if rid[:3] != sid[:3] or section_map.get(sid) != (int(a),int(b),source):
            raise ValueError('Returned route source mismatch: '+rid)
        entries = owners[rid]
        if len(entries) != 1 or entries[0][0] != owner or f'({sid}, lines {a}–{b};' not in entries[0][1] or f'[Original section](../docs/research-reports/{source})' not in entries[0][1] or ' Acceptance: ' not in entries[0][1]:
            raise ValueError('Returned route owner mismatch: '+rid)
    return paths, len(section_map), figures, len(routes)
