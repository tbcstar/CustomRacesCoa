
import struct
from capstone import *
from capstone.x86 import *
data=open(r'bin/Win/CoA64.exe','rb').read()
pe=struct.unpack_from('<I',data,0x3c)[0]
nsect=struct.unpack_from('<H',data,pe+6)[0]
opt=struct.unpack_from('<H',data,pe+20)[0]
sec=pe+24+opt
secs=[]
for i in range(nsect):
    o=sec+40*i
    name=data[o:o+8].rstrip(b'\0').decode()
    vs=struct.unpack_from('<I',data,o+8)[0]; va=struct.unpack_from('<I',data,o+12)[0]; rs=struct.unpack_from('<I',data,o+16)[0]; raw=struct.unpack_from('<I',data,o+20)[0]
    secs.append((name,va,vs,raw,rs))
print(secs)
def sec_for_rva(rva):
    for name,va,vs,raw,rs in secs:
        if va<=rva<va+max(vs,rs): return name,va,raw,rs
    return None
# .text
name,va,raw,rs=sec_for_rva(0x1000)
code=data[raw:raw+rs]
md=Cs(CS_ARCH_X86, CS_MODE_64); md.detail=True
target_call=0x140037e80
callers=[]; refs=[]
for ins in md.disasm(code, 0x140000000+va):
    if ins.mnemonic in ('call','jmp') and ins.operands and ins.operands[0].type==X86_OP_IMM:
        t=ins.operands[0].imm
        if t==target_call: callers.append(ins.address)
    for op in ins.operands:
        if op.type==X86_OP_MEM and op.mem.base==X86_REG_RIP:
            t=ins.address+ins.size+op.mem.disp
            if 0x14123b380 <= t <= 0x14123b3a0: refs.append((ins.address, t, ins.mnemonic+' '+ins.op_str))
print('callers to UnlinkAll:', [hex(x) for x in callers])
print('refs to s_queue:', len(refs))
for r in refs[:80]: print(hex(r[0]), hex(r[1]), r[2])
