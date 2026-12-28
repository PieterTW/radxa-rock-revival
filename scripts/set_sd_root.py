# SPDX-License-Identifier: MIT
"""Change root= in a Rockchip parameter block (PARM + length + text + rkcrc).
Usage: python set_sd_root.py <parameter area> <old root> <new root> <output>"""
import struct, sys
def rkcrc(b, c=0):
    for x in b:
        c ^= x << 24
        for _ in range(8): c = ((c << 1) ^ 0x04C10DB7 if c & 0x80000000 else c << 1) & 0xFFFFFFFF
    return c
src, old, new, out = sys.argv[1:5]; d = bytearray(open(src, 'rb').read()); n = 0
assert len(old) == len(new), 'keep the same length'
for o in range(0, len(d) - 8, 512):
    if d[o:o+4] != b'PARM': continue
    ln, = struct.unpack_from('<I', d, o + 4); t = bytes(d[o+8:o+8+ln]); c, = struct.unpack_from('<I', d, o + 8 + ln)
    good = rkcrc(t) == c; print(f'copy at sector +{o//512:#x}, {ln} bytes, checksum', 'ok' if good else 'BAD', t.count(b'root=' + old.encode() + b' '))
    if not good: continue
    assert t.count(b'root=' + old.encode() + b' ') == 1
    t = t.replace(b'root=' + old.encode() + b' ', b'root=' + new.encode() + b' ')
    d[o+8:o+8+ln] = t; struct.pack_into('<I', d, o + 8 + ln, rkcrc(t)); n += 1
if not n: sys.exit('nothing changed')
open(out, 'wb').write(d); print('changed copies:', n)
