# SPDX-License-Identifier: MIT
"""Rebuild a Rockchip (Android-format) boot image with another kernel, keeping the ramdisk.
Usage: python pack_boot.py <original boot.img> <zImage or 'same'> <output>"""
import hashlib, struct, sys
src, kern, out = sys.argv[1:4]
d = bytearray(open(src, 'rb').read())
assert d[:8] == b'ANDROID!'
ks, ka, rs, ra, ss, sa, tags, page = struct.unpack_from('<8I', d, 8)
up = lambda n: (n + page - 1) // page * page
k, r, s = d[page:page + ks], d[page + up(ks):page + up(ks) + rs], d[page + up(ks) + up(rs):page + up(ks) + up(rs) + ss]
def ident(k, r, s, rockchip):
    h = hashlib.sha1()
    for b in (k, r, s): h.update(b); h.update(struct.pack('<I', len(b)))
    if rockchip: h.update(struct.pack('<4I', tags, page, 0, 0)); h.update(d[48:64]); h.update(d[64:576])
    return h.digest()
stored = bytes(d[576:596])
style = next((x for x in (True, False) if ident(k, r, s, x) == stored), None)
print('checksum style:', {True: 'rockchip', False: 'android', None: 'UNKNOWN'}[style])
if style is None: sys.exit('stored checksum not understood, refusing to continue')
if kern != 'same':
    k = open(kern, 'rb').read(); assert struct.unpack_from('<I', k, 0x24)[0] == 0x016F2818, 'not a zImage'
h = bytearray(d[:page]); struct.pack_into('<I', h, 8, len(k)); h[576:596] = ident(k, r, s, style)
img = bytes(h) + b''.join(bytes(b) + bytes(up(len(b)) - len(b)) for b in (k, r, s))
open(out, 'wb').write(img); print('kernel', len(k), 'ramdisk', len(r), 'image', len(img), hashlib.sha256(img).hexdigest())
