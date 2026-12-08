"""Validate the reviewed research topics in owning active records and the registry.
This checks routing/coverage, not the semantic truth of summaries or source claims.
"""
import re
from pathlib import Path
from urllib.parse import unquote

# Reviewed minimum topic coverage. Change this only with a documented review,
# not simply because a route or owning record was removed.
REQUIRED = {
    'architecture': ('R02-LOG', 'R02-RECORD', 'R03-ACTORS', 'R03-BUS', 'R03-I2C', 'R04-PINS', 'R04-DISPLAY', 'R04-KEYS', 'R04-AUDIO', 'R04-GNSS', 'R04-SENSORS', 'R05-POWER', 'R06-PROTOCOL', 'R06-SWITCH', 'R07-VAULT', 'R08-MANIFEST', 'R02-SCHEMA', 'R04-BUSES', 'R06-DATA', 'R08-PARTITION'),
    'coding-standards': ('R03-ISR', 'R03-BOUNDS', 'R07-ENTROPY', 'R03-RECOVERY'),
    'constraints': ('R01-SAFETY', 'R02-FALLBACK', 'R02-FORMAT', 'R04-CHARGER', 'R05-SCREEN', 'R06-REGION', 'R07-PRIVACY', 'R07-EFUSE', 'R04-SKU', 'R06-BRIDGE', 'R07-DEFAULTS'),
    'decisions': ('R02-FAT', 'R05-SLEEP', 'R06-MULTI'),
    'next-actions': ('R01-ROADMAP',),
    'operations': ('R02-MEDIA', 'R03-BUILD', 'R04-BOOT', 'R05-SUSPEND', 'R07-RECOVERY', 'R08-MATURITY', 'R08-CI', 'R08-RELEASE', 'R07-UPDATE', 'R08-ATTEST'),
    'risk-register': ('R02-BUSY', 'R04-RF', 'R04-EXPANSION', 'R05-BATT', 'R06-ACK', 'R07-THREAT'),
    'stack': ('R03-SDK', 'R03-MEMORY', 'R06-LICENSE', 'R08-PINS', 'R04-DEPS'),
    'style': ('R01-HUB', 'R01-INPUT', 'R01-LAYOUT', 'R01-FOCUS', 'R05-SAVER', 'R06-TRUST', 'R07-LOCK', 'R01-ACCESS'),
    'test-plan': ('R01-RENDER', 'R02-FAULT', 'R03-PERF', 'R04-BENCH', 'R05-ENERGY', 'R05-SOAK', 'R06-INTEROP', 'R07-SECURITY', 'R08-HIL', 'R08-DURABILITY', 'R08-QA'),
}
ROW = re.compile(r'^\| (R\d\d-[A-Z0-9]+) \| \[([^\]]+)\]\(\.\./\.\./\.\./\.uai/([^/)]+)\.uai#research-backed-domain-guidance\) \| (accepted-direction|proposal|open|conflict) \| \[Report\]\((raw/[^)#]+#[^)]*)\) \|$', re.M)
ITEM = re.compile(r'^- \*\*(R\d\d-[A-Z0-9]+)\*\* \((accepted-direction|proposal|open|conflict)\): (.+?) \[Original section\]\(([^)#]+#[^)]*)\)\.$', re.M)


def verify_routes(root, slugger):
    root = Path(root).resolve()
    research = root/'docs/long-term-memory/research'
    original_map = dict(re.findall(r'^\| (R\d\d) \| ([^|/\\]+\.md) \|', (research/'originals-manifest.md').read_text(), re.M))
    registry = (research/'distributed-research-map.md').read_text()
    entries = ROW.findall(registry)
    expected = {rid: owner for owner, ids in REQUIRED.items() for rid in ids}
    if len(entries) != len(expected) or {e[0] for e in entries} != set(expected):
        raise ValueError('Research route registry missing or duplicate required topics')
    found = {}
    for p in (root/'.uai').glob('*.uai'):
        text = p.read_text()
        for rid, state, summary, link in ITEM.findall(text):
            if rid in found or expected.get(rid) != p.stem or len(summary.strip()) < 35:
                raise ValueError(f'Research route missing substance, misplaced or duplicate: {rid}')
            target, anchor = link.split('#', 1)
            path = (p.parent/unquote(target)).resolve()
            if path != research/'raw'/original_map[rid[:3]] or anchor not in slugger(path.read_text()):
                raise ValueError(f'Research route not linked to its original section: {rid}')
            found[rid] = (p.stem, state, path, anchor)
    if set(found) != set(expected):
        raise ValueError('Research route missing from active memory')
    for rid, label, owner, state, link in entries:
        target, anchor = link.split('#', 1)
        if label != owner or found[rid] != (owner, state, (research/unquote(target)).resolve(), anchor):
            raise ValueError(f'Research registry and active record disagree: {rid}')
    return len(found), len(REQUIRED)
