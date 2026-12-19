// SPDX-License-Identifier: GPL-3.0-or-later
// The stage table (HdStages.h): a fixed array filled at startup, and Run's dispatch -- keep the point's stages, ask
// wanted once each, fill the frame's context, then run in (order, registration) order. Everything lives on the stack
// and the device is not touched until a wanted stage is found, so a point with nothing registered costs a loop over
// a count.
#include "WoW/Source/WorldClient/HD/HdStages.h"

#include "Engine/Source/Gx/GxEffects.h"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/FrameProbe.h"

namespace {
    static_assert(static_cast<uint32_t>(HD::Stages::Point::AfterOpaqueWorld) == 0, "the donor's point value");
    static_assert(static_cast<uint32_t>(HD::Stages::Point::BeforeLiquids) == 4, "the donor's point value");
    static_assert(static_cast<uint32_t>(HD::Stages::Point::AfterLiquids) == 3, "the donor's point value");
    static_assert(static_cast<uint32_t>(HD::Stages::Point::BeforeUi) == 2, "the donor's point value");
    static_assert(static_cast<uint32_t>(HD::Stages::Point::AfterWorldBeforeSpells) == 5, "the donor's point value");
    static_assert(static_cast<uint32_t>(HD::Stages::Point::AfterWorldGrade) == 6, "the donor's point value");
    static_assert(static_cast<uint32_t>(HD::Stages::Point::AfterWorldBloom) == 7, "the donor's point value");
    static_assert(static_cast<uint32_t>(HD::Stages::Point::Count) == 8, "the donor's point count");

    HD::Stages::Stage s_stages[HD::Stages::kMaxStages];
    uint32_t s_count = 0;
}

bool HD::Stages::Register(const Stage& stage) {
    if (!stage.run || static_cast<uint32_t>(stage.point) >= static_cast<uint32_t>(Point::Count)) return false;
    if (s_count >= kMaxStages) return false;
    s_stages[s_count++] = stage;
    return true;
}

void HD::Stages::Run(Point point) {
    Stage* hit[kMaxStages];
    uint32_t count = 0;
    for (uint32_t i = 0; i < s_count; i++) {
        Stage& stage = s_stages[i];
        if (stage.point != point) continue;
        if (stage.wanted && !stage.wanted(stage.user)) continue;
        hit[count++] = &stage;
    }
    if (!count) return;
    Context context;
    if (GxEffects::Device* device = GxEffects::Get()) device->TargetSize(context.width, context.height);
    uint32_t resumes = 0;
    gxvk::vk::frame::ProbeStamp(context.serial, resumes);
    (void)resumes;
    // Stable: equal orders keep the registration order. Never sort by point instead (bloom 7 runs before grade 6).
    for (uint32_t i = 1; i < count; i++) {
        Stage* stage = hit[i];
        uint32_t j = i;
        while (j > 0 && hit[j - 1]->order > stage->order) {
            hit[j] = hit[j - 1];
            j--;
        }
        hit[j] = stage;
    }
    for (uint32_t i = 0; i < count; i++) hit[i]->run(hit[i]->user, context);
}
