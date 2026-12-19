// SPDX-License-Identifier: GPL-3.0-or-later
// Not in the original binary. Where in the world frame the HD post-processing stages run: the frame's owner fires a
// point and the stages registered at it run in order, so a module no longer needs to know where it sits in the frame.
// The point values are the donor's own (its WXL_VkRenderPoint: appended, never renumbered), so a module ported from it
// registers at the same number. Points run in this order -- 0, 4, 3, 2, 5, 7, 6 -- so bloom (7) fires BEFORE grade
// (6): never sort stages by point value, and never register a stage at two points that are both fired, it will run
// twice. Registration is a startup-only write and Run is the render thread (no lock, no allocation):
//   - the frame's owner (CGWorldFrame::RenderWorld) calls Run; a point nothing calls runs nothing;
//   - Stages knows no module (a module registers itself), so it stays free of the HD modules' headers;
//   - no pass break and no working image: a stage still opens and closes the shared HD::Frame itself (HdFrame.h), so
//     two colour-writing stages at one point cost two frame copies until the pass boundary moves in here.
#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDSTAGES_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDSTAGES_H

#include <cstdint>

namespace HD::Stages {

// The donor's WXL_VkRenderPoint values (0..7). Only AfterLiquids has a caller here today; the rest are the numbers the
// modules ported later will register at.
enum class Point : uint32_t {
    AfterOpaqueWorld = 0,
    BeforeLiquids = 4,
    AfterLiquids = 3,
    BeforeUi = 2,
    AfterWorldBeforeSpells = 5,
    AfterWorldGrade = 6,
    AfterWorldBloom = 7,
    Count = 8,
};

// The frame a point runs in, filled once per Run: the world's size and the frame's serial (for a stage that keeps
// history). width/height stay 0 with no device or no target; serial is the frame's stamp either way (device or not).
struct Context {
    uint32_t width = 0;
    uint32_t height = 0;
    uint64_t serial = 0;
};

// A stage at a point. wanted is asked at most once per frame and skipped when null. Stages at the same point run in
// ascending order, and in registration order when the order is equal.
struct Stage {
    Point point;
    int32_t order;
    const char* name;
    bool (*wanted)(void* user);
    void (*run)(void* user, const Context& context);
    void* user;
};

constexpr uint32_t kMaxStages = 16;

// Adds a stage to the table. False when the table is full or the stage is unusable (no run, a point off the enum);
// the stage then does not run.
bool Register(const Stage& stage);

// Runs the wanted stages registered at the point, in order. Nothing at all when none is registered or none is wanted.
void Run(Point point);

}  // namespace HD::Stages

#endif
