"""Add write gates to Rockchip's rk_ftl_arm_v7.S (GPL, github.com/rockchip-linux/kernel, drivers/rk_nand).
Usage: prepare-ftl.py <rk_ftl_arm_v7.S> <output rk_ftl.S>"""
import re, sys
s = open(sys.argv[1]).read()
GATED = ['FlashProgFirstCmd', 'FlashProgSecondCmd', 'FlashProgDpFirstCmd', 'FlashProgDpSecondCmd', 'FlashEraseCmd',
         'SandiskProgTestBadBlock']
gate = '\tmovw\tip, #:lower16:rknand_block_writes\n\tmovt\tip, #:upper16:rknand_block_writes\n\tldr\tip, [ip]\n\tcmp\tip, #0\n\tbxne\tlr\n'
for f in GATED:
    s, n = re.subn(r'(?m)^(%s:\n\t\.fnstart\n(?:\t@.*\n)*)' % f, lambda m: m[1] + gate, s); assert n == 1, f
# Keep the flash's write protect pin active (bit 8 of the control register low) while writes are blocked
a = s.index('\nNandcInit:'); b = s.index('.size\tNandcInit', a); body = s[a:b]
assert body.count('\torr\tr2, r2, #256\n') == 1
body = body.replace('\torr\tr2, r2, #256\n', '\tbic\tr2, r2, #256\n')
store = '\tstr\tr2, [r0]\n'; assert body.count(store) == 1	# ip and the flags are free here
s = s[:a] + body.replace(store, gate.replace('\tbxne\tlr\n', '\torreq\tr2, r2, #256\n') + store) + s[b:]
open(sys.argv[2], 'w', newline='\n').write(s)
# Report every other function that writes a constant command to the flash (offset 2056 of a bank)
fn, last, seen = None, {}, {}
for l in s.split('\n'):
    if m := re.match(r'^([A-Za-z_]\w*):', l): fn, last = m[1], {}
    if m := re.match(r'^\tmov(?:w|\w\w)?\t(\w+), #(\d+)', l): last[m[1]] = int(m[2])
    if m := re.match(r'^\tstr\w*\t(\w+), \[\w+, #2056\]', l): seen.setdefault(fn, []).append(hex(last[m[1]]) if m[1] in last else '?')
for k, v in seen.items(): print('gated' if k in GATED else '     ', k, v)
