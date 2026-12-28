# SPDX-License-Identifier: MIT
"""Make Rockchip's closed NAND module (3.0.36+) usable on a system that was started from an SD card.

NandInit() starts the NAND, then checks what the bootloader recorded as boot media. For SD (4 or 8) it
takes over the SD controller, which cuts a system running from SD off from its own disk. If the NAND
fails to start, it tries eMMC instead. Both jumps are replaced by no-ops, leaving the normal NAND path.

The module itself is not in this repository: extract it from Rabian's boot.img.
Usage: python patch_nand_module.py <rk30xxnand-3.0.36+.ko> <output>"""
import hashlib, struct, sys
src, out = sys.argv[1:3]
d = bytearray(open(src, 'rb').read())
if not hashlib.sha256(d).hexdigest().startswith('e64665e239db'): sys.exit('not the module this patch was made for')
sh, = struct.unpack_from('<I', d, 32); n, x = struct.unpack_from('<HH', d, 48)
S = [struct.unpack_from('<10I', d, sh + 40 * i) for i in range(n)]
name = lambda s: bytes(d[S[x][4] + s[0]:d.index(0, S[x][4] + s[0])]).decode()
text = next(s for s in S if name(s) == '.text')[4]
NOP = 0xE1A00000
for off, old, what in ((0x169C8, 0x0A000010, 'SD boot: beq'), (0x169D0, 0x1A00001F, 'NAND failed, try eMMC: bne')):
    got, = struct.unpack_from('<I', d, text + off)
    if got != old: sys.exit(f'unexpected instruction at {off:#x}: {got:#010x}')
    struct.pack_into('<I', d, text + off, NOP); print('removed', what, hex(off))
open(out, 'wb').write(d); print(hashlib.sha256(d).hexdigest())
