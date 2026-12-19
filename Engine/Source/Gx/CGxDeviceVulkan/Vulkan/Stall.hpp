// Stall watchdog for the Vulkan tier: stage tags and sliced fence waits name where a hang lives.
#pragma once

#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Vk.hpp"

namespace gxvk::vk::stall
{
    inline constexpr int kStallMs = 5000;

    /// Starts the detached watchdog thread once; MainStage starts it on first use.
    void Start();

    /// The render thread's current stage; nullptr is treated as "idle".
    void MainStage(const char* stage);
    /// The render thread's current stage, for Scope to save and restore.
    const char* MainStage();

    /// The recording worker's current stage; "recorder:idle" is normal.
    void WorkerStage(const char* stage);

    /// Sets a stage for the lifetime of the scope, then restores the previous one.
    struct Scope
    {
        explicit Scope(const char* stage);
        ~Scope();
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        const char* previous_;
    };

    /// WaitForFences in one-second slices, warning every kStallMs; returns VK_SUCCESS or the first error.
    VkResult WaitFence(const char* what, VkDevice device, uint32_t count, const VkFence* fences);
}
