"""Verify the separate H01–H10 hardware intake, not semantic comprehension."""
import hashlib
import re
from pathlib import Path
from urllib.parse import quote

BASE = Path('docs/long-term-memory/research')
RAW = BASE/'raw-hardware'
MANIFEST = BASE/'hardware-originals-manifest.md'
LEDGER = BASE/'hardware-section-ledger.md'
REGISTRY = BASE/'distributed-research-map.md'
NAMES = (
    'LILYGO T-Lora Pager LR1121 Analysis.md',
    'LILYGO T-Deck Plus Technical Analysis.md',
    'LILYGO T-Deck Max Analysis.md',
    'LILYGO T-Watch Ultra Technical Analysis.md',
    'Heltec LoRa V4 Touchscreen Kit.md',
    'ESP32 LoRa V4 Technical Analysis.md',
    'Elecrow ThinkNode M5 Technical Analysis.md',
    'SenseCAP T1000-E Technical Analysis.md',
    'Global LoRa Hardware Selection Guide.md',
    'LoRa Regional Frequency Plans.md',
)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def inventory(root):
    entries = {}
    originals = []
    for n,name in enumerate(NAMES,1):
        rid=f'H{n:02}'
        p=root/RAW/name
        if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()):
            raise ValueError('Unsafe hardware original: '+name)
        data=p.read_bytes()
        figures=len(re.findall(rb'^\[image\d+\]: <data:image/png;base64,',data,re.M))
        originals.append((rid,name,len(data),figures,sha(data)))
        lines=data.decode('utf-8').splitlines()
        heads=[(i,m[1]) for i,line in enumerate(lines) if (m:=re.match(r'^#{1,6}\s+(.+)$',line))]
        if not heads or heads[0][0]!=0:
            raise ValueError('Uninventoried hardware preamble: '+name)
        for k,(start,title) in enumerate(heads):
            end=heads[k+1][0] if k+1<len(heads) else len(lines)
            anchor=re.sub(r'[^\w -]','',title.strip().lower()).replace(' ','-')
            entries[f'{rid}-S{k+1:03}']=(f'{start+1}-{end}',sha('\n'.join(lines[start:end]).encode()),'raw-hardware/'+quote(name)+'#'+anchor,title)
    return originals,entries

# Minimum reviewed routes retained as an explicit review baseline. A future
# demotion/removal must be a deliberate source change with a recorded rationale.
REQUIRED_FOCUSED = frozenset("""
H01-S002 H01-S004 H01-S008 H01-S018 H01-S024
H02-S003 H02-S004 H02-S016 H02-S021
H03-S003 H03-S004 H03-S013 H03-S030
H04-S003 H04-S005 H04-S016 H04-S030
H05-S004 H05-S024 H05-S029 H05-S032
H06-S005 H06-S018 H06-S028 H06-S040
H07-S003 H07-S004 H07-S013 H07-S016
H08-S013 H08-S015 H08-S020 H08-S029
H09-S006 H09-S015 H09-S041 H09-S047
H10-S001 H10-S002 H10-S003 H10-S004 H10-S005 H10-S006 H10-S007 H10-S008 H10-S009 H10-S010 H10-S011 H10-S012 H10-S013 H10-S014 H10-S015 H10-S016 H10-S017 H10-S018
""".split())
ROUTE_HEADING = '## Hardware research-backed guidance'
ROUTE_PATTERN = re.compile(r'^- \*\*(H\d\d-S\d+)\*\* ', re.M)


def verify_memory_routes(root, expected):
    """Require each reviewed hardware claim in exactly its owning typed record."""
    if not REQUIRED_FOCUSED <= set(expected):
        raise ValueError('Previously focused hardware section demoted or missing')
    found = set()
    for p in (root/'.uai').glob('*.uai'):
        text = p.read_text()
        for line in text.splitlines():
            m = ROUTE_PATTERN.match(line)
            if not m:
                continue
            ident = m[1]
            if ident in found or expected.get(ident) != (p.stem, line):
                raise ValueError('Hardware memory route mismatched, duplicate or misplaced: '+ident)
            found.add(ident)
        # Require each owning route under the named section, not elsewhere.
        own = {ident: line for ident,(owner,line) in expected.items() if owner==p.stem}
        if own:
            if text.count(ROUTE_HEADING+'\n') != 1:
                raise ValueError('Missing or duplicate hardware route heading: '+p.stem)
            block = text.split(ROUTE_HEADING+'\n',1)[1].split('\n## ',1)[0]
            if any(line not in block.splitlines() for line in own.values()):
                raise ValueError('Hardware route outside owning section: '+p.stem)
    if found != set(expected):
        raise ValueError('Missing hardware memory route: '+', '.join(sorted(set(expected)-found)))


