# SPDX-License-Identifier: MIT
import struct,sys,mmap,re,hashlib
f=open(sys.argv[1],'rb'); m=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
u=lambda o:struct.unpack_from('<I',m,o)[0]
print('magic',m[:4],'chip id',hex(u(0x15)))
lo,ll,io,il=u(0x19),u(0x1d),u(0x21),u(0x25)
print('loader',hex(lo),ll,m[lo:lo+4],'image',hex(io),il,m[io:io+4])
end=io+il
if len(m)>=end+32: print('trailer md5 ok:',hashlib.md5(m[:end]).hexdigest().encode()==m[end:end+32], 'extra',len(m)-end)
s=lambda b:b.split(b'\0')[0].decode('latin1')
print('model',s(m[io+8:io+42]),'| maker',s(m[io+0x48:io+0x80]))
for i in range(u(io+0x88)):
    p=io+0x8c+i*0x70; name=s(m[p:p+32]); fn=s(m[p+32:p+92]); ns,pos,na,pad,size=struct.unpack_from('<5I',m,p+92)
    print(f'part {name:12} {fn:24} nand={na:#x} size={size}')
    if name=='parameter': print(m[io+pos:io+pos+size].decode('latin1','replace'))
for pat in (rb'PRETTY_NAME="[^"\n]{3,60}"',rb'Linux version 3\.[^\n\0]{10,150}'):
    print({x.decode('latin1') for x in re.findall(pat,m)})
