"""Report unique executable production lines exercised by GCC host instrumentation.
Not target coverage, branch coverage, or a measurement of physical behavior.
"""
import json
from pathlib import Path
import subprocess
import sys
ROOT = Path(__file__).resolve().parents[1]


def collect(build):
    lines = {}
    notes = sorted(build.rglob('*.gcno'))
    if not notes:
        raise ValueError('No GCC coverage notes')
    for note in notes:
        result = subprocess.run(['gcov', '--json-format', '--stdout', str(note)],
                                check=True, capture_output=True, text=True, timeout=30)
        data = json.loads(result.stdout)
        cwd = Path(data['current_working_directory'])
        for file in data['files']:
            path = (cwd / file['file']).resolve()
            if not path.is_relative_to(ROOT):
                continue
            name = path.relative_to(ROOT).as_posix()
            if not name.startswith(('firmware/core/', 'firmware/boards/', 'firmware/native-idf/')):
                continue
            counts = lines.setdefault(name, {})
            for line in file['lines']:
                n = line['line_number']
                counts[n] = counts.get(n, False) or line['count'] > 0
    if not lines or not any(any(v.values()) for v in lines.values()):
        raise ValueError('Missing executed production coverage')
    return lines


def main():
    lines = collect(Path(sys.argv[1]).resolve())
    total = covered = 0
    for name, counts in sorted(lines.items()):
        if not counts:
            continue
        n, c = len(counts), sum(counts.values())
        total += n
        covered += c
        print(f'{c:5}/{n:<5} {c/n:7.2%} {name}')
    print(f'HOST PRODUCTION LINE COVERAGE: {covered}/{total} ({covered/total:.2%}); compiled lines only, not branch or target coverage')


if __name__ == '__main__':
    main()
