import struct
from capstone import *
data=open(r'bin/Win/CoA64.exe','rb').read()
pe=struct.unpack_from('<I',data,0x3c)[0]
nsect=struct.unpack_from('<H',data,pe+6)[0]; opt=struct.unpack_from('<H',data,pe+20)[0]
base=struct.unpack_from('<Q',data,pe+24+24)[0]
sec=pe+24+opt
def rva2off(rva):
    for i in range(nsect):
        o=sec+40*i
        va=struct.unpack_from('<I',data,o+12)[0]; vs=struct.unpack_from('<I',data,o+8)[0]; raw=struct.unpack_from('<I',data,o+20)[0]; rs=struct.unpack_from('<I',data,o+16)[0]
        if va<=rva<va+max(vs,rs): return raw+(rva-va)
for start,n in [(0x140cbe900,40),(0x14007d210,40)]:
    off=rva2off(start-0x140000000)
    md=Cs(CS_ARCH_X86, CS_MODE_64)
    for ins in md.disasm(data[off:off+n*6], start):
        print('%x\t%s\t%s'%(ins.address,ins.mnemonic,ins.op_str))
    print('---')