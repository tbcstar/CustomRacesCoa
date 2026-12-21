"""MPQ read failures must degrade to one log line, never a fatal box (r27).

Source scan, no client needed. Pins the shapes the r27 design fixes:
  * SFileReadFile's compressed/MPQ branch drops SErrDisplayAppFatal, keeps
    SErrSetLastError(38) + `return result`, and reports through the hook;
  * the async reader zeroes a retry-exhausted buffer before it is still posted;
  * CMapArea rejects an empty tile in Load / ProcessIffChunks / PrepareChunk /
    Update, and CMap::PreUpdateAreas stops re-opening a failed ADT;
  * the hook is assigned next to the open hook and logs into MissingFiles;
  * Logger serializes the async-thread write with one lock.
  * the sync-read consumers (BLP / WDT / WDL) check the result before parsing
    the buffer, and the log line keeps a multi-line stack text on one line.
"""
import os
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))

ENGINE_CPP = ('Engine', 'Source', 'BlizzardCore', 'SFile2-Core.cpp')
ENGINE_H = ('Engine', 'Source', 'BlizzardCore', 'SFile2-Core.h')
ASYNC_FILE = ('Engine', 'Source', 'Services', 'AsyncFile.cpp')
MAP_AREA_CPP = ('WoW', 'Source', 'WorldClient', 'MapArea.cpp')
MAP_AREA_H = ('WoW', 'Source', 'WorldClient', 'MapArea.h')
MAP_CPP = ('WoW', 'Source', 'WorldClient', 'Map.cpp')
BLP_CPP = ('Engine', 'Source', 'BLPFile', 'blp.cpp')
MAP_LOW_CPP = ('WoW', 'Source', 'WorldClient', 'MapLowDetail.cpp')
ATTACH_CPP = ('CoA', 'Source', 'Modules', 'AttachFixes.cpp')
ATTACH_H = ('CoA', 'Source', 'Modules', 'AttachFixes.h')
ATTACH_CLIENT = ('CoA', 'Source', 'Modules', 'AttachFixesClient.cpp')
LOGGER_CPP = ('CoA', 'Source', 'Runtime', 'Logger.cpp')

_CACHE = {}


def _source(parts):
    path = os.path.join(ROOT, *parts)
    if path not in _CACHE:
        with open(path, encoding='utf-8', errors='ignore') as fh:
            _CACHE[path] = fh.read()
    return _CACHE[path]


def brace_block(text, needle):
    """Slice from `needle` through the brace that closes its opening brace."""
    at = text.find(needle)
    if at < 0:
        raise AssertionError('missing ' + needle)
    open_brace = text.find('{', at)
    if open_brace < 0:
        raise AssertionError('missing open brace after ' + needle)
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == '{':
            depth += 1
        elif text[i] == '}':
            depth -= 1
            if depth == 0:
                return text[at:i + 1]
    raise AssertionError('unterminated ' + needle)


def function_body(parts, signature):
    return brace_block(_source(parts), signature)


