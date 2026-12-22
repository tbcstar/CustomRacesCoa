// Longest run of consecutive comment-only lines per file. CLAUDE.md caps inline
// comments at 1-2 lines; long-form belongs in a dated docs/ page. From Helios tools/.
import { readFileSync } from 'node:fs';
import { execSync } from 'node:child_process';

export const LIMIT = 2;

// A plain `dir/**/*.x` pathspec needs a subdirectory, so each root also lists its flat form.
export const GLOBS = [
  'CoA/**/*.cpp', 'CoA/**/*.h', 'CoA/**/*.hlsl',
  'Engine/**/*.cpp', 'Engine/**/*.h',
  'WoW/**/*.cpp', 'WoW/**/*.h',
  'Tools/*.cpp', 'Tools/*.h', 'Tools/*.mjs', 'Tools/**/*.cpp', 'Tools/**/*.h', 'Tools/**/*.mjs',
];

// ThirdParty/ (DXVK, Streamline, patches) stays VERBATIM upstream; task-folder checkers
// (docs/teamflow/<slug>/scripts/) are run artifacts, not product source.
export const EXCLUDE = /(^|\/)(ThirdParty|vendor)\/|^docs\/teamflow\/[^/]+\/scripts\//;

export function trackedFiles(cwd = process.cwd()) {
  const args = GLOBS.map(g => `"${g}"`).join(' ');
  return execSync(`git ls-files --recurse-submodules ${args}`, { cwd, encoding: 'utf8' })
    .split(/\r?\n/).filter(Boolean)
    .filter((f) => !EXCLUDE.test(f));
}

// C++ raw strings (R"HLSL(...)HLSL") hold shader source, not prose, and a `//`
// inside one opens a comment in the EMBEDDED language; blank those spans first.
const RAW_OPEN = /(?:^|[^\w])(?:u8|u|U|L)?R"([^\s()\\]{0,16})\(/;

function stripRaw(line, state) {
  let text = '';
  let rest = line;
  for (;;) {
    if (state.delim !== null) {
      const close = rest.indexOf(`)${state.delim}"`);
      if (close < 0) return text;
      rest = rest.slice(close + state.delim.length + 2);
      state.delim = null;
      continue;
    }
    const m = RAW_OPEN.exec(rest);
    if (!m) return text + rest;
    text += `${rest.slice(0, m.index)} `;
    rest = rest.slice(m.index + m[0].length);
    state.delim = m[1];
  }
}

// Counts PROSE runs. Exempt: a run starting at line 1 (file header), and
// doc-annotation lines (`///`, `//!`) which are type info, not prose.
export function longestRun(text) {
  const lines = text.split(/\r?\n/);
  const raw = { delim: null };
  const isDoc = /^\s*(---|\/\/\/|\/\/!)/;
  const isComment = l => !isDoc.test(l) && /^\s*(--|\/\/)/.test(l);
  let run = 0, start = 0, max = 0, at = 0;
  for (let i = 0; i <= lines.length; i++) {
    if (i < lines.length && isComment(stripRaw(lines[i], raw))) {
      if (run === 0) start = i + 1;
      run++;
    } else {
      if (run > max && start > 1) { max = run; at = start; }
      run = 0;
    }
  }
  return { max, at };
}

export function scan(files, cwd = process.cwd()) {
  const out = {};
  for (const f of files) {
    let text;
    try { text = readFileSync(`${cwd}/${f}`, 'utf8'); } catch { continue; }
    out[f] = longestRun(text);
  }
  return out;
}

// Read-only check by default; --tighten is the only mode that rewrites the
// baseline, so a routine check can never grandfather a violation by accident.
if (process.argv[1] && process.argv[1].endsWith('comment_budget.mjs')) {
  const { writeFileSync, readFileSync: rf } = await import('node:fs');
  const path = 'Tools/comment_budget.json';
  const tighten = process.argv.includes('--tighten');
  let prev = {};
  try { prev = JSON.parse(rf(path, 'utf8')); } catch { /* first run */ }

  const found = scan(trackedFiles());
  const over = [];
  for (const [file, { max, at }] of Object.entries(found)) {
    const allowed = prev[file] ?? LIMIT;
    if (max > allowed) over.push(`${file}:${at} ${max} > ${allowed}`);
  }
  const slack = Object.entries(prev)
    .filter(([file, allowed]) => (found[file]?.max ?? 0) < allowed)
    .map(([file, allowed]) => `${file} budget ${allowed}, actual ${found[file]?.max ?? 0}`);

  if (tighten) {
    if (over.length) {
      console.error(`REFUSED: budgets only shrink, fix the run instead:\n  ${over.join('\n  ')}`);
      process.exit(1);
    }
    const next = {};
    for (const [file, { max }] of Object.entries(found)) if (max > LIMIT) next[file] = max;
    const sorted = Object.fromEntries(Object.keys(next).sort().map(k => [k, next[k]]));
    writeFileSync(path, JSON.stringify(sorted, null, 2) + '\n');
    console.log(`comment_budget.json: ${Object.keys(sorted).length} grandfathered files`);
  } else if (over.length || slack.length) {
    for (const line of over) console.error(`OVER ${line}`);
    for (const line of slack) console.error(`SLACK ${line}`);
    console.error('comment_budget: FAIL (read-only; --tighten shrinks the baseline)');
    process.exit(1);
  } else {
    console.log(`comment_budget: OK, ${Object.keys(prev).length} grandfathered files`);
  }
}
