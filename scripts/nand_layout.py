# SPDX-License-Identifier: MIT
"""Find known data in raw NAND pages to learn the vendor's page layout.
Usage: nand_layout.py <raw pages from nanddump -n -o> <image>..."""
import sys
from collections import Counter
P, O, N, ECC = 8192, 744, 8, 70   # page, spare, steps, ECC bytes the open driver assumed for 40 bits
raw = open(sys.argv[1], 'rb').read(); pages = []
for i in range(0, len(raw), P + O):
    d, o = raw[i:i+P], raw[i+P:i+P+O]
    if len(o) < O: break
    # undo the open driver's reordering: 1024 data + 4 system + ECC per step; step 0's system bytes are last
    pages.append(b''.join(d[s*1024:s*1024+1024] + o[((s - 1) % N)*4:((s - 1) % N)*4+4] + o[N*4+s*ECC:N*4+(s+1)*ECC] for s in range(N)))
blank = [p.count(255) > len(p)*0.98 for p in pages]
print('pages', len(pages), 'blank', sum(blank))
used = [p for p, b in zip(pages, blank) if not b]
c = Counter(b''.join(used[:300])); t = sum(c.values()); print('most common bytes', [(hex(k), round(v/t*100, 2)) for k, v in c.most_common(4)])
idx = {}
for f in sys.argv[2:]:
    d = open(f, 'rb').read()
    for o in range(0, len(d) - 24, 1024):
        k = d[o:o+24]
        if len(set(k)) > 10: idx.setdefault(k, (f.split('/')[-1], o))
print('known chunks', len(idx))
pos = Counter(); gaps = Counter(); hit = 0; ex = []
for n, p in enumerate(used):
    f = [(i, idx[p[i:i+24]]) for i in range(len(p) - 24) if p[i:i+24] in idx]
    if f: hit += 1; pos.update(i for i, _ in f); ex.append((n, f[:4]))
    for (a, x), (b, y) in zip(f, f[1:]):
        if x[0] == y[0] and y[1] - x[1] == 1024: gaps[b - a] += 1
print('used pages', len(used), 'with known data', hit); print('positions', sorted(pos.items(), key=lambda x: -x[1])[:16]); print('distance between neighbours', gaps.most_common(5))
for e in ex[:3]: print(e)