class TestSFileReadNonFatal(unittest.TestCase):
    def test_read_failure_is_logged_not_fatal(self):
        body = function_body(ENGINE_CPP, 'int32_t STORMAPI SFileReadFile(')
        self.assertNotIn('SErrDisplayAppFatal', body, 'read failure must not abort the client')

        mpq = brace_block(body, 'case SFILE_COMPRESSED:')
        self.assertNotIn('SErrDisplayAppFatal', mpq)
        self.assertIn('int32_t result = 0;', mpq, 'failure default must stay 0')
        self.assertIn('SErrSetLastError(38);', mpq)
        self.assertIn('return result;', mpq)
        self.assertIn('Blizzard::Lock::MutexLeave(file->m_lock->m_mutex);', mpq)

        hook = mpq.find('g_sfileReadFailedHook(file->m_name, Blizzard::Debug::ErrorStackAsText(stack));')
        self.assertNotEqual(-1, hook, 'failure must report through the hook')
        guard = mpq.find('if (g_sfileReadFailedHook) {')
        self.assertNotEqual(-1, guard)
        self.assertLess(guard, hook, 'hook must be null-checked')
        failed_path = mpq.find('} else {')
        self.assertLess(failed_path, hook, 'hook belongs on the failed-read path')
        self.assertLess(hook, mpq.rfind('SErrSetLastError(38);'), 'error code is still set after logging')

    def test_hook_keeps_engine_to_coa_direction(self):
        header = _source(ENGINE_H)
        self.assertIn('extern void (*g_sfileReadFailedHook)(const char* name, const char* archive);', header)
        self.assertIn('extern void (*g_sfileOpenFailedHook)(const char* name);', header)
        self.assertIn('void (*g_sfileReadFailedHook)(const char* name, const char* archive);', _source(ENGINE_CPP))
        for text in (header, _source(ENGINE_CPP)):
            self.assertNotIn('#include "CoA/', text, 'Engine must not depend on CoA')
            self.assertNotIn('CoA::', text, 'Engine must report through the hook, not CoA directly')

    def test_async_retry_exhaustion_zeroes_buffer_but_still_posts(self):
        src = _source(ASYNC_FILE)
        loop = brace_block(src, 'for (int32_t retries = 10; retries; )')
        fail = brace_block(loop, 'if (!--retries)')
        self.assertIn('memset(object->m_buffer, 0, object->m_size);', fail)
        self.assertNotIn('SErrDisplayAppFatal', fail)
        self.assertNotIn('continue', fail, 'must still post the object: waiters poll for it')
        self.assertNotIn('return', fail, 'must still post the object: waiters poll for it')
        memset_at = src.find('memset(object->m_buffer, 0, object->m_size);')
        post_at = src.find('s_asyncFileReadPostList.LinkToTail(object)', memset_at)
        self.assertNotEqual(-1, post_at, 'object must be posted back after the retry loop')
        self.assertLess(memset_at, post_at)

    def test_empty_tile_guards_four_layers(self):
        src = _source(MAP_AREA_CPP)
        self.assertIn('/* 008C */ int32_t m_loadFailed;', _source(MAP_AREA_H))

        load = brace_block(src, 'void CMapArea::Load(const char* fileName)')
        self.assertLess(load.find('CMap::SafeOpen('), load.find('SFileGetFileSize('),
                        'SafeOpen must be checked before the file size is read')
        failed = load.find('m_loadFailed = 1;')
        self.assertNotEqual(-1, failed)
        self.assertLess(failed, load.find('AsyncFileReadAllocObject()'), 'no async read for a failed tile')
        self.assertLess(failed, load.find('return;', failed))

        process = brace_block(src, 'void CMapArea::ProcessIffChunks()')
        magic = process.find('version->m_token != 0x4D564552u')
        table = process.find('this->m_chunkInfo = reinterpret_cast')
        self.assertNotEqual(-1, magic, 'must validate the IFF magic first (numeric MVER token)')
        self.assertLess(magic, table)
        self.assertIn('this->m_chunkInfo = nullptr;', process)

        prepare = brace_block(src, 'CMapChunk* CMapArea::PrepareChunk(')
        guard = prepare.find('if (!this->m_chunkInfo || !this->m_fileBuffer) {')
        self.assertNotEqual(-1, guard)
        self.assertLess(guard, prepare.find('this->m_chunkInfo[index]'))
        self.assertIn('return nullptr;', prepare)

        update = brace_block(src, 'void CMapArea::Update(int32_t addToScene, CiRect* chunkRect)')
        guard = update.find('if (!this->m_chunkInfo || !this->m_fileBuffer) {')
        self.assertNotEqual(-1, guard)
        self.assertLess(guard, update.find('this->PrepareChunk('))

        self.assertEqual(1, src.count('m_loadFailed = 1;'), 'only CMapArea::Load sets the failure flag')
        self.assertNotIn('m_loadFailed = 1;', _source(MAP_CPP))

    def test_pre_update_areas_stops_retrying_a_failed_tile(self):
        body = function_body(MAP_CPP, 'void CMap::PreUpdateAreas(bool addToScene)')
        cond = body.find('if (!area->m_fileBuffer && !area->m_loadFailed) {')
        self.assertNotEqual(-1, cond)
        self.assertLess(cond, body.find('CMap::LoadArea(area)'))

    def test_read_failed_hook_wiring_and_log(self):
        self.assertIn('void LogReadFailedOnce(const char* name, const char* archive);', _source(ATTACH_H))
        log = function_body(ATTACH_CPP, 'void CoA::AttachFixes::LogReadFailedOnce(')
        self.assertIn('CoA::Logger::WriteOnce(CoA::Logger::MissingFiles', log)
        self.assertIn('archive', log)
        self.assertIn('line +=', log, 'archive is appended to the same line')

        init = function_body(ATTACH_CLIENT, 'void CoA::AttachFixesClient::Init()')
        open_at = init.find('g_sfileOpenFailedHook = OpenFailed;')
        read_at = init.find('g_sfileReadFailedHook = ReadFailed;')
        self.assertNotEqual(-1, open_at)
        self.assertNotEqual(-1, read_at)
        self.assertLess(open_at, read_at)
        self.assertLess(read_at - open_at, 200, 'hooks must be assigned together')

        failed = function_body(ATTACH_CLIENT, 'void ReadFailed(')
        self.assertIn('CoA::AttachFixes::LogReadFailedOnce(name, archive);', failed)

    def test_logger_serializes_async_writes(self):
        src = _source(LOGGER_CPP)
        self.assertIn('CRITICAL_SECTION s_lock;', src)
        lock = brace_block(src, 'struct LoggerLock {')
        self.assertIn('EnterCriticalSection(&s_lock);', lock)
        self.assertIn('LeaveCriticalSection(&s_lock);', lock)
        once = function_body(LOGGER_CPP, 'void CoA::Logger::WriteOnce(')
        guard = once.find('LoggerLock lock;')
        self.assertNotEqual(-1, guard)
        self.assertLess(guard, once.find('s_seen[channel].insert'))
        self.assertIn('LoggerLock lock;', function_body(LOGGER_CPP, 'void CoA::Logger::Write('))

    def test_blp_open_rejects_a_failed_read(self):
        body = function_body(BLP_CPP, 'int32_t CBLPFile::Open(')
        guard = body.find('if (!SFileReadFile(')
        source_at = body.find('return this->Source(')
        self.assertNotEqual(-1, guard, 'a failed BLP read must not reach Source()')
        self.assertLess(guard, source_at)
        self.assertLess(body.find('return 0;', guard), source_at, 'the caller degrades, no parse')

    def test_load_wdt_degrades_instead_of_aborting(self):
        body = function_body(MAP_CPP, 'void CMap::LoadWdt()')
        self.assertNotIn('SErrDisplayAppFatal', body, 'a missing WDT must not abort the client')
        first = body.find('SFileReadFile(')
        guard = body.find('if (!file) {')
        self.assertNotEqual(-1, guard)
        self.assertLess(guard, first)
        self.assertLess(body.find('return;', guard), first, 'never read through a null handle')
        self.assertEqual(body.count('SFileReadFile('), body.count('!SFileReadFile('),
                         'every WDT read must be checked')
        self.assertIn('memset(&CMap::header', body, 'a degraded WDT clears the stale header')
        self.assertIn('memset(CMap::m_areaInfo', body)

    def test_wdl_load_rejects_a_failed_read(self):
        body = function_body(MAP_LOW_CPP, 'void CMapLowDetail::Load(')
        guard = body.find('if (!SFileReadFile(')
        self.assertNotEqual(-1, guard)
        self.assertLess(guard, body.find('reinterpret_cast<uint32_t*>(this->m_data)[1]'),
                        'the WDL buffer is parsed only after the read succeeded')
        self.assertLess(guard, body.find('SMemFree(this->m_data'))
        self.assertIn('this->m_data = nullptr;', body)

    def test_read_failed_log_strips_the_stack_newlines(self):
        log = function_body(ATTACH_CPP, 'void CoA::AttachFixes::LogReadFailedOnce(')
        strip = log.find('source.find_first_of')
        append = log.find('line +=')
        self.assertNotEqual(-1, strip, 'ErrorStackAsText() is a multi-line block')
        self.assertIn('source.erase(', log)
        self.assertLess(strip, append)
        self.assertLess(log.find('source.erase('), append)


if __name__ == '__main__':
    unittest.main()
