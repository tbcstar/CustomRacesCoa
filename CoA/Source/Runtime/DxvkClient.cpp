// Dxvk's Win32 half: the client's command line, the exe's folder, LoadLibraryW, and the Extensions.log (open since
// CoA::Attach, which runs before main).
#include "CoA/Source/Runtime/Dxvk.h"
#include "CoA/Source/Runtime/Log.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include <windows.h>
#include <shellapi.h>
#include <cctype>
#include <cwctype>

// Named apart from CoA::Log (inside CoA::DxvkClient an unqualified Log would name the namespace).
namespace {
    // A bare flag ("-nodxvk", "/nodxvk", "--nodxvk"); Script::CommandLineArg only finds flags followed by a value.
    bool HasArg(const char* name) {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

        if (!argv) {
            return false;
        }

        bool found = false;

        for (int i = 1; i < argc && !found; ++i) {
            const wchar_t* arg = argv[i];

            if (*arg != L'-' && *arg != L'/') {
                continue;
            }

            ++arg;

            if (*arg == L'-') {
                ++arg;
            }

            const char* n = name;

            while (*arg && *n && towlower(*arg) == static_cast<wchar_t>(tolower(*n))) {
                ++arg;
                ++n;
            }

            found = !*arg && !*n;
        }

        LocalFree(argv);
        return found;
    }

    std::wstring ExeDir() {
        wchar_t path[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring dir(path, n);
        size_t slash = dir.find_last_of(L"\\/");
        return slash == std::wstring::npos ? std::wstring(L".") : dir.substr(0, slash);
    }

    void* Load(const std::wstring& path, uint32_t& err) {
        HMODULE module = LoadLibraryW(path.c_str());
        err = module ? 0 : GetLastError();
        return module;
    }

    void WriteLog(const char* line) {
        CoA::Log::Printf("%s", line);
    }

    // CoA64: DXVK 3.x needs Vulkan 1.3, and a driver under it throws out of Direct3DCreate9, so ask vkCreateInstance
    // before loading it. The structs below are the two Vulkan ones the probe passes; nothing else is needed here.
    struct VkAppInfo {
        int32_t sType;
        const void* pNext;
        const char* pAppName;
        uint32_t appVersion;
        const char* pEngineName;
        uint32_t engineVersion;
        uint32_t apiVersion;
    };

    struct VkInstanceInfo {
        int32_t sType;
        const void* pNext;
        uint32_t flags;
        const void* pAppInfo;
        uint32_t layerCount;
        const char* const* layers;
        uint32_t extensionCount;
        const char* const* extensions;
    };

    bool ProbeVulkan() {
        HMODULE loader = LoadLibraryW(L"vulkan-1.dll");

        if (!loader) {
            return false;
        }

        typedef void* (*GetProcFn)(void*, const char*);
        typedef int32_t (*CreateFn)(const VkInstanceInfo*, const void*, void**);
        typedef void (*DestroyFn)(void*, const void*);
        GetProcFn getProc = reinterpret_cast<GetProcFn>(GetProcAddress(loader, "vkGetInstanceProcAddr"));
        CreateFn create = getProc ? reinterpret_cast<CreateFn>(getProc(nullptr, "vkCreateInstance")) : nullptr;
        bool usable = false;

        if (create) {
            // apiVersion = VK_MAKE_VERSION(1, 3, 0): older loaders reject this instead of half-creating DXVK's device.
            VkAppInfo app = { 0, nullptr, "CoA64", 0, "CoA64", 0, (1u << 22) | (3u << 12) };
            VkInstanceInfo info = { 1, nullptr, 0, &app, 0, nullptr, 0, nullptr };
            void* instance = nullptr;

            if (create(&info, nullptr, &instance) == 0 && instance) {
                // vkDestroyInstance resolves per instance; the loader-level lookup returns NULL.
                DestroyFn destroy = reinterpret_cast<DestroyFn>(getProc(instance, "vkDestroyInstance"));

                if (destroy) {
                    destroy(instance, nullptr);
                }

                usable = true;
            }
        }

        FreeLibrary(loader);
        return usable;
    }
}

void CoA::DxvkClient::Preload() {
    g_d3d9LibraryHook = CoA::Dxvk::D3d9Library;
    CoA::Dxvk::Preload({ HasArg, ExeDir, Load, WriteLog, ProbeVulkan });
}
