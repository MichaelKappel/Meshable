"""Report unique executable production lines exercised by GCC host instrumentation.
Not target coverage, branch coverage, or a measurement of physical behavior.
"""
import argparse
import json
from pathlib import Path
import subprocess
ROOT = Path(__file__).resolve().parents[1]


def collect(build, prefixes=('firmware/core/', 'firmware/boards/', 'firmware/native-idf/')):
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
            if not name.startswith(prefixes):
                continue
            counts = lines.setdefault(name, {})
            for line in file['lines']:
                n = line['line_number']
                counts[n] = counts.get(n, False) or line['count'] > 0
    if not lines or not any(any(v.values()) for v in lines.values()):
        raise ValueError('Missing executed production coverage')
    return lines


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build',type=Path)
    parser.add_argument('--simulator',action='store_true',help='Separate Linux host-only simulator production metric')
    args=parser.parse_args()
    lines = collect(args.build.resolve(), ('simulator/',)) if args.simulator else collect(args.build.resolve())
    total = covered = 0
    for name, counts in sorted(lines.items()):
        if not counts:
            continue
        n, c = len(counts), sum(counts.values())
        total += n
        covered += c
        print(f'{c:5}/{n:<5} {c/n:7.2%} {name}')
    label='HOST SIMULATOR LINE COVERAGE' if args.simulator else 'HOST PRODUCTION LINE COVERAGE'
    print(f'{label}: {covered}/{total} ({covered/total:.2%}); compiled lines only, not branch or target coverage')


if __name__ == '__main__':
    main()