def verify_hardware(root):
    root=Path(root)
    if (root/RAW).is_symlink() or set(p.name for p in (root/RAW).iterdir())!=set(NAMES):
        raise ValueError('Hardware research inventory differs')
    originals,entries=inventory(root)
    if originals[-1] != ('H10', NAMES[-1], 592789, 6, '983368846626533c18efdaed64691de20af75cf99971e12df81f60a3c56f49dc'):
        raise ValueError('H10 immutable original digest mismatch')
    declared=re.findall(r'^\| (H\d\d) \| ([^|]+) \| (\d+) \| (\d+) \| `([a-f0-9]{64})` \|$',(root/MANIFEST).read_text(),re.M)
    if declared!=[(a,b,str(c),str(d),e) for a,b,c,d,e in originals]:
        raise ValueError('Hardware original digest or metadata mismatch')
    # Review baseline includes source, owner, claim, requirement, component and review state.
    h10_rows=[line for line in (root/LEDGER).read_text().splitlines() if line.startswith('| H10-S')]
    if sha(('\n'.join(h10_rows)+'\n').encode()) != '6cbb54689f7e1cfede95966a5ed641ea466b81e67da44f0031b78b900d76ee2d':
        raise ValueError('H10 focused review baseline changed')
    rows={}; expected_routes={}; expected_registry=[]; counts={a:[0,0] for a,*_ in originals}
    for line in (root/LEDGER).read_text().splitlines():
        if not re.match(r'^\| H\d\d-S\d+ \|',line):continue
        c=[x.strip() for x in line.strip('|').split('|')]
        if len(c)!=12:raise ValueError('Hardware section field count')
        ident,span,digest,link,owner,knowledge,versions,evidence,disposition,requirement,component,review=c
        if ident in rows or ident not in entries:raise ValueError('Hardware section unknown/duplicate')
        a,b,d,_=entries[ident]
        if (span,digest,link)!=(a,b,f'[Original]({d})'):raise ValueError('Hardware section source mismatch')
        m=re.fullmatch(r'\[([a-z-]+)\]\(\.\./\.\./\.\./\.uai/\1\.uai(#[a-z-]+)?\)',owner)
        if not m or not (root/'.uai'/f'{m[1]}.uai').is_file():raise ValueError('Hardware section owner missing')
        if not all((knowledge,versions,evidence,requirement,component)):raise ValueError('Incomplete hardware section')
        if review not in ('triaged; semantic review pending','focused review; remaining claims pending'):raise ValueError('Invalid hardware review state')
        if review.startswith('triaged') and disposition!='requires independent verification':raise ValueError('Hardware triage promoted')
        if not review.startswith('triaged') and disposition not in ('accepted constraint','conflicting evidence','requires independent verification','implemented and host-tested','informational; not authority'):raise ValueError('Invalid hardware disposition')
        if component!='unassigned':
            match=re.fullmatch(r'\[([^]]+)\]\(\.\./\.\./\.\./([^()]+)\)',component)
            if not match or not (root/match[2]).is_file() or not (root/match[2]).resolve().is_relative_to(root.resolve()):raise ValueError('Invalid hardware component')
        if review.startswith('focused'):
            if m[2]!='#hardware-research-backed-guidance':raise ValueError('Focused hardware owner lacks deep link')
            expected_registry.append(f'| {ident} | {owner} | {disposition} | {link} |')
            expected_routes[ident]=(m[1],f'- **{ident}** ({disposition}): {knowledge} Requirement: {requirement} [Original section](../docs/long-term-memory/research/{d}).')
        elif m[2]:raise ValueError('Triaged hardware span must not claim a reviewed route')
        rows[ident]=review;counts[ident[:3]][0]+=1;counts[ident[:3]][1]+=review.startswith('focused')
    if set(rows)!=set(entries):raise ValueError('Missing hardware section coverage')
    totals=re.findall(r'^\| (H\d\d) \| (\d+) \| (\d+) \| (\d+) \|$',(root/LEDGER).read_text(),re.M)
    if totals!=[(k,str(n),str(f),str(n-f)) for k,(n,f) in counts.items()]:raise ValueError('Stale hardware review counts')
    verify_memory_routes(root, expected_routes)
    registry=(root/REGISTRY).read_text()
    header='## Focused hardware memory routes'
    if registry.count(header+'\n')!=1:
        raise ValueError('Hardware crosswalk heading missing or duplicate')
    actual_registry=re.findall(r'^\| H\d\d-S\d+ \|.*$',registry,re.M)
    block=registry.split(header+'\n',1)[1].split('\n## ',1)[0]
    if actual_registry!=expected_registry or any(line not in block.splitlines() for line in actual_registry):
        raise ValueError('Hardware crosswalk differs from focused ledger')
    return {root/RAW/n for n in NAMES},len(rows),sum(x[1] for x in counts.values()),sum(x[3] for x in originals)
