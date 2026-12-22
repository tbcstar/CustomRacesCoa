#!/usr/bin/env node
// r35 gate: pins the five contracts whose drift brings back the inspect-talent
// crash - Storm in-place expand, the container copy-then-destroy fallback, the
// tab ownership transfer, and the Reset discipline on both entry points.
// --self-test replays one deliberate breakage per anchor and requires a red.
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..', '..');

const SOURCES = {
  smem: 'Engine/Source/Storm/Source/SMem.cpp',
  stpl: 'Engine/Source/Storm/H/stpl.h',
  talentH: 'WoW/Source/Ui/TalentInfo.h',
  talentCpp: 'WoW/Source/Ui/TalentInfo.cpp',
  cmake: 'CMakeLists.txt',
};

const SIG = {
  smemRealloc: 'STORMAPI SMemReAlloc(',
  stplReallocData: 'void TSFixedArray<T>::ReallocData(uint32_t count)',
  tabStruct: 'struct TalentGroupTab_C',
  tabCopy: 'TalentGroupTab_C::TalentGroupTab_C(const TalentGroupTab_C& source)',
  tabDtor: 'TalentGroupTab_C::~TalentGroupTab_C()',
  inspectTarget: 'void CGTalentInfo_Inspect::SetInspectTarget(const WOWGUID& guid)',
  petTabInfo: 'void CGTalentInfo::UpdatePetTabInfo(int32_t family)',
};

// The gate reads source text: strip comments so prose cannot satisfy an anchor,
// then collapse whitespace so formatting churn does not turn the gate red.
function stripComments(src) {
  let out = '';
  for (let i = 0; i < src.length; i += 1) {
    const ch = src[i];
    const next = src[i + 1];
    if (ch === '"' || ch === "'") {
      out += ch;
      i += 1;
      for (; i < src.length; i += 1) {
        const c = src[i];
        out += c;
        if (c === '\\') {
          out += src[i + 1] ?? '';
          i += 1;
          continue;
        }
        if (c === ch) break;
      }
      continue;
    }
    if (ch === '/' && next === '/') {
      while (i < src.length && src[i] !== '\n') {
        out += ' ';
        i += 1;
      }
      continue;
    }
    if (ch === '/' && next === '*') {
      i += 2;
      while (i < src.length && !(src[i] === '*' && src[i + 1] === '/')) {
        out += src[i] === '\n' ? '\n' : ' ';
        i += 1;
      }
      out += ' ';
      i += 1;
      continue;
    }
    out += ch;
  }
  return out;
}

const norm = (text) => text.replace(/\s+/g, ' ').trim();

function sliceBrace(text, open) {
  let depth = 0;
  let quote = null;
  for (let i = open; i < text.length; i += 1) {
    const ch = text[i];
    if (quote) {
      if (ch === '\\') {
        i += 1;
        continue;
      }
      if (ch === quote) quote = null;
      continue;
    }
    if (ch === '"' || ch === "'") {
      quote = ch;
      continue;
    }
    if (ch === '{') depth += 1;
    else if (ch === '}') {
      depth -= 1;
      if (depth === 0) return { start: open, end: i + 1, body: text.slice(open + 1, i) };
    }
  }
  return null;
}

function findFn(text, signature) {
  const at = text.indexOf(signature);
  if (at < 0) return null;
  const open = text.indexOf('{', at + signature.length - 1);
  if (open < 0) return null;
  const brace = sliceBrace(text, open);
  if (!brace) return null;
  return { start: at, end: brace.end, full: text.slice(at, brace.end), body: brace.body };
}

function blockAfter(region, header) {
  const at = region.indexOf(header);
  if (at < 0) return null;
  const open = region.indexOf('{', at + header.length - 1);
  if (open < 0) return null;
  const brace = sliceBrace(region, open);
  if (!brace) return null;
  return { start: brace.start, end: brace.end, body: brace.body };
}

