import shutil
import tempfile
import unittest
from pathlib import Path
from research_sections import verify_sections, LEDGER
from verify_handoff import ROOT

class SectionTests(unittest.TestCase):
    def test_complete_inventory(self):
        total,focused=verify_sections(ROOT)
        self.assertGreater(total,300)
        self.assertGreater(focused,0)
        self.assertLessEqual(focused,total)

    def test_invalid_rows(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td)
            shutil.copytree(ROOT/'.uai',root/'.uai')
            shutil.copytree(ROOT/'docs/long-term-memory/research',root/'docs/long-term-memory/research')
            shutil.copytree(ROOT/'firmware',root/'firmware')
            shutil.copytree(ROOT/'tools',root/'tools',ignore=shutil.ignore_patterns('__pycache__'))
            shutil.copytree(ROOT/'backend',root/'backend',ignore=shutil.ignore_patterns('__pycache__'))
            p=root/LEDGER;s=p.read_text()
            line=next(l for l in s.splitlines() if l.startswith('| R') and 'triaged; semantic review pending' in l and 'requires independent verification' in l)
            count_line=next(l for l in s.splitlines() if l.startswith('| R01 | '))
            for bad in (s.replace(line+'\n',''),s+line+'\n',s.replace(count_line,count_line+'\n'+count_line),s.replace(line,line.replace(line.split(' | ')[4].split('/')[-1].split(')')[0], 'missing.uai')),s.replace(line,line.replace('requires independent verification','accepted constraint')),s.replace('[idf_sd_session.hpp](../../../firmware/','[idf_sd_session.hpp](../../../not-a-file/')):
                self.assertNotEqual(bad,s, "Fixture mutation must change the ledger")
                p.write_text(bad)
                with self.assertRaises(ValueError): verify_sections(root)
            p.write_text(s);verify_sections(root)

    def test_focused_memory_routes(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td)
            for name in ('.uai','docs/long-term-memory/research','firmware','tools','backend'):
                shutil.copytree(ROOT/name,root/name,ignore=shutil.ignore_patterns('__pycache__'))
            p=root/'.uai/architecture.uai'; original=p.read_text()
            line=next(l for l in original.splitlines() if l.startswith('- Section **R'))
            for changed in (original.replace(line+'\n',''), original.replace(line,line+'\n'+line), original.replace(line,line.replace('Requirement:', 'Changed:')), original.replace(line+'\n','').replace('## Focused engineering section guidance',line+'\n\n## Focused engineering section guidance')):
                self.assertNotEqual(changed,original)
                p.write_text(changed)
                with self.assertRaises(ValueError): verify_sections(root)
            p.write_text(original)
            registry=root/'docs/long-term-memory/research/distributed-research-map.md'; old=registry.read_text()
            row=next(l for l in old.splitlines() if l.startswith('| R06-S024 |'))
            registry.write_text(old.replace(row+'\n',''))
            with self.assertRaises(ValueError): verify_sections(root)
            registry.write_text(old)
            verify_sections(root)
