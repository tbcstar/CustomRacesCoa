"""TextureCacheDestroy must unlink s_cacheTable before the ObjectAlloc heap holding its nodes is released."""
import os
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))


def destroy_body():
    path = os.path.join(ROOT, 'WoW', 'Common', 'TextureCache.cpp')
    with open(path, encoding='utf-8', errors='ignore') as fh:
        src = fh.read()
    start = src.index('void TextureCacheDestroy() {')
    open_brace = src.index('{', start)
    depth = 0
    for i in range(open_brace, len(src)):
        if src[i] == '{':
            depth += 1
        elif src[i] == '}':
            depth -= 1
            if depth == 0:
                return src[open_brace + 1:i]
    raise AssertionError('unterminated TextureCacheDestroy')


class TextureCacheDestroyTest(unittest.TestCase):
    def test_table_is_cleared_before_entry_heap_release(self):
        body = destroy_body()
        destroy = body.find('s_cacheTable.Destroy();')
        release = body.find('delete s_entryHeap;')
        self.assertGreaterEqual(destroy, 0, 'TextureCacheDestroy must call s_cacheTable.Destroy()')
        self.assertGreater(release, destroy, 's_cacheTable.Destroy() must run before delete s_entryHeap')


if __name__ == '__main__':
    unittest.main()