function want(body, needle, message, problems) {
  if (!body.includes(needle)) problems.push(message);
}

function ban(body, needle, message, problems) {
  if (body.includes(needle)) problems.push(message);
}

function earlier(body, before, after, message, problems) {
  const a = body.indexOf(before);
  const b = body.indexOf(after);
  if (a >= 0 && b >= 0 && a > b) problems.push(message);
}

function checkSmem(texts, problems) {
  if (!texts.smem) {
    problems.push(`cannot read ${SOURCES.smem}`);
    return;
  }
  want(texts.smem, '#include <malloc.h>', 'SMem.cpp must include <malloc.h> for _expand', problems);
  const fn = findFn(texts.smem, SIG.smemRealloc);
  if (!fn) {
    problems.push('SMemReAlloc definition not found');
    return;
  }
  const branch = blockAfter(fn.body, 'if (flags & SMEM_FLAG_NOREALLOC)');
  if (!branch) {
    problems.push('SMemReAlloc has no `if (flags & SMEM_FLAG_NOREALLOC)` branch');
    return;
  }
  const body = branch.body;
  want(body, 'size_t nsize = (bytes + 7) & ~static_cast<size_t>(7);', 'NOREALLOC must 8-byte-align the request into nsize', problems);
  want(body, 'if (!nsize) { return nullptr; }', 'NOREALLOC must keep the zero-size -> nullptr guard', problems);
  want(body, 'return _expand(ptr, nsize) ? ptr : nullptr;', 'NOREALLOC must expand in place and return nullptr when it cannot', problems);
  ban(body, 'realloc(', 'NOREALLOC must not move the block through realloc', problems);
  ban(body, 'free(', 'NOREALLOC must not free the old block', problems);
  ban(body, 'FatalError(', 'a failed in-place expand is a legal fallback input: no FatalError', problems);
}

function checkStpl(texts, problems) {
  if (!texts.stpl) {
    problems.push(`cannot read ${SOURCES.stpl}`);
    return;
  }
  want(texts.stpl, '#include <type_traits>', 'stpl.h must include <type_traits> for is_trivially_copyable', problems);
  if (texts.cmake) want(texts.cmake, 'set(CMAKE_CXX_STANDARD 17)', 'root CMakeLists must stay on CXX_STANDARD 17 (if constexpr)', problems);
  const fn = findFn(texts.stpl, SIG.stplReallocData);
  if (!fn) {
    problems.push('TSFixedArray<T>::ReallocData not found');
    return;
  }
  const body = norm(fn.body);
  const flags = body.split('SMEM_FLAG_NOREALLOC').length - 1;
  if (flags !== 1) problems.push(`ReallocData must pass NOREALLOC exactly once (found ${flags})`);
  const tail = body.indexOf('for (uint32_t i = count; i < this->m_count; i++) { olddata[i].~T(); }');
  const grow = body.indexOf('SMemReAlloc(olddata');
  if (tail < 0) problems.push('ReallocData must destroy the elements beyond count before reallocating');
  else if (grow >= 0 && tail > grow) problems.push('tail destruction must happen before the realloc');
  want(body, 'uint32_t copycount = count < this->m_count ? count : this->m_count;', 'fallback must copy only min(count, m_count) elements', problems);
  const trivial = blockAfter(body, 'if constexpr (std::is_trivially_copyable<T>::value)');
  if (!trivial) {
    problems.push('fallback lost the `if constexpr (std::is_trivially_copyable<T>::value)` split');
    return;
  }
  const trivialBody = trivial.body;
  want(trivialBody, 'memcpy(this->m_data, olddata, sizeof(T) * copycount);', 'trivial branch must move elements with memcpy', problems);
  ban(trivialBody, '~T()', 'trivial branch must not run destructors (the block is freed wholesale)', problems);
  const elseBlock = blockAfter(body.slice(trivial.end), 'else');
  if (!elseBlock) {
    problems.push('fallback lost its non-trivial `else` branch');
    return;
  }
  want(elseBlock.body, 'new (&this->m_data[i]) T(olddata[i]);', 'non-trivial branch must copy-construct (that is where transfer semantics run)', problems);
  want(elseBlock.body, 'olddata[i].~T();', 'non-trivial branch must destroy the source element after copying', problems);
  want(body, 'SMemFree(olddata,', 'fallback must free the old block after the copy', problems);
}

