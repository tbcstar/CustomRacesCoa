"""CharSections lookups must tolerate a null record slot (crash read 0x10).

Crash 2026-12-19 14.23.46: CCharacterComponent::SetSkinColor executes `mov rdx, [rbx + 0x10]`
with rbx=null (underwearRec from GetSectionsRecord(VARIATION_UNDERWEAR)), reading 0x10;
upstream decomp guards both textureName checks with `underwearRec &&`.

r26 reads the three records (ReplaceExtraSkinTexture, ReplaceHairTexture, LoadBaseVariation)
through ComponentGetSectionsRecord, the one seam that repeats the index rewrite
ComponentValidateBase applies (a raw `s_chrVarArray[...].m_color[...]` chain indexes with the
pre-rewrite preference and can read past a sparse row), keeps the null guard, and adds the
missing `keepRec &&` in SetPrevFacialFeature, because ComponentValidateBase only answers
"index in range" while BuildComponentArray sizes each style row from the largest colour index
and back-fills only the rows the DBC carries.
"""
import os
import re
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SRC = os.path.join(ROOT, 'WoW', 'Common', 'ComponentCore', 'CharacterComponent.cpp')
UTILS = os.path.join(ROOT, 'WoW', 'Common', 'ComponentCore', 'ComponentUtils.cpp')

NUM_SECTIONS = 5
HAIR = 3

_CACHE = {}


def _source(path):
    if path not in _CACHE:
        with open(path, encoding='utf-8', errors='ignore') as fh:
            _CACHE[path] = fh.read()
    return _CACHE[path]


def function_body(signature, path=SRC):
    """Brace-depth slice of one member function body (signature must be unique)."""
    src = _source(path)
    start = src.index(signature)
    open_brace = src.index('{', start)
    depth = 0
    for i in range(open_brace, len(src)):
        if src[i] == '{':
            depth += 1
        elif src[i] == '}':
            depth -= 1
            if depth == 0:
                return src[open_brace + 1:i]
    raise AssertionError('unterminated ' + signature)


def set_skin_color_body():
    return function_body('void CCharacterComponent::SetSkinColor(')


RAW_DEREF_SITES = (
    ('ReplaceExtraSkinTexture', 'void CCharacterComponent::ReplaceExtraSkinTexture('),
    ('ReplaceHairTexture', 'void CCharacterComponent::ReplaceHairTexture('),
    ('LoadBaseVariation', 'void CCharacterComponent::LoadBaseVariation('),
)


class SparseVariationTable(object):
    """Model of BuildComponentArray (ComponentUtils.cpp:291-395).

    Pass 1 sizes CharVariationList by max variationIndex, pass 2 sizes CharColorList by max
    colorIndex, pass 3 zero-allocates m_color, pass 4 back-fills only rows that exist. So a
    colour index can be inside the row yet hold nullptr, which validate cannot see.
    """

    def __init__(self, records, count):
        variations = [[0] * NUM_SECTIONS for _ in range(count)]

        for rec in records:
            section = rec['baseSection']
            idx = rec['race'] * 2 + rec['sex']
            if not 0 <= section < NUM_SECTIONS or idx >= count or rec['variationIndex'] < 0:
                continue
            if variations[idx][section] <= rec['variationIndex']:
                variations[idx][section] = rec['variationIndex'] + 1

        num_colors = {}

        for rec in records:
            section = rec['baseSection']
            idx = rec['race'] * 2 + rec['sex']
            style = rec['variationIndex']
            if not 0 <= section < NUM_SECTIONS or idx >= count or style < 0 or rec['colorIndex'] < 0:
                continue
            if style < variations[idx][section]:
                key = (idx, section, style)
                if num_colors.get(key, 0) <= rec['colorIndex']:
                    num_colors[key] = rec['colorIndex'] + 1

        slots = {key: [None] * n for key, n in num_colors.items()}

        for rec in records:
            section = rec['baseSection']
            idx = rec['race'] * 2 + rec['sex']
            style = rec['variationIndex']
            color = rec['colorIndex']
            if not 0 <= section < NUM_SECTIONS or idx >= count:
                continue
            if variations[idx][section] > 0 and 0 <= style < variations[idx][section]:
                row = slots.get((idx, section, style))
                if row is not None and 0 <= color < len(row):
                    row[color] = rec

        self.count = count
        self.variations = variations
        self.slots = slots

    def num_colors(self, race, sex, section, style):
        idx = race * 2 + sex
        if not 0 <= idx < self.count or not 0 <= style < self.variations[idx][section]:
            return 0
        row = self.slots.get((idx, section, style))
        return len(row) if row else 0

    def validate_base(self, race, sex, section, style, color):
        """ComponentValidateBase (ComponentUtils.cpp:129-152); retail/esteria rewrite omitted."""
        if not 0 <= section < NUM_SECTIONS or style < 0:
            return False
        idx = race * 2 + sex
        if style >= self.variations[idx][section] or not self.variations[idx][section] or color < 0:
            return False
        n = self.num_colors(race, sex, section, style)
        return color < n and n > 0

    def lookup(self, race, sex, section, style, color):
        """The raw `...m_color[...]` chain the three guarded sites read."""
        return self.slots[(race * 2 + sex, section, style)][color]


