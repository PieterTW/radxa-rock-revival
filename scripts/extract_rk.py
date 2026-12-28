# SPDX-License-Identifier: MIT
import struct,sys,mmap,hashlib
f=open(sys.argv[1],'rb'); m=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
io=struct.unpack_from('<I',m,0x21)[0]
for i in range(struct.unpack_from('<I',m,io+0x88)[0]):
    p=io+0x8c+i*0x70; name=m[p:p+32].split(b'\0')[0].decode(); ns,pos,na,pad,size=struct.unpack_from('<5I',m,p+92)
    if name not in('boot','linuxroot'): continue
    h=hashlib.sha256()
    with open(name+'.img','wb') as o:
        for a in range(io+pos,io+pos+size,1<<24): b=m[a:min(a+(1<<24),io+pos+size)]; o.write(b); h.update(b)
    print(name,size,h.hexdigest())
    d=m[io+pos:io+pos+2048]
    if name=='boot': print('  header',d[:8],'kernel,addr,ramdisk,addr,second,addr,tags,page =',[hex(x) for x in struct.unpack_from('<8I',d,8)],'cmdline',d[64:576].split(b'\0')[0])
    else:
        s=d[1024:]; q=lambda o:struct.unpack_from('<I',s,o)[0]; bs=1024<<q(24)
        print('  ext magic',hex(struct.unpack_from('<H',s,56)[0]),'fs size',q(4)*bs,'free',q(12)*bs,'state',struct.unpack_from('<H',s,58)[0],'incompat',hex(q(96)),'ro_compat',hex(q(100)),'label',s[120:136])