function checkTabTransfer(texts, problems) {
  if (!texts.talentH || !texts.talentCpp) {
    problems.push('cannot read TalentInfo.h/.cpp');
    return;
  }
  const struct = blockAfter(texts.talentH, SIG.tabStruct);
  if (!struct) {
    problems.push('struct TalentGroupTab_C not found');
    return;
  }
  const structBody = struct.body;
  want(structBody, 'TalentGroupTab_C(const TalentGroupTab_C& source);', 'TalentGroupTab_C must declare the transfer copy constructor', problems);
  want(structBody, 'TalentGroupTab_C& operator=(const TalentGroupTab_C&) = delete;', 'TalentGroupTab_C assignment must stay deleted (single transfer entry)', problems);
  const copy = findFn(texts.talentCpp, SIG.tabCopy);
  if (!copy) {
    problems.push('TalentGroupTab_C::TalentGroupTab_C(const TalentGroupTab_C&) not found');
    return;
  }
  const full = copy.full;
  want(full, ': m_tabId(source.m_tabId), m_pointsSpent(source.m_pointsSpent), m_previewPointsSpent(source.m_previewPointsSpent)', 'copy constructor must value-copy the three scalar fields', problems);
  const moved = [
    ['m_alloc', '0'],
    ['m_count', '0'],
    ['m_data', 'nullptr'],
    ['m_chunk', '0'],
  ];
  for (const [field, zero] of moved) {
    want(full, `this->m_tiers.${field} = src.m_tiers.${field};`, `m_tiers.${field} must be stolen from the source`, problems);
    want(full, `src.m_tiers.${field} = ${zero};`, `source m_tiers.${field} must be zeroed so its destructor frees nothing`, problems);
  }
  ban(full, 'memcpy(', 'the transfer must not memcpy the tier array', problems);
  const dtor = findFn(texts.talentCpp, SIG.tabDtor);
  if (!dtor) {
    problems.push('TalentGroupTab_C::~TalentGroupTab_C not found');
    return;
  }
  want(dtor.body, 'delete this->m_tiers.m_data[i];', 'the tab destructor must own (delete) the tiers it holds', problems);
  want(dtor.body, 'this->m_tiers.Clear();', 'the tab destructor must release the tier slot block', problems);
}

function checkInspectReset(texts, problems) {
  if (!texts.talentCpp) {
    problems.push('cannot read TalentInfo.cpp');
    return;
  }
  const fn = findFn(texts.talentCpp, SIG.inspectTarget);
  if (!fn) {
    problems.push('CGTalentInfo_Inspect::SetInspectTarget not found');
    return;
  }
  const body = norm(fn.body);
  const resetTab = body.indexOf('CGTalentInfo_Inspect::ResetTabInfo();');
  const lookup = body.indexOf('ClntObjMgrObjectPtr(');
  if (resetTab < 0) problems.push('SetInspectTarget must call ResetTabInfo()');
  else if (lookup >= 0 && resetTab > lookup) problems.push('ResetTabInfo() must run before the player lookup');
  const player = blockAfter(body, 'if (player)');
  if (!player) {
    problems.push('SetInspectTarget lost its `if (player)` guard');
    return;
  }
  const guarded = player.body;
  const reset = guarded.indexOf('CGTalentInfo_Inspect::Reset();');
  const build = guarded.indexOf('BuildTabInfo(');
  const target = guarded.indexOf('CGTalentInfo_Inspect::m_inspectTarget = guid;');
  const update = guarded.indexOf('UpdateTalentGroups(');
  if (reset < 0) problems.push('SetInspectTarget must Reset() the group state inside `if (player)` (r35 root cause)');
  if (build < 0) problems.push('BuildTabInfo() is missing from SetInspectTarget');
  if (target < 0) problems.push('m_inspectTarget = guid is missing from SetInspectTarget');
  if (update < 0) problems.push('UpdateTalentGroups() is missing from SetInspectTarget');
  if (reset >= 0 && build >= 0 && target >= 0 && update >= 0 && !(reset < build && build < target && target < update)) {
    problems.push('order must be Reset() -> BuildTabInfo -> m_inspectTarget -> UpdateTalentGroups');
  }
}

