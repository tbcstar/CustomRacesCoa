"""Lua string table growth must stay inside the x64 luaM_newvector slot ceiling.

At strt.size=1048576 and nuse>size, newlstr doubles to 2097152 slots. luaM_newvector
requires (n+1) <= MAX_SIZET/sizeof(GCObject*) = 0x1000000/8 = 2097152, so 2097153 trips
luaM_toobig -> luaG_runerror -> luaD_throw (no errorJmp) -> panic -> exit(1), whose atexit
static destructors hit TSHashTable::UnlinkAll on already-freed nodes (0xC0000005).
"""
import os
import re
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SRC = os.path.join(ROOT, 'Engine', 'Source', 'lua-5.1', 'src')


def read(name):
    with open(os.path.join(SRC, name), encoding='utf-8', errors='ignore') as fh:
        return fh.read()


class LuaStrtGrowthTest(unittest.TestCase):
    def test_growth_guard_checks_the_luaM_newvector_slot_ceiling(self):
        src = read('lstring.c')
        guard = re.search(
            r'if\s*\(\s*tb->nuse\s*>\s*cast\(lu_int32,\s*tb->size\)\s*&&\s*tb->size\s*<=\s*MAX_INT/2\s*&&\s*'
            r'cast\(size_t,\s*tb->size\)\s*\*\s*2\s*\+\s*1\s*<=\s*MAX_SIZET\s*/\s*sizeof\(GCObject\s*\*\)\s*\)',
            src, re.S)
        self.assertIsNotNone(guard, 'newlstr growth must be gated by the MAX_SIZET/sizeof(GCObject*) limit')

    def test_limit_thresholds(self):
        max_sizet = int(re.search(r'#define\s+MAX_SIZET\s+(0x[0-9A-Fa-f]+|\d+)', read('llimits.h')).group(1), 0)
        ptr = 8  # x64 GCObject*
        self.assertEqual(max_sizet // ptr, 0x200000)
        def can_grow(size):
            return size <= (2**31 - 3) // 2 and size * 2 + 1 <= max_sizet // ptr
        self.assertTrue(can_grow(0x80000))
        self.assertFalse(can_grow(0x100000), '1M slots must not double into the 2,097,153-slot luaM_toobig')


if __name__ == '__main__':
    unittest.main()
