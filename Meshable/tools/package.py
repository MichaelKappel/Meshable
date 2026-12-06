"""Create separate private source and deployable website archives; no publishing."""
import argparse
import hashlib
from pathlib import Path
import re
from zipfile import ZipFile, ZIP_DEFLATED, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
SOURCE_FIXED = {'AGENTS.md', 'README.md', '.gitignore', '.gitattributes', 'CMakeLists.txt',
                'LICENSE', 'LICENSING.md', 'TRADEMARKS.md', 'CONTRIBUTING.md', 'GOVERNANCE.md',
                'SECURITY.md', 'COMPATIBILITY.md', 'THIRD_PARTY_NOTICES.md', 'CODE_OF_CONDUCT.md',
                'GITHUB-IMPORT.md', 'HANDOFF-PROMPT.md', '.github/workflows/ci.yml',
                '.github/workflows/embedded.yml'}
SOURCE_DIRS = {'firmware', 'simulator', 'backend', 'docs', '.uai', 'tools', 'agent-file-handoff'}
SOURCE_SUFFIXES = {'.md', '.uai', '.human', '.cpp', '.hpp', '.py', '.txt', '.css', '.html', '.js', '.ino', '.h'}
WEB_FIXED = {'START-HERE.md', 'DEPLOY.md', 'passenger_wsgi.py', 'requirements.txt', 'run.py', 'setup_admin.py', 'review_candidate.py'}
WEB_SUFFIXES = {'.py', '.css', '.html', '.js'}
SECRET_PATTERN = re.compile(rb'-----BEGIN [A-Z ]*PRIVATE KEY-----|(?:AKIA|ASIA)[A-Z0-9]{16}|gh[pousr]_[A-Za-z0-9]{30,}|(?:password|api[_-]?key|secret|token)\s*=\s*[\"\'][^\"\'\n]{8,}[\"\']', re.I)


def check_file(path):
    if path.is_symlink() or not path.resolve().is_relative_to(ROOT):
        raise ValueError(f'Unsafe file: {path}')
    data = path.read_bytes()
    from research_originals import reviewed_image_false_positive
    if any(not reviewed_image_false_positive(path.relative_to(ROOT), data, m) for m in SECRET_PATTERN.finditer(data)):
        raise ValueError(f'Potential credential in {path.relative_to(ROOT)}; review before packaging')
    return data


def source_files():
    for p in ROOT.rglob('*'):
        if p.is_symlink():
            raise ValueError(f'Unexpected symlink in source: {p.relative_to(ROOT)}')
        if not p.is_file():
            continue
        rel = p.relative_to(ROOT)
        if any(x in {'__pycache__', '.venv', '.git', '.pio', 'build', 'exports'} for x in rel.parts):
            continue
        if rel.as_posix() in SOURCE_FIXED or (rel.parts[0] in SOURCE_DIRS and (p.suffix in SOURCE_SUFFIXES or p.name == '.gitkeep' or rel.as_posix() == 'firmware/native-idf/sdkconfig.defaults')):
            # Only inert placeholders may be exported from active intake.
            if rel.parts[0] == 'agent-file-handoff' and (p.name != '.gitkeep' or p.stat().st_size):
                raise ValueError('Unprocessed intake cannot be packaged')
            yield p, 'meshable-os/' + rel.as_posix()
        else:
            raise ValueError(f'Unclassified source file, explicitly review before packaging: {rel}')


def web_files():
    base = ROOT/'backend'
    for name in sorted(WEB_FIXED):
        yield base/name, name
    for p in (base/'app').rglob('*'):
        if p.is_file() and p.suffix in WEB_SUFFIXES and '__pycache__' not in p.parts:
            yield p, p.relative_to(base).as_posix()


def write_zip(path, files):
    entries = sorted(files, key=lambda pair: pair[1])
    if not entries:
        raise ValueError('Empty archive')
    with ZipFile(path, 'w', ZIP_DEFLATED) as archive:
        for p, name in entries:
            # Fixed metadata makes identical content produce reproducible packages.
            info = ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            archive.writestr(info, check_file(p))
    with ZipFile(path) as archive:
        if archive.testzip() is not None:
            raise ValueError(f'Corrupt archive: {path}')
        if archive.namelist() != [name for _, name in entries]:
            raise ValueError('Archive listing mismatch')
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    from verify_handoff import verify
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    verify()
    output = args.output.resolve()
    if output.is_relative_to(ROOT):
        raise ValueError('Package into a directory outside the source root')
    output.mkdir(parents=True, exist_ok=True)
    artifacts = [('meshable-os-v0.1.50-uaix.zip', source_files()), ('meshable-web-v0.1.11-preview.zip', web_files())]
    checksums = []
    for name, files in artifacts:
        digest = write_zip(output/name, files)
        checksums.append(f'{digest}  {name}')
    (output/'SHA256SUMS.txt').write_text('\n'.join(checksums)+'\n', encoding='utf-8')
    print('\n'.join(checksums))


if __name__ == '__main__':
    main()