function checkPetTabs(texts, problems) {
  if (!texts.talentCpp) {
    problems.push('cannot read TalentInfo.cpp');
    return;
  }
  const fn = findFn(texts.talentCpp, SIG.petTabInfo);
  if (!fn) {
    problems.push('CGTalentInfo::UpdatePetTabInfo not found');
    return;
  }
  const body = norm(fn.body);
  const truthy = blockAfter(body, 'if (family)');
  if (!truthy) {
    problems.push('UpdatePetTabInfo lost its `if (family)` branch');
    return;
  }
  const branch = truthy.body;
  want(branch, 'if (CGTalentInfo::m_petTalentTab != family)', 'family switch must be guarded so a repeat build cannot duplicate tiers', problems);
  want(branch, 'CGTalentInfo::m_petTalentGroup.m_tabs.Clear();', 'pet path must drop the tab array with m_tabs.Clear()', problems);
  ban(branch, 'CGTalentInfo::m_petTalentGroup.Reset()', 'pet path must NOT Reset() the group: that drops pet talent points', problems);
  earlier(branch, 'CGTalentInfo::m_petTalentGroup.m_tabs.Clear();', 'CGTalentInfo::m_petTalentGroup.UpdateTabs(', 'm_tabs.Clear() must precede UpdateTabs()', problems);
  if (!branch.includes('CGTalentInfo::m_petTalentGroup.UpdateTabs(')) problems.push('pet path must re-register the new tabs via UpdateTabs()');
  want(norm(body.slice(truthy.end)), 'CGTalentInfo::m_petTalentGroup.Reset();', 'family == 0 must still Reset() the pet group', problems);
}

const ANCHORS = [
  { name: 'SMem: NOREALLOC grows in place through _expand, never moves or frees', run: checkSmem },
  { name: 'stpl.h: trivially-copyable fallback moves bytes and skips destructors', run: checkStpl },
  { name: 'TalentInfo: copying a tab transfers m_tiers ownership and zeroes the source', run: checkTabTransfer },
  { name: 'TalentInfo: SetInspectTarget resets the group state before rebuilding', run: checkInspectReset },
  { name: 'TalentInfo: UpdatePetTabInfo drops tabs only, keeps pet talent points', run: checkPetTabs },
];

function load() {
  const texts = {};
  for (const [key, rel] of Object.entries(SOURCES)) {
    try {
      texts[key] = norm(stripComments(readFileSync(join(repoRoot, rel), 'utf8')));
    } catch (error) {
      texts[key] = '';
      texts[`${key}Error`] = String(error.message ?? error);
    }
  }
  return texts;
}

function evaluate(texts) {
  return ANCHORS.map((anchor) => {
    const problems = [];
    try {
      anchor.run(texts, problems);
    } catch (error) {
      problems.push(`checker threw: ${error.message}`);
    }
    return { name: anchor.name, problems };
  });
}

function patch(files, key, from, to) {
  const src = files[key];
  const at = src.indexOf(from);
  if (at < 0) throw new Error(`mutation site not found in ${key}: ${from}`);
  return { ...files, [key]: src.slice(0, at) + to + src.slice(at + from.length) };
}

