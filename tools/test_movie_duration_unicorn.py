#!/usr/bin/env python3
"""Exercise the module's duration hooks with synthetic C 1.70 two-card snapshots."""
import json
import re
import struct
import sys
from pathlib import Path

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0,
                               UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP)
from qemu_module_image import convert

BASE, STACK, STOP = 0xd1000000, 0x22000000, 0x11000000
UI, RECORD = 0xc296e2a0, 0xc296e658
PARENT, WRITER = 0xc1f59078, 0xc1f598c8
STOCK = 1799000
MOV_RATE = 18_000_000
RAW_RATE = ((3840 * 2160 * 3 // 2 * 37 // 64 + 64 + 4095) & ~4095) * 30000 // 1001
RESERVE, OVERHEAD = 8000000, 135000000 + 2 * 52428800
NATIVE = 0x1049261c
FORMAT, DIV = 0x10523e0a, 0x10439580
NOOP = {0x1045aafa, 0x104a83f2, 0x1035d1c0, 0x1035d1ba, 0x10459920, 0x1045a252}


def duration(free, rate):
    return min(359999, max(0, (free - RESERVE - OVERHEAD) // rate - 1)) * 1000


class Camera:
    def __init__(self, module):
        image, _ = convert(module.read_bytes(), BASE)
        meta = json.loads(Path(str(module) + '.json').read_text())
        self.sym = {k: BASE + v for k, v in meta['symbols'].items()}
        self.cpu = u = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
        u.mem_map(BASE, (len(image) + 4095) & ~4095)
        u.mem_write(BASE, image)
        u.mem_map(STACK, 65536)
        for page in {addr & ~4095 for addr in NOOP | {NATIVE, FORMAT, DIV, STOP, UI, RECORD,
                                                      PARENT, WRITER, 0xc18117a8, 0xc188ab68}}:
            u.mem_map(page, 4096)
        u.hook_add(UC_HOOK_CODE, self.native, begin=1, end=BASE-1)
        header = Path(__file__).resolve().parents[1] / 'z62_extensions/sdk/resource_ids.h'
        ids = dict(re.findall(r'#define Z62_CFG_KEY_RAW12_(\w+) (0x\w+?)u\b', header.read_text()))
        self.values = self.sym['z62_user_config_data'] + 16 + 512 * 4
        for i, key in enumerate(('ENABLE', 'VOLUME', 'SUPPRESS_MOV')):
            self.write(self.sym['z62_user_config_data'] + 16 + 4*i, int(ids[key], 16))
        self.write(self.sym['z62_user_config_state'], 2)

    def write(self, addr, n):
        self.cpu.mem_write(addr, struct.pack('<I', n))

    def read(self, addr):
        return struct.unpack('<I', self.cpu.mem_read(addr, 4))[0]

    def native(self, u, addr, size, _):
        r0, r1, r2, r3 = [u.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1,
                                                  UC_ARM_REG_R2, UC_ARM_REG_R3)]
        if addr == NATIVE:
            lo, hi = self.read(r0+8), self.read(r0+12)
            assert (hi << 32) + lo == self.mov_free - RESERVE
            assert self.read(r0+16) == self.mov_unit
            u.reg_write(UC_ARM_REG_R0, duration(self.mov_free, MOV_RATE))
        elif addr == FORMAT:
            u.mem_write(r1, struct.pack('<8I', 3840 | (2160 << 16), 30000, 1001,
                                        0, 0, MOV_RATE * 8, 0, 0))
        elif addr == DIV:
            n = ((r1 << 32) | r0) // ((r3 << 32) | r2)
            u.reg_write(UC_ARM_REG_R0, n & 0xffffffff)
            u.reg_write(UC_ARM_REG_R1, n >> 32)
        elif addr not in NOOP:
            raise AssertionError(f'unexpected external call {addr:#x}')
        u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))

    def call(self, name):
        u = self.cpu
        u.reg_write(UC_ARM_REG_R0, 1)
        u.reg_write(UC_ARM_REG_SP, STACK + 0xfff0)
        u.reg_write(UC_ARM_REG_LR, STOP | 1)
        u.emu_start(self.sym[name] | 1, STOP, count=100000)
        assert u.reg_read(UC_ARM_REG_PC) == STOP

    def check(self, name, expected, a, b, mov=1, zrv=1, suppress=False, raw=True,
              opened=None, current=STOCK, missing=None, special=False):
        self.mov_free = (a, b)[mov]
        self.mov_unit = 4096 << mov
        self.cpu.mem_write(self.values, struct.pack('<3I', raw, zrv, suppress))
        self.write(self.sym['rv_open'], int(opened is not None))
        self.write(self.sym['rv_open_volume'], opened or 0)
        for cfg in (UI, RECORD):
            self.write(cfg, 1)
            self.write(cfg+8, int(special))
            self.write(cfg+0x40, 1)
            self.write(cfg+0x88, mov)
            self.write(cfg+0x94, RESERVE)
            self.write(cfg+0xcc, 2)
            self.write(cfg+0xd0, current)
            for i, space in enumerate((a, b)):
                v = cfg+0x40+32*i
                self.write(v+8, 1 if missing == i else 5)
                self.cpu.mem_write(v+0x10, struct.pack('<Q', space))
                self.write(v+0x18, 4096 << i)
                self.write(v+0x1c, 1)
                self.write(v+0x20, 100)
        for task in (WRITER, PARENT):
            self.write(task+0x5c, current)
        self.call('movie_limit_ui')
        self.call('movie_limit_record')
        for cfg in (UI, RECORD):
            actual = self.read(cfg+0xd0)
            assert actual == min(59999000, expected), (name, 'UI', actual, expected)
        for task in (WRITER, PARENT):
            actual = self.read(task+0x5c)
            assert actual == expected, (name, 'writer', actual, expected)


def main(module):
    cam = Camera(module)
    a, b = 256_000_000_000, 64_000_000_000
    raw_a, raw_b = duration(a, RAW_RATE), duration(b, RAW_RATE)
    cam.check('CFB limits', raw_a, a, b)
    cam.check('reverse', raw_b, a, b, mov=0, zrv=2)
    cam.check('shared B', duration(b, MOV_RATE+RAW_RATE), a, b, zrv=2)
    cam.check('shared A', duration(a, MOV_RATE+RAW_RATE), a, b, mov=0)
    cam.check('auto A', raw_a, a, b, zrv=0)
    cam.check('auto B', raw_b, a, b, zrv=0, suppress=True, missing=0)
    cam.check('opened B', duration(b, MOV_RATE+RAW_RATE), a, b, zrv=0, opened=1)
    cam.check('RAW only with no MOV space', raw_a, a, RESERVE, suppress=True)
    cam.check('MOV volume not ready', STOCK, a, b, missing=1)
    cam.check('missing explicit A', STOCK, a, b, missing=0)
    cam.check('missing reserve', STOCK, RESERVE, b)
    cam.check('MOV only', duration(b, MOV_RATE), a, b, raw=False)
    cam.check('special mode', STOCK, a, b, special=True)
    small = 4_000_000_000
    native = duration(small, MOV_RATE)
    cam.check('SD limits', native, a, small)
    cam.check('short native', raw_b, b, 16_000_000_000,
              current=duration(16_000_000_000, MOV_RATE))
    cam.check('RAW only', raw_a, a, small, suppress=True, current=native)
    cam.check('independent limit', 60000, a, small, current=60000)
    cam.check('zero limit', 0, a, b, current=0)
    print(f'{module}: split-card duration tests passed')


if __name__ == '__main__':
    for arg in sys.argv[1:]:
        main(Path(arg))
