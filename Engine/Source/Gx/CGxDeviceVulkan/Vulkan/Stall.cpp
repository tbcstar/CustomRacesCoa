// Stall watchdog: a 500 ms tick reads the stage tags and warns once per kStallMs while either is
// stuck; WaitFence slices vkWaitForFences and warns on the same cadence.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Stall.hpp"

#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Context.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Log.hpp"

#include <chrono>
#include <cstring>
#include <mutex>
#include <thread>

namespace gxvk::vk::stall
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        constexpr const char* kMainIdle   = "idle";
        constexpr const char* kWorkerIdle = "recorder:idle";
        constexpr unsigned long long kSliceNs = 1000000000ull;

        struct Tracked
        {
            const char* stage = nullptr;
            Clock::time_point since{};
            Clock::time_point lastWarn{};
        };

        struct State
        {
            Tracked main{ kMainIdle, Clock::now(), {} };
            Tracked worker{ kWorkerIdle, Clock::now(), {} };
        };

        State& GetState()
        {
            static State state;
            return state;
        }

        std::mutex& Mutex()
        {
            static std::mutex mutex;
            return mutex;
        }

        unsigned long long Ms(Clock::time_point from, Clock::time_point to)
        {
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(to - from).count();
            return static_cast<unsigned long long>(ms < 0 ? 0 : ms);
        }

        bool IdleMain(const char* stage)   { return !stage || std::strcmp(stage, kMainIdle) == 0; }
        bool IdleWorker(const char* stage) { return !stage || std::strcmp(stage, kWorkerIdle) == 0; }

        void Set(Tracked& tracked, const char* stage, const char* idleName)
        {
            const char* normalized = !stage || std::strcmp(stage, idleName) == 0 ? idleName : stage;
            if (std::strcmp(tracked.stage, normalized) == 0)
                return;
            tracked.stage = normalized;
            tracked.since = Clock::now();
            tracked.lastWarn = {};
        }

        struct Snapshot
        {
            const char* mainStage;
            const char* workerStage;
            unsigned long long mainMs;
            unsigned long long workerMs;
        };

        Snapshot ReadState()
        {
            std::lock_guard<std::mutex> lock(Mutex());
            State& s = GetState();
            const auto now = Clock::now();
            return { s.main.stage, s.worker.stage, Ms(s.main.since, now), Ms(s.worker.since, now) };
        }

        void Tick()
        {
            bool warn = false;
            Snapshot snap = {};
            {
                std::lock_guard<std::mutex> lock(Mutex());
                State& s = GetState();
                const auto now = Clock::now();
                snap = { s.main.stage, s.worker.stage, Ms(s.main.since, now), Ms(s.worker.since, now) };
                const bool mainDue = !IdleMain(s.main.stage) && snap.mainMs >= static_cast<unsigned long long>(kStallMs)
                    && (s.main.lastWarn == Clock::time_point{} || Ms(s.main.lastWarn, now) >= static_cast<unsigned long long>(kStallMs));
                const bool workerDue = !IdleWorker(s.worker.stage) && snap.workerMs >= static_cast<unsigned long long>(kStallMs)
                    && (s.worker.lastWarn == Clock::time_point{} || Ms(s.worker.lastWarn, now) >= static_cast<unsigned long long>(kStallMs));
                if (mainDue) { s.main.lastWarn = now; warn = true; }
                if (workerDue) { s.worker.lastWarn = now; warn = true; }
            }
            if (warn)
            {
                gxvk::log::Write(gxvk::log::Warn,
                    "vulkan: stall: watchdog: main thread '%s' for %llu ms; worker '%s' for %llu ms",
                    snap.mainStage, snap.mainMs, snap.workerStage, snap.workerMs);
            }
        }

        std::once_flag g_started;
    }

    void Start()
    {
        std::call_once(g_started, [] {
            std::thread([] {
                for (;;)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                    Tick();
                }
            }).detach();
        });
    }

    void MainStage(const char* stage)
    {
        {
            std::lock_guard<std::mutex> lock(Mutex());
            Set(GetState().main, stage, kMainIdle);
        }
        Start();
    }

    const char* MainStage()
    {
        std::lock_guard<std::mutex> lock(Mutex());
        return GetState().main.stage;
    }

    void WorkerStage(const char* stage)
    {
        std::lock_guard<std::mutex> lock(Mutex());
        Set(GetState().worker, stage, kWorkerIdle);
    }

    Scope::Scope(const char* stage)
    {
        previous_ = MainStage();
        MainStage(stage);
    }

    Scope::~Scope()
    {
        MainStage(previous_);
    }

    VkResult WaitFence(const char* what, VkDevice device, uint32_t count, const VkFence* fences)
    {
        const context::Handles* h = context::Get();
        const PFN_vkWaitForFences wait = h && h->dapi ? h->dapi->WaitForFences : nullptr;
        if (!wait)
        {
            gxvk::log::Write(gxvk::log::Warn, "vulkan: stall: no vkWaitForFences for '%s'", what ? what : "fence");
            return VK_ERROR_INITIALIZATION_FAILED;
        }

        const char* label = what ? what : "fence";
        const auto start = Clock::now();
        unsigned long long nextWarnMs = static_cast<unsigned long long>(kStallMs);
        for (;;)
        {
            const VkResult r = wait(device, count, fences, VK_TRUE, kSliceNs);
            if (r != VK_TIMEOUT)
                return r;
            const auto now = Clock::now();
            const unsigned long long elapsed = Ms(start, now);
            if (elapsed >= nextWarnMs)
            {
                const Snapshot snap = ReadState();
                gxvk::log::Write(gxvk::log::Warn,
                    "vulkan: stall: waiting on '%s' for %llu ms; main thread '%s' for %llu ms; worker '%s' for %llu ms",
                    label, elapsed, snap.mainStage, snap.mainMs, snap.workerStage, snap.workerMs);
                while (nextWarnMs <= elapsed)
                    nextWarnMs += static_cast<unsigned long long>(kStallMs);
            }
        }
    }
}