function patchInFn(files, key, signature, from, to) {
  const fn = findFn(files[key], signature);
  if (!fn) throw new Error(`mutation function not found in ${key}: ${signature}`);
  const at = fn.full.indexOf(from);
  if (at < 0) throw new Error(`mutation site not found in ${signature}: ${from}`);
  const patched = fn.full.slice(0, at) + to + fn.full.slice(at + from.length);
  return { ...files, [key]: files[key].slice(0, fn.start) + patched + files[key].slice(fn.end) };
}

const MUTATIONS = [
  { anchor: 0, label: 'realloc() instead of _expand', apply: (f) => patch(f, 'smem', 'return _expand(ptr, nsize) ? ptr : nullptr;', 'return realloc(ptr, nsize);') },
  { anchor: 1, label: 'unconditional memcpy', apply: (f) => patch(f, 'stpl', 'std::is_trivially_copyable<T>::value', 'true') },
  { anchor: 2, label: 'source pointer not zeroed', apply: (f) => patchInFn(f, 'talentCpp', SIG.tabCopy, 'src.m_tiers.m_data = nullptr;', 'src.m_tiers.m_data = src.m_tiers.m_data;') },
  { anchor: 3, label: 'Reset() dropped from SetInspectTarget', apply: (f) => patchInFn(f, 'talentCpp', SIG.inspectTarget, 'CGTalentInfo_Inspect::Reset();', ';') },
  { anchor: 4, label: 'pet path Reset() instead of m_tabs.Clear()', apply: (f) => patchInFn(f, 'talentCpp', SIG.petTabInfo, 'CGTalentInfo::m_petTalentGroup.m_tabs.Clear();', 'CGTalentInfo::m_petTalentGroup.Reset();') },
];

const options = { selfTest: false };
for (const arg of process.argv.slice(2)) {
  if (arg === '--self-test') options.selfTest = true;
  else if (arg === '--help' || arg === '-h') {
    console.log('usage: node check-r35-contract.mjs [--self-test]');
    process.exit(0);
  } else {
    console.log(`unknown argument: ${arg}`);
    process.exit(2);
  }
}

const texts = load();
const results = evaluate(texts);
let failures = 0;
results.forEach((result, i) => {
  const ok = result.problems.length === 0;
  if (!ok) failures += 1;
  console.log(`${ok ? 'ok' : 'not ok'} ${i + 1} - ${result.name}`);
  for (const problem of result.problems) console.log(`  # ${problem}`);
});

let selfTestFailures = 0;
if (options.selfTest) {
  const base = results.length;
  MUTATIONS.forEach((mutation, i) => {
    let mutated = null;
    let red = false;
    try {
      mutated = mutation.apply(texts);
      red = evaluate(mutated)[mutation.anchor].problems.length > 0;
    } catch (error) {
      console.log(`not ok ${base + i + 1} - self-test: ${mutation.label} (${error.message})`);
      selfTestFailures += 1;
      return;
    }
    if (!red) selfTestFailures += 1;
    console.log(`${red ? 'ok' : 'not ok'} ${base + i + 1} - self-test: anchor ${mutation.anchor + 1} rejects ${mutation.label}`);
  });
  const covered = new Set(MUTATIONS.map((mutation) => mutation.anchor)).size;
  if (covered !== ANCHORS.length) {
    selfTestFailures += 1;
    console.log(`not ok ${base + MUTATIONS.length + 1} - self-test covers ${covered}/${ANCHORS.length} anchors`);
  }
}

console.log('');
if (failures === 0 && selfTestFailures === 0) {
  const self = options.selfTest ? `, self-test ${MUTATIONS.length}/${MUTATIONS.length} rejected` : '';
  console.log(`PASS ${ANCHORS.length}/${ANCHORS.length} anchors${self}`);
  process.exitCode = 0;
} else {
  console.log(`FAIL ${failures}/${ANCHORS.length} anchors`);
  process.exitCode = 1;
}