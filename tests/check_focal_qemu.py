"""QEMU LCD smoke test. Preload a RAM config, leaving the module and card untouched."""
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

here = Path(__file__).resolve().parent
root = here.parent
qemu = Path(sys.argv[1]).resolve()
if Path(sys.argv[2]).name != sys.argv[2] or sys.argv[2] in ('', '..'):
    raise SystemExit('Provide a new QEMU output directory name')
out = qemu / 'out' / sys.argv[2]
out.mkdir(exist_ok=False)
module = root / 'artifacts/focal-full/Z62APP.BIN'
manifest = json.loads(module.with_suffix('.BIN.json').read_text())
subprocess.run([sys.executable, root / 'tools/qemu_module_image.py', module,
                '--output', out / 'mod'], check=True)
loader = json.loads((out / 'mod/loader.json').read_text())
symbols = manifest['symbols']
with (out / 'mod/module.ram').open('r+b') as f:
    # Mark the shared config as loaded. Put FOC1=1 in the first of 512 slots.
    for key, offset, value in [('z62_user_config_state', 0, 2),
                               ('z62_user_config_data', 16, 0x464f4331),
                               ('z62_user_config_data', 2064, 1)]:
        f.seek(symbols[key] + offset)
        f.write(struct.pack('<I', value))
args = ['bash', 'scripts/emu/run_emulator.sh', 'none', str(out), '--poke-before-at', '14']
for spec in loader['load_before']:
    args.extend(['--load-before', spec])
args.extend(['--late-call', '15:' + loader['late_call']])
times = (18, 22, 26, 29, 32, 36)
for t in times:
    for name in ['focal_on', 'focal_object', 'sampled_type', 'sampled_focal', 'focal_value', 'module_config_installed', 'portrait_live_probe_calls']:
        address = loader['load_address'] + symbols[name]
        args.extend(['--snap', f'{t}:{address:#x}:4:{out}/{name}{t}.bin'])
    for addr, size, key in [(0xc18213d0, 96, 'widget'), (0xc253dab8, 4, 'mode'),
                            (0xc202bf40, 480, 'snap'), (0x201464c0, 4, 'alpha')]:
        args.extend(['--snap', f'{t}:{addr:#x}:{size}:{out}/{key}{t}.bin'])
env = dict(os.environ, QEMU=str(qemu / 'out/bin/qemu-system-arm'), HANDOVER='27',
           Z6II_KEYS='d@19,v@23,r@27,r@33')
subprocess.run(args, cwd=qemu, env=env, check=True)
previous = 0
for t in times:
    def read(key):
        return (out / f'{key}{t}.bin').read_bytes()
    def word(key):
        return int.from_bytes(read(key), 'little')
    widget = read('widget')
    print(t, word('mode'), read('snap')[0x1a7], word('sampled_type'),
          word('sampled_focal'), word('focal_value'), widget[1])
    assert word('module_config_installed') and word('focal_on')
    assert word('portrait_live_probe_calls') > previous
    previous = word('portrait_live_probe_calls')
    assert widget[0x58] == 1 and struct.unpack_from('<I', widget, 0x5c)[0] == 0xc18213d0
    assert not word('sampled_type') and not word('focal_object') and not word('focal_value')
    if t in (29, 32):
        assert word('mode') == 1 and read('snap')[0x1a7] == 2
