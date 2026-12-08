import tempfile
import shutil
import unittest
from pathlib import Path
from returned_research import verify_returned, RAW, MANIFEST, LEDGER, NAMES

ROOT = Path(__file__).resolve().parents[1]

class ReturnedResearchTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        shutil.copytree(ROOT/RAW,self.root/RAW)
        shutil.copytree(ROOT/'.uai',self.root/'.uai')
        for p in (MANIFEST,LEDGER):
            (self.root/p).parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(ROOT/p,self.root/p)

    def test_exact_inventory(self):
        paths, spans, figures, routes = verify_returned(self.root)
        self.assertEqual((len(paths),spans,figures,routes),(8,285,44,32))

    def test_modified_original(self):
        p=self.root/RAW/NAMES[0]
        p.write_bytes(p.read_bytes()+b'changed')
        with self.assertRaisesRegex(ValueError,'manifest'): verify_returned(self.root)

    def test_missing_original(self):
        (self.root/RAW/NAMES[1]).unlink()
        with self.assertRaisesRegex(ValueError,'inventory'): verify_returned(self.root)

    def test_stale_span(self):
        p=self.root/LEDGER
        p.write_text(p.read_text().replace('N01-S001','N01-S099',1))
        with self.assertRaisesRegex(ValueError,'section ledger'): verify_returned(self.root)

    def test_duplicate_owner(self):
        p=self.root/'.uai/style.uai'
        line=next(x for x in p.read_text().splitlines() if x.startswith('- **N01-Q01**'))
        p.write_text(p.read_text()+'\n'+line+'\n')
        with self.assertRaisesRegex(ValueError,'owner mismatch'): verify_returned(self.root)

    def test_missing_owner(self):
        p=self.root/'.uai/style.uai'
        p.write_text(p.read_text().replace('- **N01-Q01**','- removed',1))
        with self.assertRaisesRegex(ValueError,'owner inventory'): verify_returned(self.root)
