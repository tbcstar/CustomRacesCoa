import struct
from capstone import *
p=r'bin/Win/CoA64.exe'
data=open(p,'rb').read()
pe=struct.unpack_from('<I',data,0x3c)[0]
nsect=struct.unpack_from('<H',data,pe+6)[0]
opt=struct.unpack_from('<H',data,pe+20)[0]
imagebase=struct.unpack_from('<Q',data,pe+24+24)[0]
print('imagebase',hex(imagebase),'nsect',nsect)
sec=pe+24+opt
def rva2off(rva):
    for i in range(nsect):
        o=sec+40*i
        va=struct.unpack_from('<I',data,o+12)[0]; vs=struct.unpack_from('<I',data,o+8)[0]; raw=struct.unpack_from('<I',data,o+20)[0]; rs=struct.unpack_from('<I',data,o+16)[0]
        if va<=rva<va+max(vs,rs): return raw+(rva-va)
    return None
start=0x37e80; end=0x37f20
off=rva2off(start)
print('off',hex(off))
code=data[off:off+(end-start)]
md=Cs(CS_ARCH_X86, CS_MODE_64); md.detail=False
for ins in md.disasm(code, 0x140000000+0x1000+start):
    print('%x\t%s\t%s'%(ins.address,ins.mnemonic,ins.op_str))