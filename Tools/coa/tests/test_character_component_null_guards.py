"""SetSkinColor must tolerate a missing underwear CharSections row (crash read 0x10).

Crash 2026-12-19 14.23.46: CCharacterComponent::SetSkinColor+0x11F executes
`mov rdx, [rbx + 0x10]` with rbx=null (underwearRec from GetSectionsRecord(VARIATION_UNDERWEAR)),
reading 0x10. Upstream decomp guards both textureName checks with `underwearRec &&`.
"""
import os
import re
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SRC = os.path.join(ROOT, 'WoW', 'Common', 'ComponentCore', 'CharacterComponent.cpp')


def set_skin_color_body():
    with open(SRC, encoding='utf-8', errors='ignore') as fh:
        src = fh.read()
    start = src.index('void CCharacterComponent::SetSkinColor(')
    open_brace = src.index('{', start)
    depth = 0
    for i in range(open_brace, len(src)):
        if src[i] == '{':
            depth += 1
        elif src[i] == '}':
            depth -= 1
            if depth == 0:
                return src[open_brace + 1:i]
    raise AssertionError('unterminated SetSkinColor')


class CharacterComponentNullGuardTest(unittest.TestCase):
    def test_underwear_records_are_null_checked_before_deref(self):
        body = set_skin_color_body()
        for idx in (0, 1):
            self.assertRegex(
                body,
                r'underwearRec\s*&&\s*\*underwearRec->m_textureName\[' + str(idx) + r'\]',
                'underwearRec->m_textureName[%d] must be guarded by underwearRec &&' % idx)

    def test_no_unguarded_underwear_texture_deref(self):
        body = set_skin_color_body()
        for m in re.finditer(r'\*underwearRec->m_textureName\[\d\]', body):
            prefix = body[max(0, m.start() - 40):m.start()]
            self.assertRegex(prefix, r'underwearRec\s*&&\s*$', 'unguarded deref at ' + m.group(0))


if __name__ == '__main__':
    unittest.main()
