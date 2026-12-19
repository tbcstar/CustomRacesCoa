#include "CoA/Tests/TestMain.h"
#include <cstdio>
#include <cstring>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace {
    struct Entry {
        const char* name;
        CoATest::Fn fn;
    };

    std::vector<Entry>& Tests() {
        static std::vector<Entry> tests;
        return tests;
    }

    int s_failures = 0;
    const char* s_running = nullptr;

#if defined(_WIN32)
    // A fault must name its test: before this the run just stopped and kept the reason to itself.
    LONG WINAPI ReportCrash(EXCEPTION_POINTERS* info) {
        std::fprintf(stderr, "CRASH %s code=0x%08lX\n", s_running ? s_running : "<no test>", info->ExceptionRecord->ExceptionCode);
        std::fflush(stderr);
        return EXCEPTION_EXECUTE_HANDLER;
    }
#endif
}

void CoATest::Register(const char* name, Fn fn) {
    Tests().push_back({ name, fn });
}

void CoATest::Fail(const char* file, int line, const char* expr) {
    std::printf("  FAIL %s:%d: %s\n", file, line, expr);
    s_failures++;
}

// Usage: CoATests [name-substring]
int main(int argc, char** argv) {
#if defined(_WIN32)
    SetUnhandledExceptionFilter(ReportCrash);
#endif
    int ran = 0;

    for (const Entry& test : Tests()) {
        if (argc > 1 && !std::strstr(test.name, argv[1])) {
            continue;
        }

        int before = s_failures;
        s_running = test.name;
        test.fn();
        s_running = nullptr;

        std::printf("%s %s\n", s_failures == before ? "ok  " : "FAIL", test.name);
        // Flush per test: a crash later in the run must not hide which test came last.
        std::fflush(stdout);
        ran++;
    }

    std::printf("%d tests, %d failed checks\n", ran, s_failures);
    return s_failures;
}
