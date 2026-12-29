"""Build locale subsets in a temporary folder and check the linked ARM binaries.

Runs the preprocessor over menu_labels.def with each build's own defines, so the
expected label list always matches the guards for that configuration.
"""
import hashlib
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / 'z62_extensions' / 'sdk'
BUILD = ROOT / 'z62_extensions' / 'tools' / 'build.py'
CASES = (
    '--raw12-video',
    '--raw-menu-test',
    '--grid --no-module-config',
    '--battery-percent',
    '--focal-length',
    '--waveform',
    '--battery-percent --grid --grid-2x2 --waveform',
    '--profile release',
)


ROW = re.compile(r'LABEL\((\d{2}),([A-Z0-9_]+),"([^"]*)","([^"]*)","([^"]*)"\)')


def parse_label(line):
    match = ROW.fullmatch(line)
    if match is None:
        raise AssertionError(f'unparsable catalog row: {line}')
    return match.groups()


def all_rows():
    return [parse_label(line) for line in
            (SDK / 'menu_labels.def').read_text(encoding='utf-8').splitlines()
            if line.startswith('LABEL(')]


def selected(manifest):
    args = ['clang', '-E', '-x', 'c', '-I', str(SDK)]
    args += [f'-D{define}' for define in manifest['defines']]
    args.append('-')
    result = subprocess.run(args, input='#include "menu_labels.def"\n',
                            text=True, capture_output=True, check=True)
    return [parse_label(line) for line in result.stdout.splitlines()
            if line.startswith('LABEL(')]


def check(image, manifest):
    data = image.read_bytes()
    assert hashlib.sha256(data).hexdigest() == manifest['module_sha256']
    items = selected(manifest)
    assert items, 'no labels selected'
    for column in (2, 3, 4):
        block = (''.join(item[column] for item in items) + '\0').encode('utf-16le')
        assert block in data, column
    keys = {item[1] for item in items}
    labels = [label for item in items for label in item[2:]]
    for number, key, en, cn, tw in all_rows():
        if key in keys:
            continue
        for value in (en, cn, tw):
            if not value or any(value in label for label in labels):
                continue
            assert value.encode('utf-16le') not in data, (key, value)
    return len(items)


def main():
    with tempfile.TemporaryDirectory() as folder:
        for index, flags in enumerate(CASES):
            image = Path(folder) / str(index) / 'Z62APP.BIN'
            subprocess.run([sys.executable, str(BUILD), '--menu-locale', *flags.split(),
                            '--output', str(image)], check=True, stdout=subprocess.DEVNULL)
            manifest = json.loads(image.with_suffix('.BIN.json').read_text(encoding='utf-8'))
            print(len(image.read_bytes()), flags, check(image, manifest))
        if len(sys.argv) > 1:
            image = Path(sys.argv[1])
            manifest = json.loads(image.with_suffix('.BIN.json').read_text(encoding='utf-8'))
            print(len(image.read_bytes()), str(image), check(image, manifest))


if __name__ == '__main__':
    main()
