#!/usr/bin/env node
// r27 machine gate: a resource read failure must degrade to one log line, never abort the client.
// The untouched read branches are compared line by line with `git show HEAD`, never a copied literal.

import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '..', '..', '..', '..');
const SELF_TEST = process.argv.includes('--self-test');
const LF = String.fromCharCode(10);
const CRLF = String.fromCharCode(13) + LF;

const FILES = {
    engineCpp: 'Engine/Source/BlizzardCore/SFile2-Core.cpp',
    engineH: 'Engine/Source/BlizzardCore/SFile2-Core.h',
    asyncFile: 'Engine/Source/Services/AsyncFile.cpp',
    blp: 'Engine/Source/BLPFile/blp.cpp',
    mapAreaCpp: 'WoW/Source/WorldClient/MapArea.cpp',
    mapAreaH: 'WoW/Source/WorldClient/MapArea.h',
    mapLowDetail: 'WoW/Source/WorldClient/MapLowDetail.cpp',
    mapCpp: 'WoW/Source/WorldClient/Map.cpp',
    attachCpp: 'CoA/Source/Modules/AttachFixes.cpp',
    attachH: 'CoA/Source/Modules/AttachFixes.h',
    attachClient: 'CoA/Source/Modules/AttachFixesClient.cpp',
    logger: 'CoA/Source/Runtime/Logger.cpp',
};
const ENGINE_SIG = 'int32_t STORMAPI SFileReadFile(';
const HOOK_CALL = 'g_sfileReadFailedHook(file->m_name, Blizzard::Debug::ErrorStackAsText(stack));';
const EMPTY_TILE_GUARD = 'if (!this->m_chunkInfo || !this->m_fileBuffer) {';

function normalize(text) {
    return text.split(CRLF).join(LF);
}

function readRepo(relative) {
    return normalize(readFileSync(path.join(ROOT, relative), 'utf8'));
}

function gitShow(relative) {
    const out = execFileSync('git', ['show', 'HEAD:' + relative], {
        cwd: ROOT,
        encoding: 'utf8',
        maxBuffer: 64 * 1024 * 1024,
    });
    return normalize(out);
}

function block(text, needle) {
    const at = text.indexOf(needle);
    if (at < 0) return { error: 'missing `' + needle + '`' };
    const open = text.indexOf('{', at);
    if (open < 0) return { error: 'missing `{` after `' + needle + '`' };
    let depth = 0;
    for (let i = open; i < text.length; i += 1) {
        const c = text[i];
        if (c === '{') depth += 1;
        else if (c === '}') {
            depth -= 1;
            if (depth === 0) return { text: text.slice(at, i + 1), start: at, end: i + 1 };
        }
    }
    return { error: 'unterminated `' + needle + '`' };
}

function fn(text, signature) {
    return block(text, signature);
}

function sameLines(current, baseline) {
    const a = current.split(LF);
    const b = baseline.split(LF);
    if (a.length !== b.length) return 'line count ' + a.length + ' vs baseline ' + b.length;
    for (let i = 0; i < a.length; i += 1) {
        if (a[i] !== b[i]) return 'line ' + (i + 1) + ' ' + JSON.stringify(a[i]) + ' != baseline ' + JSON.stringify(b[i]);
    }
    return null;
}

function need(errors, condition, message) {
    if (!condition) errors.push(message);
    return condition;
}

