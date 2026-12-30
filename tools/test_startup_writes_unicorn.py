#!/usr/bin/env python3
"""Run the startup probe through a simulated direct write with two synchronous submits."""
import json
import struct
import sys
from pathlib import Path

from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0,
                               UC_ARM_REG_R2, UC_ARM_REG_R3)
from test_class_pool_unicorn import Harness, HEAP_BASE, MODULE_BASE, TICK_PAGE

CLEAN = 0x1034bdac
WRITE = 0x104739c8
SUBMIT = 0x10518470
OTHER_RETURN = 0x10516a34
DATA_RETURN = 0x1051676a
ACTIVE = 0xc18117a8
TICK = TICK_PAGE + 8


class WriteHarness(Harness):
    def __init__(self, path):
        super().__init__(path)
        symbols = json.loads(Path(str(path) + '.json').read_text())['symbols']
        self.sym.update({k: MODULE_BASE + v for k, v in symbols.items()})
        for page in (0x10473000, 0x10516000, 0x10518000, 0xc1811000, 0x20012000, 0x20015000):
            self.uc.mem_map(page, 4096)
        self.write32(ACTIVE, 1)
        self.write32(TICK, 0xffff0000)
        self.write32(self.sym['rv_mxic_win'] + 18 * 4, 1)  # probe_done
        self.write32(self.sym['rv_mxic_orig_submit'], SUBMIT | 1)
        self.write32(self.sym['rv_write_trace_stage'], 3)
        self.write32(self.sym['rv_write_trace_ordinal'], 1)
        self.count = 0

    def submit(self, caller):
        self.uc.reg_write(UC_ARM_REG_R2, 0)
        self.uc.reg_write(UC_ARM_REG_R3, 0)
        self.uc.reg_write(UC_ARM_REG_LR, caller | 1)
        self.uc.reg_write(UC_ARM_REG_PC, self.sym['rv_mxic_submit_hook'])

    def _hook(self, uc, address, size, user_data):
        if address == CLEAN:
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif address == WRITE:
            self.resume = uc.reg_read(UC_ARM_REG_LR)
            self.write32(uc.reg_read(UC_ARM_REG_R3), uc.reg_read(UC_ARM_REG_R2))
            self.submit(OTHER_RETURN)
        elif address == SUBMIT:
            self.count += 1
            self.write32(TICK, self.read32(TICK) + (48000 if self.count % 2 else 96000))
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif address == OTHER_RETURN:
            self.submit(DATA_RETURN)
        elif address == DATA_RETURN:
            self.write32(ACTIVE, 0)
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, self.resume)
        else:
            super()._hook(uc, address, size, user_data)


def check_writes(path):
    h = WriteHarness(path)
    base = h.sym['rv_start_writes']
    for i in range(13):
        status = h.call('raw12_export_write', [1, HEAP_BASE, 4096])
        if status or h.read32(h.sym['rv_start_chunk']):
            raise AssertionError('write failed or probe pointer leaked')
        if i == 11:
            snapshot = h.uc.mem_read(base, 12 * 64)
    if h.count != 26 or h.uc.mem_read(base, 12 * 64) != snapshot:
        raise AssertionError('incorrect submit count or startup trace overwritten')
    for i, row in enumerate(struct.iter_unpack('<16I', snapshot)):
        expected = (3, 1, 4096 * i, 4096, (0xffff0000 + 144000 * i) & 0xffffffff,
                    144000, 1, 96000, 96000, 1, 48000, 48000, OTHER_RETURN, 0, int(i == 0), 0)
        if row != expected:
            raise AssertionError((i, row, expected))
    print(f'{path}: startup probe passed')


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit('Pass a startup probe Z62APP.BIN path')
    for module in sys.argv[1:]:
        check_writes(Path(module))
