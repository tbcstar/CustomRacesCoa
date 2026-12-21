import struct, sys
path = sys.argv[1]
data = open(path, 'rb').read()
sig, ver, nstreams, dir_rva = struct.unpack_from('<IIII', data, 0)
assert sig == 0x504d444d
streams = {}
for i in range(nstreams):
    t, sz, rva = struct.unpack_from('<III', data, dir_rva + i*12)
    streams.setdefault(t, []).append((sz, rva))
mem = []
for sz, rva in streams.get(5, []):
    n = struct.unpack_from('<I', data, rva)[0]
    for j in range(n):
        start, dsize, drva = struct.unpack_from('<QII', data, rva + 4 + j*16)
        mem.append((start, dsize, drva))
for sz, rva in streams.get(9, []):
    n, base = struct.unpack_from('<QQ', data, rva)
    p = rva + 16
    for j in range(n):
        dsize = struct.unpack_from('<Q', data, p)[0]; p += 8
        mem.append((base, dsize, p)); base += dsize; p += dsize
print('memory ranges', len(mem), 'thread streams', len(streams.get(3, [])))
def readmem(addr, size):
    for start, dsize, drva in mem:
        if start <= addr and addr + size <= start + dsize:
            off = drva + addr - start
            return data[off:off+size]
    return None
for sz, rva in streams.get(3, []):
    n = struct.unpack_from('<I', data, rva)[0]
    for j in range(n):
        off = rva + 4 + j*48
        tid, susp, prioc, prio = struct.unpack_from('<IIII', data, off)
        stack_start, stack_size, stack_rva = struct.unpack_from('<QII', data, off+24)
        ctx_size, ctx_rva = struct.unpack_from('<II', data, off+40)
        if tid == 9276:
            print('MAIN tid', tid, 'stack', hex(stack_start), hex(stack_size), 'ctx', ctx_size)
            ctx = data[ctx_rva:ctx_rva+ctx_size]
            # CONTEXT_AMD64: rax@120 rcx@128 rdx@136 rbx@144 rsp@152 rbp@160 rsi@168 rdi@176 r8@184 ... rip@248
            regs = struct.unpack_from('<16Q', ctx, 120)
            names = ['rax','rcx','rdx','rbx','rsp','rbp','rsi','rdi','r8','r9','r10','r11','r12','r13','r14','r15']
            print(dict(zip(names, [hex(x) for x in regs])))
            print('rip', hex(struct.unpack_from('<Q', ctx, 248)[0]))
            rsp = regs[4]
            for start, dsize, drva in mem:
                if start <= rsp < start + dsize:
                    b = data[drva:drva+dsize]
                    idx = b.find(b'hdSky=')
                    while idx >= 0:
                        print('found hdSky at', hex(start+idx), b[idx:idx+140])
                        idx = b.find(b'hdSky=', idx+1)
                    i2 = b.find(b'hdSkyDiag')
                    while i2 >= 0:
                        print('found fmt at', hex(start+i2), b[i2:i2+40])
                        i2 = b.find(b'hdSkyDiag', i2+1)
            if stack_start and stack_size:
                b = readmem(stack_start, min(stack_size, 4096))
                if b: print('stack head ascii', repr(b[:300]))

# scan all dumped memory for hdSky= and hdSkyDiag
for needle in [b'hdSky=', b'hdSkyDiag']:
    hits = []
    for start, dsize, drva in mem:
        b = data[drva:drva+dsize]
        pos = b.find(needle)
        while pos >= 0:
            hits.append((start+pos, b[pos:pos+100]))
            pos = b.find(needle, pos+1)
    print(needle, 'hits', len(hits))
    for a, s in hits[:12]: print(' ', hex(a), s[:100])