// A read whose result the consumer ignores leaves an unparsed buffer behind; count both the
// single-line guard (if (!SFileReadFile(...))) and the chained condition (|| !SFileReadFile(...)).
function guardedReads(body) {
    let total = 0;
    let guarded = 0;
    for (const line of body.split(LF)) {
        const at = line.indexOf('SFileReadFile(');
        if (at < 0) continue;
        total += 1;
        const head = line.slice(0, at).trimEnd();
        if (head.endsWith('!') || /(if|while|&&|\|\|)\s*\(?\s*!?$/.test(head)) guarded += 1;
    }
    return { total, guarded };
}

function checkEngineNonFatal(texts, notes) {
    const errors = [];
    const body = fn(texts.engineCpp, ENGINE_SIG);
    if (body.error) return [body.error];
    need(errors, body.text.indexOf('SErrDisplayAppFatal') < 0, 'SFileReadFile still calls SErrDisplayAppFatal');
    const mpq = block(body.text, 'case SFILE_COMPRESSED:');
    if (mpq.error) return errors.concat(mpq.error);
    need(errors, mpq.text.indexOf('SErrDisplayAppFatal') < 0, 'MPQ/compressed branch still calls SErrDisplayAppFatal');
    need(errors, mpq.text.indexOf('int32_t result = 0;') >= 0, 'MPQ branch lost its `result = 0` failure default');
    need(errors, mpq.text.indexOf('SErrSetLastError(38);') >= 0, 'MPQ branch lost SErrSetLastError(38)');
    need(errors, mpq.text.indexOf('return result;') >= 0, 'MPQ branch lost `return result;`');
    need(errors, mpq.text.indexOf('Blizzard::Lock::MutexLeave(file->m_lock->m_mutex);') >= 0, 'MPQ branch lost its mutex release');
    const hook = mpq.text.indexOf(HOOK_CALL);
    if (need(errors, hook >= 0, 'read-failure hook call (file->m_name + ErrorStackAsText(stack)) is missing')) {
        const guard = mpq.text.indexOf('if (g_sfileReadFailedHook) {');
        need(errors, guard >= 0 && guard < hook, 'hook call is not guarded by `if (g_sfileReadFailedHook)`');
        const failedPath = mpq.text.indexOf('} else {');
        need(errors, failedPath >= 0 && hook > failedPath, 'hook is reported on the success path, not the failed-read path');
        need(errors, mpq.text.lastIndexOf('SErrSetLastError(38);') > hook, 'SErrSetLastError(38) must still run after the log line');
    }
    return errors;
}

function checkBranches(texts, notes) {
    const errors = [];
    const body = fn(texts.engineCpp, ENGINE_SIG);
    const baselineBody = fn(texts.engineBaseline, ENGINE_SIG);
    if (body.error || baselineBody.error) return ['function slice failed: ' + (body.error || baselineBody.error)];
    for (const label of ['case SFILE_PLAIN:', 'case SFILE_ZIP_FILE:', 'default: {']) {
        const current = block(body.text, label);
        const baseline = block(baselineBody.text, label);
        if (current.error || baseline.error) {
            errors.push('branch `' + label + '` not found on both sides');
            continue;
        }
        const diff = sameLines(current.text, baseline.text);
        if (diff) errors.push('unchanged branch `' + label + '` drifted from HEAD: ' + diff);
    }
    const currentMpq = block(body.text, 'case SFILE_COMPRESSED:');
    const baselineMpq = block(baselineBody.text, 'case SFILE_COMPRESSED:');
    if (currentMpq.error || baselineMpq.error) return errors.concat([currentMpq.error || baselineMpq.error]);
    const split = (s) => {
        const at = s.indexOf('} else {');
        return at < 0 ? -1 : at + '} else {'.length;
    };
    const currentSplit = split(currentMpq.text);
    const baselineSplit = split(baselineMpq.text);
    if (currentSplit < 0 || baselineSplit < 0) {
        errors.push('MPQ branch lost its success/failure split');
    } else {
        const diff = sameLines(currentMpq.text.slice(0, currentSplit), baselineMpq.text.slice(0, baselineSplit));
        if (diff) errors.push('MPQ success path drifted from HEAD: ' + diff);
    }
    const tail = (s) => {
        const at = s.lastIndexOf('SErrSetLastError(38);');
        return at < 0 ? null : s.slice(at);
    };
    const currentTail = tail(currentMpq.text);
    const baselineTail = tail(baselineMpq.text);
    if (currentTail === null || baselineTail === null) {
        errors.push('MPQ failure tail lost SErrSetLastError(38)');
    } else {
        const diff = sameLines(currentTail, baselineTail);
        if (diff) errors.push('MPQ failure tail drifted from HEAD: ' + diff);
    }
    if (baselineMpq.text.indexOf('SErrDisplayAppFatal') < 0) {
        notes.push('HEAD baseline already holds this change; branch equality is a no-op here');
    }
    return errors;
}

function checkHookContract(texts, notes) {
    const errors = [];
    const declaration = 'extern void (*g_sfileReadFailedHook)(const char* name, const char* archive);';
    need(errors, texts.engineH.indexOf(declaration) >= 0, 'SFile2-Core.h misses the two-argument read-failure hook declaration');
    need(errors, texts.engineCpp.indexOf('void (*g_sfileReadFailedHook)(const char* name, const char* archive);') >= 0, 'SFile2-Core.cpp misses the hook definition');
    for (const [name, text] of [['SFile2-Core.h', texts.engineH], ['SFile2-Core.cpp', texts.engineCpp]]) {
        need(errors, text.indexOf('#include "CoA/') < 0, name + ' must not include CoA headers (dependency points CoA -> Engine)');
        need(errors, text.indexOf('CoA::') < 0, name + ' must report through the hook, not call CoA directly');
    }
    return errors;
}

function checkAsyncZero(texts, notes) {
    const errors = [];
    const loop = block(texts.asyncFile, 'for (int32_t retries = 10; retries; )');
    if (loop.error) return [loop.error];
    const fail = block(loop.text, 'if (!--retries)');
    if (fail.error) return ['retry-exhaustion branch not found'];
    need(errors, fail.text.indexOf('memset(object->m_buffer, 0, object->m_size);') >= 0, 'retry exhaustion must zero the unread buffer');
    need(errors, fail.text.indexOf('SErrDisplayAppFatal') < 0, 'retry exhaustion must not abort the client');
    need(errors, fail.text.indexOf('continue') < 0, 'retry exhaustion must not skip posting the object (AsyncFileReadWait would hang)');
    need(errors, fail.text.indexOf('return') < 0, 'retry exhaustion must not drop the object (AsyncFileReadWait would hang)');
    const memsetAt = texts.asyncFile.indexOf('memset(object->m_buffer, 0, object->m_size);');
    const postAt = texts.asyncFile.indexOf('s_asyncFileReadPostList.LinkToTail(object)', loop.end);
    need(errors, postAt > 0, 'object is no longer posted back after the retry loop');
    need(errors, memsetAt >= 0 && postAt > memsetAt, 'buffer must be zeroed before the object is posted');
    return errors;
}

function checkMapArea(texts, notes) {
    const errors = [];
    need(errors, texts.mapAreaH.indexOf('/* 008C */ int32_t m_loadFailed;') >= 0, 'MapArea.h must reuse the /* 008C */ slot for m_loadFailed');
    const load = block(texts.mapAreaCpp, 'void CMapArea::Load(const char* fileName)');
    if (load.error) return [load.error];
    const openAt = load.text.indexOf('CMap::SafeOpen(');
    const sizeAt = load.text.indexOf('SFileGetFileSize(');
    need(errors, openAt >= 0 && sizeAt > openAt, 'Load must check SafeOpen before SFileGetFileSize (it dereferences a null handle)');
    const failedAt = load.text.indexOf('m_loadFailed = 1;');
    const allocAt = load.text.indexOf('AsyncFileReadAllocObject()');
    need(errors, failedAt >= 0, 'Load must record the failure in m_loadFailed');
    need(errors, failedAt >= 0 && allocAt > failedAt, 'Load must not start an async read for a failed tile');
    need(errors, failedAt >= 0 && load.text.indexOf('return;', failedAt) > failedAt, 'Load must return on the failure path');
    const process = block(texts.mapAreaCpp, 'void CMapArea::ProcessIffChunks()');
    if (process.error) return errors.concat(process.error);
    const magic = process.text.indexOf('memcmp(&version->m_token, "MVER", 4)');
    const table = process.text.indexOf('this->m_chunkInfo = reinterpret_cast');
    need(errors, magic >= 0, 'ProcessIffChunks must validate the IFF magic (MVER)');
    need(errors, magic >= 0 && (table < 0 || magic < table), 'ProcessIffChunks must validate the magic before using header fields');
    need(errors, process.text.indexOf('this->m_chunkInfo = nullptr;') >= 0, 'ProcessIffChunks must null the chunk table for an empty tile');
    const prepare = block(texts.mapAreaCpp, 'CMapChunk* CMapArea::PrepareChunk(');
    if (prepare.error) return errors.concat(prepare.error);
    const prepareGuard = prepare.text.indexOf(EMPTY_TILE_GUARD);
    need(errors, prepareGuard >= 0, 'PrepareChunk must reject an empty tile');
    need(errors, prepareGuard >= 0 && prepareGuard < prepare.text.indexOf('this->m_chunkInfo[index]'), 'PrepareChunk must guard before dereferencing m_chunkInfo');
    const update = block(texts.mapAreaCpp, 'void CMapArea::Update(int32_t addToScene, CiRect* chunkRect)');
    if (update.error) return errors.concat(update.error);
    const updateGuard = update.text.indexOf(EMPTY_TILE_GUARD);
    need(errors, updateGuard >= 0, 'Update must skip an empty tile');
    need(errors, updateGuard >= 0 && updateGuard < update.text.indexOf('this->PrepareChunk('), 'Update must guard before PrepareChunk');
    const sets = texts.mapAreaCpp.split('m_loadFailed = 1;').length - 1;
    need(errors, sets === 1, 'm_loadFailed must be set in exactly one place (CMapArea::Load), found ' + sets);
    const loadAt = texts.mapAreaCpp.indexOf(load.text);
    const setAt = texts.mapAreaCpp.indexOf('m_loadFailed = 1;');
    need(errors, loadAt >= 0 && setAt > loadAt && setAt < loadAt + load.text.length, 'm_loadFailed must only be set by CMapArea::Load');
    return errors;
}

function checkPreUpdate(texts, notes) {
    const errors = [];
    const body = fn(texts.mapCpp, 'void CMap::PreUpdateAreas(bool addToScene)');
    if (body.error) return [body.error];
    const cond = body.text.indexOf('if (!area->m_fileBuffer && !area->m_loadFailed) {');
    need(errors, cond >= 0, 'PreUpdateAreas must gate LoadArea on m_loadFailed');
    need(errors, cond >= 0 && body.text.indexOf('CMap::LoadArea(area)') > cond, 'the m_loadFailed gate must wrap the LoadArea call');
    need(errors, texts.mapCpp.indexOf('m_loadFailed = 1;') < 0, 'Map.cpp must not set m_loadFailed (single writer is CMapArea::Load)');
    return errors;
}

function checkHookWiring(texts, notes) {
    const errors = [];
    need(errors, texts.attachH.indexOf('void LogReadFailedOnce(const char* name, const char* archive);') >= 0, 'AttachFixes.h misses LogReadFailedOnce');
    const log = fn(texts.attachCpp, 'void CoA::AttachFixes::LogReadFailedOnce(');
    if (log.error) return [log.error];
    need(errors, log.text.indexOf('CoA::Logger::WriteOnce(CoA::Logger::MissingFiles') >= 0, 'LogReadFailedOnce must write to the existing MissingFiles channel');
    need(errors, log.text.indexOf('archive') >= 0 && log.text.indexOf('line +=') >= 0, 'LogReadFailedOnce must append the source archive to the same line');
    const stripAt = log.text.indexOf('source.erase(');
    const appendAt = log.text.indexOf('line +=');
    need(errors, stripAt >= 0 && stripAt < appendAt && log.text.indexOf('find_first_of') >= 0,
        'the multi-line stack text must be cut to one line before the archive is appended');
    const init = fn(texts.attachClient, 'void CoA::AttachFixesClient::Init()');
    if (init.error) return errors.concat(init.error);
    const openAt = init.text.indexOf('g_sfileOpenFailedHook = OpenFailed;');
    const readAt = init.text.indexOf('g_sfileReadFailedHook = ReadFailed;');
    need(errors, openAt >= 0 && readAt > openAt, 'read-failure hook must be assigned next to the open hook in AttachFixesClient::Init');
    need(errors, readAt - openAt < 200, 'read-failure hook must sit right next to the open hook');
    const failed = fn(texts.attachClient, 'void ReadFailed(');
    need(errors, !failed.error && failed.text.indexOf('CoA::AttachFixes::LogReadFailedOnce(name, archive);') >= 0, 'ReadFailed must hand both resource and archive to LogReadFailedOnce');
    return errors;
}

function checkLogger(texts, notes) {
    const errors = [];
    need(errors, texts.logger.indexOf('CRITICAL_SECTION s_lock;') >= 0, 'Logger needs a lock: the read-failure hook writes from the async thread');
    const lock = block(texts.logger, 'struct LoggerLock {');
    need(errors, !lock.error && lock.text.indexOf('EnterCriticalSection(&s_lock);') >= 0 && lock.text.indexOf('LeaveCriticalSection(&s_lock);') >= 0, 'LoggerLock must take and release the critical section');
    const once = fn(texts.logger, 'void CoA::Logger::WriteOnce(');
    if (once.error) return errors.concat(once.error);
    const guard = once.text.indexOf('LoggerLock lock;');
    need(errors, guard >= 0 && guard < once.text.indexOf('s_seen[channel].insert'), 'WriteOnce must hold the logger lock before touching s_seen');
    const write = fn(texts.logger, 'void CoA::Logger::Write(');
    need(errors, !write.error && write.text.indexOf('LoggerLock lock;') >= 0, 'Write must hold the same logger lock');
    return errors;
}

function checkSyncConsumers(texts, notes) {
    const errors = [];
    const blp = fn(texts.blp, 'int32_t CBLPFile::Open(');
    if (blp.error) return [blp.error];
    const blpReads = guardedReads(blp.text);
    need(errors, blpReads.total > 0 && blpReads.guarded === blpReads.total,
        'CBLPFile::Open must check the read before Source() parses the buffer (' + blpReads.guarded + '/' + blpReads.total + ' guarded)');
    const blpReadAt = blp.text.indexOf('SFileReadFile(');
    need(errors, blpReadAt >= 0 && blp.text.indexOf('return 0;', blpReadAt) >= 0
        && blp.text.indexOf('return 0;', blpReadAt) < blp.text.indexOf('return this->Source('),
        'a failed BLP read must return 0 instead of parsing the buffer');

    const wdt = fn(texts.mapCpp, 'void CMap::LoadWdt()');
    if (wdt.error) return errors.concat(wdt.error);
    const wdtReads = guardedReads(wdt.text);
    need(errors, wdtReads.total > 0 && wdtReads.guarded === wdtReads.total,
        'CMap::LoadWdt must check every read before parsing the header (' + wdtReads.guarded + '/' + wdtReads.total + ' guarded)');
    need(errors, wdt.text.indexOf('SErrDisplayAppFatal') < 0, 'a missing WDT must not raise a fatal dialog');
    const wdtGuard = wdt.text.indexOf('if (!file) {');
    const wdtFirstRead = wdt.text.indexOf('SFileReadFile(');
    const wdtReturn = wdt.text.indexOf('return;', wdtGuard);
    need(errors, wdtGuard >= 0 && wdtGuard < wdtFirstRead && wdtReturn > wdtGuard && wdtReturn < wdtFirstRead,
        'a missing WDT must return before any read through a null handle');
    need(errors, wdt.text.indexOf('memset(&CMap::header') >= 0 && wdt.text.indexOf('memset(CMap::m_areaInfo') >= 0,
        'the degraded WDT must clear the stale version/header/area table');

    const wdl = fn(texts.mapLowDetail, 'void CMapLowDetail::Load(');
    if (wdl.error) return errors.concat(wdl.error);
    const wdlReads = guardedReads(wdl.text);
    need(errors, wdlReads.total > 0 && wdlReads.guarded === wdlReads.total,
        'CMapLowDetail::Load must check the read before deriving pointers from the buffer (' + wdlReads.guarded + '/' + wdlReads.total + ' guarded)');
    const wdlGuard = wdl.text.indexOf('if (!SFileReadFile(');
    const wdlParse = wdl.text.indexOf('reinterpret_cast<uint32_t*>(this->m_data)[1]');
    need(errors, wdlGuard >= 0 && wdlParse > wdlGuard, 'the WDL buffer is parsed only after the read succeeded');
    need(errors, wdlGuard >= 0 && wdl.text.indexOf('SMemFree(this->m_data') > wdlGuard
        && wdl.text.indexOf('this->m_data = nullptr;') > wdlGuard,
        'a failed WDL read must free and null the buffer');
    return errors;
}

const CHECKS = [
    { name: 'engine-read-nonfatal', run: checkEngineNonFatal },
    { name: 'engine-normal-branches', run: checkBranches },
    { name: 'engine-hook-contract', run: checkHookContract },
    { name: 'async-retry-zeroes-buffer', run: checkAsyncZero },
    { name: 'worldclient-empty-area', run: checkMapArea },
    { name: 'worldclient-preupdate-gate', run: checkPreUpdate },
    { name: 'coa-read-failed-hook', run: checkHookWiring },
    { name: 'coa-logger-lock', run: checkLogger },
    { name: 'sync-read-consumers', run: checkSyncConsumers },
];

const MUTATIONS = [
    {
        name: 'fatal-box-restored',
        check: 'engine-read-nonfatal',
        key: 'engineCpp',
        apply: (text) => text.split(HOOK_CALL).join('SErrDisplayAppFatal(format, file->m_name);'),
    },
    {
        name: 'return-contract-dropped',
        check: 'engine-read-nonfatal',
        key: 'engineCpp',
        apply: (text) => text.split('return result;').join('return 1;'),
    },
    {
        name: 'normal-branch-edited',
        check: 'engine-normal-branches',
        key: 'engineCpp',
        apply: (text) => text.split('int32_t read = count;').join('int32_t read = count + 0;'),
    },
    {
        name: 'async-memset-dropped',
        check: 'async-retry-zeroes-buffer',
        key: 'asyncFile',
        apply: (text) => text.split('memset(object->m_buffer, 0, object->m_size);').join(''),
    },
    {
        name: 'empty-tile-guard-dropped',
        check: 'worldclient-empty-area',
        key: 'mapAreaCpp',
        apply: (text) => text.split(EMPTY_TILE_GUARD).join('if (this->m_chunkInfo && true) {'),
    },
    {
        name: 'preupdate-gate-dropped',
        check: 'worldclient-preupdate-gate',
        key: 'mapCpp',
        apply: (text) => text.split('if (!area->m_fileBuffer && !area->m_loadFailed) {').join('if (!area->m_fileBuffer) {'),
    },
    {
        name: 'hook-assignment-dropped',
        check: 'coa-read-failed-hook',
        key: 'attachClient',
        apply: (text) => text.split('g_sfileReadFailedHook = ReadFailed;').join(''),
    },
    {
        name: 'logger-lock-dropped',
        check: 'coa-logger-lock',
        key: 'logger',
        apply: (text) => text.split('void CoA::Logger::WriteOnce(uint32_t channel, const std::string& line) {' + LF + '    LoggerLock lock;').join('void CoA::Logger::WriteOnce(uint32_t channel, const std::string& line) {'),
    },
    {
        name: 'blp-read-guard-dropped',
        check: 'sync-read-consumers',
        key: 'blp',
        apply: (text) => text.split('if (!SFileReadFile(file, s_blpFileLoadBuffer.Ptr()').join('SFileReadFile(file, s_blpFileLoadBuffer.Ptr()'),
    },
    {
        name: 'wdt-fatal-restored',
        check: 'sync-read-consumers',
        key: 'mapCpp',
        apply: (text) => text.split('    if (!file) {' + LF + '        memset(&CMap::version').join('    if (!file) {' + LF + '        SErrDisplayAppFatal("CMap::LoadWdt() failed");' + LF + '        memset(&CMap::version'),
    },
    {
        name: 'wdt-read-guard-dropped',
        check: 'sync-read-consumers',
        key: 'mapCpp',
        apply: (text) => text.split('        !SFileReadFile(file, &CMap::header, sizeof(CMap::header), nullptr, nullptr, 0) ||').join('        SFileReadFile(file, &CMap::header, sizeof(CMap::header), nullptr, nullptr, 0);'),
    },
    {
        name: 'wdl-read-guard-dropped',
        check: 'sync-read-consumers',
        key: 'mapLowDetail',
        apply: (text) => text.split('if (!SFileReadFile(file, this->m_data, size, nullptr, nullptr, 0)) {').join('SFileReadFile(file, this->m_data, size, nullptr, nullptr, 0);'),
    },
    {
        name: 'log-newline-strip-dropped',
        check: 'coa-read-failed-hook',
        key: 'attachCpp',
        apply: (text) => text.split('        source.erase(eol);').join('        source = source;'),
    },
];

function loadTexts() {
    const texts = {};
    for (const [key, relative] of Object.entries(FILES)) texts[key] = readRepo(relative);
    texts.engineBaseline = gitShow(FILES.engineCpp);
    return texts;
}

function runSelfTest(texts) {
    const failures = [];
    for (const mutation of MUTATIONS) {
        const copy = Object.assign({}, texts);
        copy[mutation.key] = mutation.apply(copy[mutation.key]);
        if (copy[mutation.key] === texts[mutation.key]) {
            failures.push(mutation.name + ': mutation did not change ' + FILES[mutation.key]);
            continue;
        }
        const check = CHECKS.find((entry) => entry.name === mutation.check);
        const errors = check.run(copy, []);
        if (errors.length) console.log('ok self-test ' + mutation.name + ' -> ' + mutation.check + ' rejects it');
        else failures.push(mutation.name + ': ' + mutation.check + ' accepted the broken tree');
    }
    return failures;
}

function main() {
    const texts = loadTexts();
    const failures = SELF_TEST ? runSelfTest(texts) : [];
    const notes = [];
    let failedChecks = 0;
    for (const check of CHECKS) {
        let errors;
        try {
            errors = check.run(texts, notes);
        } catch (error) {
            errors = ['threw: ' + error.message];
        }
        if (errors.length) {
            failedChecks += 1;
            for (const message of errors) console.log('FAIL ' + check.name + ': ' + message);
        } else {
            console.log('ok ' + check.name);
        }
    }
    for (const note of notes) console.log('note: ' + note);
    for (const message of failures) console.log('FAIL self-test: ' + message);
    if (failedChecks || failures.length) {
        console.log('r27 contract gate: ' + (failedChecks + failures.length) + ' problem(s)');
        process.exit(1);
    }
    console.log('r27 contract gate: all checks passed');
}

main();
