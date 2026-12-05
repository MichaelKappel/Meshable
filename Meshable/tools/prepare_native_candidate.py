"""Build and prepare one private compile-only ZIP; never access a device or publish."""
import argparse
import io
import os
import subprocess
import tempfile
from pathlib import Path
import sys
from zipfile import ZipFile, ZipInfo, ZIP_STORED
from build_native_idf import ROOT, build_probe
from native_flash_plan import stage
sys.path.insert(0, str(ROOT/'backend'))
from app.domain.candidate_review import inspect_bundle, bounded_file
from app.domain.flash_validation import NAMES, LIMIT


def prepare(work, evidence=None):
    work=Path(work).resolve()
    if not work.is_dir() or work.is_relative_to(ROOT) or any(work.iterdir()):
        raise ValueError('Use an existing empty private directory outside source')
    if os.name == "posix" and work.stat().st_mode & 0o077:
        raise ValueError("Restrict the private work directory to mode 700")
    if evidence is None:
        evidence=work/'evidence'; evidence.mkdir(mode=0o700)
        build_probe(evidence)
    else:
        evidence=Path(evidence).resolve()
        if work.is_relative_to(evidence) or evidence.is_relative_to(work):
            raise ValueError('Keep existing evidence separate from output')
    files=work/'files'; files.mkdir(mode=0o700)
    stage(evidence,files)
    stream=io.BytesIO()
    with ZipFile(stream,'w',ZIP_STORED) as z:
        for name in ('flash-plan.json',*NAMES):
            info=ZipInfo(name,date_time=(1980,1,1,0,0,0)); info.external_attr=0o100600<<16
            z.writestr(info,bounded_file(files/name,65536 if name=='flash-plan.json' else LIMIT))
    raw=stream.getvalue(); details=inspect_bundle(raw)
    output=work/'meshable-candidate.zip'
    fd,tmp=tempfile.mkstemp(prefix='.candidate-',dir=work)
    try:
        with os.fdopen(fd,'wb') as f:
            f.write(raw)
            f.flush()
            os.fsync(f.fileno())
        os.link(tmp,output)
    finally:
        os.unlink(tmp)
    print('Candidate SHA-256:',details['sha256'])
    print('Upload',output,'to /admin. Compile-only; NOT approved for flashing.')
    return output


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('work',type=Path,help='Existing empty private output directory')
    p.add_argument('--evidence',type=Path,help='Reuse a verified existing receipt instead of building')
    a=p.parse_args()
    try:prepare(a.work,a.evidence);return 0
    except (OSError,ValueError,TypeError,KeyError,AttributeError,subprocess.SubprocessError) as exc:
        print('Candidate preparation failed:',exc,file=sys.stderr);return 1

if __name__=='__main__':sys.exit(main())
