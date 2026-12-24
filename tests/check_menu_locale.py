"""Build subsets in a temporary folder and check the linked ARM binaries."""
import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from test_menu_locale import CATALOG, rows

BUILD = CATALOG.parents[1] / 'tools/build.py'
RAW = 'RAW EI CARD_AUTO CARD_A CARD_B MOV_OFF MOV_ON AUTO ON OFF'
CASES = {
    '--export-log': 'LOG',
    '--grid --no-module-config': 'GOLDEN OFF',
    '--battery-percent': 'BATTERY ON OFF',
    '--focal-length': 'FOCAL ON OFF',
    '--waveform': 'HIST GUIDE OFF',
    '--raw-menu-test': RAW,
    '--battery-percent --focal-length --grid --grid-2x2 --waveform':
        'FOCAL BATTERY HIST GUIDE GOLDEN ON OFF',
}


def check(image, keys):
    data = image.read_bytes()
    manifest = json.loads(image.with_suffix('.BIN.json').read_text())
    assert hashlib.sha256(data).hexdigest() == manifest['module_sha256']
    selected = [row for row in rows() if row[1] in keys]
    assert [row[1] for row in selected] == keys
    for col in (2, 3, 4):
        block = (''.join(item[col] for item in selected) + '\0').encode('utf-16le')
        assert block in data, keys
    for _, key, en, cn, tw in rows():
        if key not in keys:
            for value in (en, cn, tw):
                if not any(value in label for item in selected for label in item[2:]):
                    assert value.encode('utf-16le') not in data, (key, value)
    print(len(data), keys)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as folder:
        for i, (flags, keys) in enumerate(CASES.items()):
            image = Path(folder) / str(i) / 'Z62APP.BIN'
            subprocess.run([sys.executable, str(BUILD), '--menu-locale', *flags.split(),
                            '--output', str(image)], check=True, stdout=subprocess.DEVNULL)
            check(image, keys.split())
        if len(sys.argv) > 1:
            image = Path(sys.argv[1])
            config = json.loads(image.with_suffix('.BIN.json').read_text())['configuration']
            keys = ('FOCAL BATTERY ' + RAW.split(' ON')[0] + ' HIST GUIDE GOLDEN ON OFF').split()
            if config.get('export_log'):
                keys.append('LOG')
            check(image, keys)
