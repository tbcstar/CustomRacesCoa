// Frame probe bracket and stamp for HD depth diagnostics (definitions: Frame/Readback.cpp).
// Kept free of Vulkan includes so the WoW-side caller does not need the Vulkan include path.
#pragma once

#include <cstdint>

namespace gxvk::vk::frame
{
    /** Reads the frame serial and the cumulative pass-resume count. */
    void ProbeStamp(uint64_t& serial, uint32_t& resumes);
    /** Remembers whether a pass is open at the snapshot point. */
    void ProbeSuspend();
    /** Reopens the pass the probe suspended (LOAD), leaving the frame as it was found. */
    bool ProbeRestore();
}