def crash_shape_records():
    """(race4, sex0) hair table: style0 colours 0-3, style1 colours 0-8 plus 10.

    Colour 9 is the hole the mirror-image crash hit; only a gap can produce one, since the
    row length comes from the largest colour index, which is itself always back-filled.
    """
    records = []

    for color in range(4):
        records.append({'race': 4, 'sex': 0, 'baseSection': HAIR, 'variationIndex': 0, 'colorIndex': color})

    for color in list(range(9)) + [10]:
        records.append({'race': 4, 'sex': 0, 'baseSection': HAIR, 'variationIndex': 1, 'colorIndex': color})

    return records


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

    def test_guard_before_deref_in_hair_and_variation_sites(self):
        for name, signature in RAW_DEREF_SITES:
            body = function_body(signature)
            slot = body.index('this->GetSectionsRecord(')
            validate = body.rfind('ComponentValidateBase(', 0, slot)
            self.assertNotEqual(-1, validate, name + ' must validate the index first')
            self.assertLess(validate, slot, name + ' validate must run before the record lookup')
            deref = body.find('rec->m_textureName', slot)
            self.assertNotEqual(-1, deref, name + ' must dereference rec->m_textureName')
            guard = body.find('if (!rec)', slot)
            self.assertNotEqual(-1, guard, name + ' must null-check the CharSections record')
            self.assertLess(guard, deref, name + ' null check must precede the dereference')
            binding = body.find('CharSectionsRec* const rec = this->GetSectionsRecord(')
            self.assertNotEqual(-1, binding,
                                name + ' must read the record through the seam, not a raw chain')
            self.assertLess(binding, slot, name + ' must bind the record before it is used')
            self.assertRegex(body[guard:deref], r'return\s*;',
                             name + ' hole must fall back to the current texture (return)')
            self.assertIn('DebugLog(', body[guard:deref], name + ' hole must leave a log line')

    def test_hole_keeps_current_texture(self):
        body = function_body('void CCharacterComponent::LoadBaseVariation(')
        guard = body.index('if (!rec)')
        destroy = body.index('TextureCacheDestroyTexture(texture)')
        self.assertGreater(destroy, guard,
                           'the CharSections path must not destroy a texture before the hole guard')
        self.assertNotIn('TextureCacheDestroyTexture', body[guard:body.index('}', guard)],
                         'the hole branch must leave the current texture in place')

    def test_no_raw_sections_index_chain(self):
        src = _source(SRC)
        for m in re.finditer(r's_chrVarArray\[[^\]\n]*\](?:\.[A-Za-z_]\w*\[[^\]\n]*\])+\.m_color\[', src):
            self.fail('raw CharSections chain bypasses ComponentGetSectionsRecord: '
                      + src[m.start():m.start() + 100].split('\n')[0])

    def test_no_raw_m_color_deref(self):
        src = _source(SRC)
        for m in re.finditer(r'\.m_color\[[^\]]*\]\s*->', src):
            self.fail('unguarded m_color deref: ' + src[m.start():m.start() + 90].split('\n')[0])
        for m in re.finditer(r'\.m_color\[[^;]*?\]\s*->\s*m_textureName', src, re.S):
            self.fail('unguarded m_color deref: ' + src[m.start():m.start() + 90].split('\n')[0])

    def test_sparse_variation_table_hole(self):
        utils = _source(UTILS)
        self.assertIn('colors.m_color = new (__FILE__, __LINE__) CharSectionsRec*[colors.m_numColors]();', utils)
        self.assertIn('colors.m_numColors = rec->m_colorIndex + 1;', utils)
        self.assertIn('colors.m_color[recColor] = rec;', utils)
        self.assertIn('return colorIndex < numColors && numColors;', utils)

        table = SparseVariationTable(crash_shape_records(), 20)
        self.assertEqual(11, table.num_colors(4, 0, HAIR, 1))
        self.assertTrue(table.validate_base(4, 0, HAIR, 1, 9), 'index 9 is inside the row')
        self.assertIsNone(table.lookup(4, 0, HAIR, 1, 9), 'style1/colour9 is a sparse hole')
        self.assertIsNotNone(table.lookup(4, 0, HAIR, 1, 8))
        self.assertIsNotNone(table.lookup(4, 0, HAIR, 1, 10))

        dense = SparseVariationTable(
            [{'race': 4, 'sex': 0, 'baseSection': HAIR, 'variationIndex': 1, 'colorIndex': c}
             for c in range(11)], 20)
        self.assertEqual([], [c for c in range(11) if dense.lookup(4, 0, HAIR, 1, c) is None],
                         'contiguous data needs no guard')

    def test_prev_facial_feature_keeps_rec_guarded(self):
        prev = function_body('bool CCharacterComponent::SetPrevFacialFeature(')
        next_ = function_body('bool CCharacterComponent::SetNextFacialFeature(')

        for name, body in (('SetPrevFacialFeature', prev), ('SetNextFacialFeature', next_)):
            self.assertIn('if (rec && ComponentFlagsMatch(rec->m_flags, selection)) {', body,
                          name + ' loop must only break on a real record')
            self.assertIn('if (keepRec && ComponentFlagsMatch(keepRec->m_flags, selection)) {', body,
                          name + ' must short-circuit on a null keepRec')
            at = body.index('ComponentFlagsMatch(keepRec->m_flags')
            self.assertRegex(body[max(0, at - 60):at], r'keepRec\s*&&\s*$',
                             name + ' must null-check keepRec before it is read')


if __name__ == '__main__':
    unittest.main()
