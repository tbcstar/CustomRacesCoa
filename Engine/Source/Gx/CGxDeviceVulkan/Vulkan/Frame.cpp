// The frame: opening a frame slot and its render pass on the current target, the clear, the target
// switch, the submit and the present, the frame serials and the retirement of resources by serial.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame/Internal.hpp"
#include "Engine/Source/Gx/GxRecording.h"

#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Pipelines.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Present.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Stall.hpp"

#include "Engine/Source/Gx/GxRigid.h"
#include "Engine/Source/Gx/RigidDepth.h"
#include <utility>
#include <windows.h>

using namespace gxvk::vk::frame::detail;

namespace
{
    namespace present = gxvk::vk::present;
    namespace stall   = gxvk::vk::stall;

    /// Every 10 s: frames per second, the share of the time spent waiting for the GPU (high: GPU-bound, low: the CPU
    /// is the limit), draws per frame and the draws the frame's pools refused, for judging dense places.
    uint64_t priorRegs = 0, priorSaved = 0, priorNoPush = 0, priorRecent = 0, priorRebased = 0;
    struct PerfWindow
    {
        uint64_t start = 0, frames = 0, gpuWaitQpc = 0, drawn = 0, skipped = 0, full = 0, rigidDraws = 0, rigidInstances = 0;
        bool rigidEnabled = false;
        uint64_t sets = 0, retained = 0;
    } g_perf;

    uint64_t Qpc()
    {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return static_cast<uint64_t>(t.QuadPart);
    }

    void PerfFrame()
    {
        static uint64_t freq = 0;
        if (!freq)
        {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            freq = static_cast<uint64_t>(f.QuadPart);
        }
        const uint64_t now = Qpc();
        gxvk::vk::pipelines::Stats p;
        gxvk::vk::pipelines::GetStats(p);
        if (!g_perf.start || g_perf.rigidEnabled != GxRigid::enabled)
        {
            g_perf = { now, 0, 0, p.drawn, p.skipped, p.descriptorFull + p.regsFull, p.rigidDraws, p.rigidInstances, GxRigid::enabled, p.descriptorSets, p.descriptorRetained };
            priorRecent = p.recentHits;
            priorRebased = p.rebased;
            priorNoPush = p.noPushDraws;
            priorRegs = p.regsBytes;
            priorSaved = p.regsSaved;
            GxRigid::coverage = {};
            Write(Info, "vulkan: M2RigidInstancing %s", GxRigid::enabled ? "on" : "off");
            return;
        }
        ++g_perf.frames;
        if (now - g_perf.start < 10 * freq) return;
        const double secs = double(now - g_perf.start) / double(freq), n = double(g_perf.frames);
        Write(Info, "vulkan: perf: %.1f fps (%.1f ms a frame, %.0f%% waiting for the GPU), %.0f draws a frame, %.0f skipped, %llu refused by full pools, %.1f rigid instances in %.1f draws/frame",
              n / secs, secs * 1000.0 / n, 100.0 * double(g_perf.gpuWaitQpc) / double(now - g_perf.start),
              double(p.drawn - g_perf.drawn) / n, double(p.skipped - g_perf.skipped) / n,
              static_cast<unsigned long long>(p.descriptorFull + p.regsFull - g_perf.full),
          double(p.rigidInstances - g_perf.rigidInstances) / n, double(p.rigidDraws - g_perf.rigidDraws) / n);
        Write(Info, "vulkan: texture sets/frame: %.1f newly written, %.1f reused from previous frames",
              (p.descriptorSets - g_perf.sets) / n, (p.descriptorRetained - g_perf.retained) / n);
        Write(Info, "vulkan: pooled submission/frame: %.1f pipeline hits, %.1f rebased",
              (p.recentHits - priorRecent) / n, (p.rebased - priorRebased) / n);
        priorRecent = p.recentHits;
        priorRebased = p.rebased;
        Write(Info, "vulkan: uniforms MiB/frame: %.2f logical, %.2f retained, %.1f push-free draws/frame",
              (p.regsBytes - priorRegs) / n / 1048576.0, (p.regsSaved - priorSaved) / n / 1048576.0, (p.noPushDraws - priorNoPush) / n);
        priorNoPush = p.noPushDraws;
        priorRegs = p.regsBytes;
        priorSaved = p.regsSaved;
        if (GxRigid::enabled) {
            const auto& c = GxRigid::coverage;
            Write(Info, "vulkan: lit rigid sections/frame: %.1f candidates, %.1f eligible in %.1f groups",
                  c.litCandidates / n, c.litGrouped / n, c.litGroups / n);
            Write(Info, "vulkan: opaque M2 flags/frame (overlapping): %.1f model, %.1f batch, %.1f single bone, %.1f local lights, %.1f native candidates",
                  c.modelFlag / n, c.batchFlag / n, c.rigidSection / n, c.localLights / n, c.nativeCandidates / n);
            Write(Info, "vulkan: rigid M2 sections/frame: %.1f opaque, %.1f batch compatible, %.1f grouped, %.1f rigid eligible, %.1f fell back",
                  c.opaque / n, c.compatible / n, c.grouped / n, c.eligible / n, c.fallback / n);
        }
        GxRigid::coverage = {};
        g_perf = { now, 0, 0, p.drawn, p.skipped, p.descriptorFull + p.regsFull, p.rigidDraws, p.rigidInstances, GxRigid::enabled, p.descriptorSets, p.descriptorRetained };
    }

    /// vkCmdClearAttachments over `rect` (clamped to the target) or the whole target, colour and
    /// depth as the mask says.
    void ClearInPass(uint32_t mask, const float colour[4], const VkRect2D* rect)
    {
        stall::Scope clearScope("frame:ClearInPass");
        {
            stall::Scope drainScope("frame:ClearInPass:drain");
            GxRecording::Drain();
        }
        if (s.passFb >= s.fbCount) return;
        const VkExtent2D extent = s.fbs[s.passFb].extent;
        VkClearAttachment a[2] = {};
        uint32_t          n    = 0;
        if (mask & 1u)
        {
            a[n].aspectMask      = VK_IMAGE_ASPECT_COLOR_BIT;
            a[n].colorAttachment = 0;
            for (uint32_t i = 0; i < 4; ++i) a[n].clearValue.color.float32[i] = colour[i];
            ++n;
        }
        if (mask & 2u)
        {
            a[n].aspectMask                      = VK_IMAGE_ASPECT_DEPTH_BIT;
            a[n].clearValue.depthStencil.depth   = 1.0f;
            a[n].clearValue.depthStencil.stencil = 0;
            ++n;
        }
        if (n == 0) return;
        VkClearRect r = {};
        r.rect.extent = extent;
        if (rect)
        {
            int32_t x0 = rect->offset.x < 0 ? 0 : rect->offset.x;
            int32_t y0 = rect->offset.y < 0 ? 0 : rect->offset.y;
            int64_t x1 = static_cast<int64_t>(rect->offset.x) + rect->extent.width;
            int64_t y1 = static_cast<int64_t>(rect->offset.y) + rect->extent.height;
            if (x1 > extent.width) x1 = extent.width;
            if (y1 > extent.height) y1 = extent.height;
            if (x1 <= x0 || y1 <= y0) return;
            r.rect.offset.x      = x0;
            r.rect.offset.y      = y0;
            r.rect.extent.width  = static_cast<uint32_t>(x1 - x0);
            r.rect.extent.height = static_cast<uint32_t>(y1 - y0);
        }
        r.layerCount = 1;
        s.dapi->CmdClearAttachments(s.slots[s.fi].cmd, n, a, 1, &r);
        ++s.stats.clearsInPass;
    }

    /// Whether a rectangle covers the whole extent (or there is no rectangle).
    bool Whole(const VkRect2D* rect, VkExtent2D extent)
    {
        return !rect || (rect->offset.x <= 0 && rect->offset.y <= 0
                         && static_cast<int64_t>(rect->offset.x) + rect->extent.width >= extent.width
                         && static_cast<int64_t>(rect->offset.y) + rect->extent.height >= extent.height);
    }
}

namespace gxvk::vk::frame::detail
{
    /// Opens the frame on the next slot: waits for the GPU to be done with that slot's last frame,
    /// destroys what that completion released, resets the slot's staging ring, begins its two
    /// command buffers.
    bool EnsureFrame()
    {
        if (s.failed)
        {
            stall::MainStage("idle");
            return false;
        }
        if (s.open) return true;
        auto ensure = [&]() -> bool
        {
            stall::Scope frameScope("frame:EnsureFrame");
            const context::Handles* h = context::Get();
            if (!h || !h->device || !h->dapi)
            {
                stall::MainStage("idle");
                return false;
            }
            if (!EnsureDeviceObjects(*h))
            {
                stall::MainStage("idle");
                return false;
            }

            const loader::Device& d    = *s.dapi;
            FrameSlot&            slot = s.slots[s.fi];
            const uint64_t waitStart = Qpc();
            VkResult r = VK_SUCCESS;
            {
                stall::Scope waitScope("frame:EnsureFrame:wait slot fence");
                r = stall::WaitFence("frame slot fence", s.device, 1, &slot.fence);
            }
            g_perf.gpuWaitQpc += Qpc() - waitStart;
            if (r != VK_SUCCESS)
            {
                Fail("vkWaitForFences (frame slot)", r);
                stall::MainStage("idle");
                return false;
            }
            if (slot.serial > s.completed) s.completed = slot.serial;
            Poll();
            CollectRetired(false);
            StagingFrameBegin(slot);

            s.serial = s.serial + 1;

            VkCommandBufferBeginInfo begin = {};
            begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            r = d.BeginCommandBuffer(slot.pre, &begin);
            if (r == VK_SUCCESS) r = d.BeginCommandBuffer(slot.cmd, &begin);
            if (r != VK_SUCCESS)
            {
                Fail("vkBeginCommandBuffer", r);
                stall::MainStage("idle");
                return false;
            }
            s.open               = true;
            s.passOpen           = false;
            s.passFb             = UINT32_MAX;
            s.acquired           = false;
            s.noImage            = false;
            s.sceneTouched       = false;
            s.queryActive        = false;
            s.queryPool          = VK_NULL_HANDLE;
            s.clearColourPending = false;
            s.clearDepthPending  = false;
            return true;
        };
        const bool ok = ensure();
        if (!ok) stall::MainStage("idle");
        return ok;
    }

    /**
     * Begins the render pass on the current target: the variant that clears what a clear is pending
     * for (or what holds nothing yet: a colour image not in its resting layout, a depth buffer no
     * pass has written) and loads the rest.
     */
    bool BeginPass()
    {
        stall::Scope beginScope("frame:BeginPass");
        if (s.passOpen) return true;
        const texture::Image* image  = nullptr;
        VkFormat              format = VK_FORMAT_UNDEFINED;
        VkExtent2D            extent = { 0, 0 };
        if (!TargetView(s.target, image, format, extent))
        {
            if (!s.target.image) s.noImage = true;
            ++s.stats.noImage;
            return false;
        }
        const uint32_t fbi = FramebufferFor(s.target, format, extent);
        if (fbi == UINT32_MAX) return false;
        const PassSet* passes = PassesFor(format, s.fbs[fbi].samples);
        if (!passes) return false;
        Framebuffer& fb    = s.fbs[fbi];
        DepthBuffer& depth = s.depths[fb.depth];

        const bool colourClear = s.clearColourPending || image->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        const bool depthClear  = s.clearDepthPending || !depth.initialised;
        // Clear values are indexed by attachment, and a multisampled pass has the resolve at 1.
        const bool multisampled = fb.samples > 1;
        VkClearValue clears[3] = {};
        for (uint32_t i = 0; i < 4; ++i)
        {
            clears[0].color.float32[i] = s.clearColourPending ? s.clearColour[i] : 0.0f;
            clears[1].color.float32[i] = clears[0].color.float32[i];
        }
        clears[multisampled ? 2 : 1].depthStencil.depth   = 1.0f;
        clears[multisampled ? 2 : 1].depthStencil.stencil = 0;

        VkRenderPassBeginInfo begin = {};
        begin.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        begin.renderPass        = passes->pass[(colourClear ? 1u : 0u) | (depthClear ? 2u : 0u)];
        begin.framebuffer       = fb.fb;
        begin.renderArea.extent = extent;
        begin.clearValueCount   = multisampled ? 3u : 2u;
        begin.pClearValues      = clears;
        s.dapi->CmdBeginRenderPass(s.slots[s.fi].cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);

        // The pass leaves the colour image in its resting layout; recorded now, since nothing else
        // touches the image before the pass ends.
        const_cast<texture::Image*>(image)->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        depth.initialised = true;
        depth.lastUsed    = s.serial;
        fb.lastUsed       = s.serial;
        s.passOpen           = true;
        s.passFb             = fbi;
        s.clearColourPending = false;
        s.clearDepthPending  = false;
        if (!s.target.image) s.sceneTouched = true;
        else ++s.stats.targetPasses;
        ++s.stats.passes;
        if (!colourClear) ++s.stats.passResumes;
        return true;
    }

    void EndPass()
    {
        stall::Scope endScope("frame:EndPass");
        {
            stall::Scope drainScope("frame:EndPass:drain");
            GxRecording::Drain();
        }
        if (!s.passOpen) return;
        // A query begun in this pass instance has to end in it.
        if (s.queryActive)
        {
            s.dapi->CmdEndQuery(s.slots[s.fi].cmd, s.queryPool, s.queryIndex);
            s.queryActive = false;
            ++s.stats.queriesCut;
        }
        s.dapi->CmdEndRenderPass(s.slots[s.fi].cmd);
        s.passOpen = false;
        s.passFb   = UINT32_MAX;
    }

    /// Ends, submits and -- with `present`, when an image was acquired -- presents the open frame.
    void FinishFrame(bool present)
    {
        if (!s.open)
        {
            stall::MainStage("idle");
            return;
        }
        auto finish = [&]() -> void
        {
            stall::Scope finishScope("frame:FinishFrame");
            const context::Handles* h    = context::Get();
            const loader::Device&   d    = *s.dapi;
            FrameSlot&              slot = s.slots[s.fi];

            EndPass();
            StagingFrameEnd(slot);

            VkResult r = d.EndCommandBuffer(slot.pre);
            if (r == VK_SUCCESS) r = d.EndCommandBuffer(slot.cmd);
            if (r != VK_SUCCESS) return Fail("vkEndCommandBuffer", r);

            r = d.ResetFences(s.device, 1, &slot.fence);
            if (r != VK_SUCCESS) return Fail("vkResetFences", r);

            // The pre-pass first, then the main buffer. The present pass's first use of the swapchain
            // image is its colour output, so that stage waits for the acquire.
            const VkCommandBuffer      buffers[2] = { slot.pre, slot.cmd };
            const VkPipelineStageFlags wait       = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            const bool                 presenting = present && s.acquired;
            VkSubmitInfo submit = {};
            submit.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submit.commandBufferCount = 2;
            submit.pCommandBuffers    = buffers;
            if (presenting)
            {
                submit.waitSemaphoreCount   = 1;
                submit.pWaitSemaphores      = &slot.imageAvailable;
                submit.pWaitDstStageMask    = &wait;
                submit.signalSemaphoreCount = 1;
                submit.pSignalSemaphores    = &s.renderFinished[s.image];
            }
            {
                stall::Scope submitScope("frame:FinishFrame:submit");
                r = d.QueueSubmit(h->graphicsQueue, 1, &submit, slot.fence);
            }
            if (r != VK_SUCCESS) return Fail("vkQueueSubmit", r);
            slot.serial = s.serial;
            s.submitted = s.serial;
            ++s.stats.frames;
            PerfFrame();

            if (presenting)
            {
                VkPresentInfoKHR info = {};
                info.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
                info.waitSemaphoreCount = 1;
                info.pWaitSemaphores    = &s.renderFinished[s.image];
                info.swapchainCount     = 1;
                info.pSwapchains        = &h->swapchain;
                info.pImageIndices      = &s.image;
                {
                    stall::Scope presentScope("frame:FinishFrame:present");
                    r = d.QueuePresentKHR(h->presentQueue, &info);
                }
                ++s.presentedCount;
                ++s.stats.presented;
                // The present's semaphore wait still happens on a rejected present, so nothing is leaked.
                if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) s.rebuild = true;
                else if (r == VK_ERROR_SURFACE_LOST_KHR)
                {
                    s.rebuild     = true;
                    s.surfaceLost = true;
                    Write(Debug, "vulkan: frame: vkQueuePresentKHR answered VK_ERROR_SURFACE_LOST_KHR; the surface is remade");
                }
                else if (r != VK_SUCCESS) Fail("vkQueuePresentKHR", r);
                if (s.presentedCount == 1)
                    Write(Debug, "vulkan: frame: first frame presented (%ux%u, %u images)", s.extent.width, s.extent.height, s.imageCount);
            }
            else if (s.acquired)
            {
                // An image acquired but not presented (the frame was cut short by a read-back): the
                // acquire semaphore was never waited on, so it is remade rather than reused signalled.
                d.DestroySemaphore(s.device, slot.imageAvailable, nullptr);
                VkSemaphoreCreateInfo sem = {};
                sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
                if (d.CreateSemaphore(s.device, &sem, nullptr, &slot.imageAvailable) != VK_SUCCESS) slot.imageAvailable = VK_NULL_HANDLE;
                s.imagesInFlight[s.image] = VK_NULL_HANDLE;
            }

            s.open     = false;
            s.acquired = false;
            s.fi       = (s.fi + 1) % kFramesInFlight;
        };
        finish();
        stall::MainStage("idle");
    }
}

namespace gxvk::vk::frame
{
    void SetTarget(const texture::Image* image, uint32_t layer)
    {
        if (s.target.image == image && s.target.layer == layer) return;
        RigidDepth::Invalidate();
        // A clear asked for the old target before its pass opened is applied to it first.
        if (s.open && (s.clearColourPending || s.clearDepthPending)) BeginPass();
        if (s.open) EndPass();
        s.target.image       = image;
        s.target.layer       = layer;
        s.clearColourPending = false;
        s.clearDepthPending  = false;
    }

    const texture::Image* Scene() { return s.scene.handle != VK_NULL_HANDLE ? &s.scene : nullptr; }

    const texture::Image* Target() { return s.target.image; }

    VkFormat DepthFormat() { return s.depthFormat; }

    uint32_t SampleCount() { return s.sampleCount; }

    void SetSamples(uint32_t samples)
    {
        if (samples != 2 && samples != 4 && samples != 8) samples = 1;
        s.wantedSamples = samples;
    }

    void SetWorldScale(float scale)
    {
        if (!(scale > 0.0f && scale < 0.999f)) scale = 1.0f;
        if (s.scaleEnabled == (scale < 0.999f) && s.scaleFactor == scale) return;
        s.scaleEnabled = scale < 0.999f;
        s.scaleFactor  = scale;
        // The low-resolution images are made with the swapchain's: a change rebuilds once, at the next Present.
        if (s.dapi) s.rebuild = true;
    }

    void SetWorldUpscaler(int mode)
    {
        if (mode == 3) mode = detail::DlssPreferred() ? 2 : 1;
        const bool temporal = mode == 1 || mode == 2;
        s.upscalerDlss = mode == 2;
        s.upscaleMode3 = temporal;
        detail::Fsr3SetWanted(temporal && s.scaleEnabled && s.scaleFactor < 0.999f);
    }

    bool JitterWorldProjection(float* projection, const float* view, const float* position, float fovY, float nearZ, float farZ)
    {
        return detail::Fsr3SetCamera(projection, view, position, fovY, nearZ, farZ);
    }

    void BeginWorldScale()
    {
        if (!s.scaleEnabled || s.scaleOn || s.scene.handle == VK_NULL_HANDLE || s.sceneLow.handle == VK_NULL_HANDLE) return;
        if (s.open && s.passOpen) EndPass();
        std::swap(s.scene, s.sceneLow);
        std::swap(s.sceneMS, s.sceneLowMS);
        s.scaleOn = true;
        if (s.upscaleMode3) detail::Fsr3CommitCamera();
    }

    void EndWorldScale()
    {
        if (!s.scaleOn) return;
        s.scaleOn = false;
        if (!s.dapi) return;
        uint32_t worldDepth = UINT32_MAX;
        if (s.open)
        {
            if (s.passOpen && s.passFb < s.fbCount) worldDepth = s.fbs[s.passFb].depth;
            EndPass();
        }
        if (worldDepth == UINT32_MAX)
        {
            // The world's pass was closed before this point: the depth buffer is shared by size.
            for (uint32_t i = 0; i < s.depthCount; ++i)
            {
                const DepthBuffer& d = s.depths[i];
                if (d.extent.width == s.scene.extent.width && d.extent.height == s.scene.extent.height && d.samples == s.sampleCount) { worldDepth = i; break; }
            }
        }
        // r54: FSR 3.1 takes the low-resolution scene to display size first; the FSR1 pass then only
        // copies the result into the display-size scene.
        const texture::Image* source = nullptr;
        if (s.upscaleMode3 && worldDepth != UINT32_MAX && detail::EnsureFrame())
        {
            VkCommandBuffer cmd3 = s.slots[s.fi].cmd;
            if (detail::Fsr3Run(cmd3, worldDepth)) source = detail::Fsr3Output();
        }
        // The upscale pass writes the display-size scene, which waits in sceneLow while the world is scaled.
        SetTarget(&s.sceneLow, 0);
        VkCommandBuffer cmd = Pass();
        if (cmd) UpscaleScene(cmd, s.sceneLow, source ? *source : s.scene);
        if (s.passOpen) EndPass();
        SetTarget(nullptr, 0);
        std::swap(s.scene, s.sceneLow);
        std::swap(s.sceneMS, s.sceneLowMS);
    }

    void ForgetImage(const texture::Image& image)
    {
        if (image.handle == VK_NULL_HANDLE || !s.dapi) return;
        if (s.target.image == &image)
        {
            if (s.open) EndPass();
            s.target = detail::Target();
        }
        DropFramebuffersOf(image.handle, true);
    }

    void Clear(uint32_t mask, const float colour[4], const VkRect2D* rect)
    {
        if (mask & 2u) RigidDepth::Invalidate();
        if (!(mask & 3u) || !EnsureFrame()) return;
        if (s.passOpen)
        {
            ClearInPass(mask, colour, rect);
            return;
        }
        const texture::Image* image  = nullptr;
        VkFormat              format = VK_FORMAT_UNDEFINED;
        VkExtent2D            extent = { 0, 0 };
        const bool known = TargetView(s.target, image, format, extent);
        // A clear of the whole target, or of a target that holds nothing yet, is the next pass's
        // load op; a partial clear of a target with contents opens the pass and clears in place.
        if (!known || Whole(rect, extent) || image->layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
        {
            if (mask & 1u)
            {
                s.clearColourPending = true;
                for (uint32_t i = 0; i < 4; ++i) s.clearColour[i] = colour[i];
            }
            if (mask & 2u) s.clearDepthPending = true;
            return;
        }
        if (!BeginPass()) return;
        ClearInPass(mask, colour, rect);
    }

    VkCommandBuffer Pass()
    {
        if (!EnsureFrame()) return nullptr;
        if (!BeginPass()) return nullptr;
        stall::MainStage("frame:draw");
        return s.slots[s.fi].cmd;
    }

    bool BeginQuery(VkQueryPool pool, uint32_t index, bool precise)
    {
        GxRecording::Drain();
        if (pool == VK_NULL_HANDLE || s.queryActive) return false;
        VkCommandBuffer cmd = Pass();
        if (!cmd) return false;
        s.dapi->CmdBeginQuery(cmd, pool, index, precise ? VK_QUERY_CONTROL_PRECISE_BIT : 0u);
        s.queryActive = true;
        s.queryPool   = pool;
        s.queryIndex  = index;
        ++s.stats.queries;
        return true;
    }

    uint64_t EndQuery()
    {
        GxRecording::Drain();
        if (!s.open) return 0;
        if (s.queryActive && s.passOpen) s.dapi->CmdEndQuery(s.slots[s.fi].cmd, s.queryPool, s.queryIndex);
        s.queryActive = false;
        return s.serial;
    }

    bool QueryActive() { return s.open && s.queryActive; }

    void Flush()
    {
        if (!s.open) return;
        FinishFrame(false);
        ++s.stats.flushes;
    }

    VkRenderPass RenderPass()
    {
        const texture::Image* image  = nullptr;
        VkFormat              format = VK_FORMAT_UNDEFINED;
        VkExtent2D            extent = { 0, 0 };
        if (s.target.image)
        {
            format = s.target.image->format;
        }
        else if (s.scene.handle != VK_NULL_HANDLE)
        {
            format = s.scene.format;
        }
        else if (!TargetView(s.target, image, format, extent))
            return VK_NULL_HANDLE;
        const PassSet* passes = PassesFor(format, s.target.image ? 1u : s.sampleCount);
        return passes ? passes->pass[0] : VK_NULL_HANDLE;
    }

    uint32_t PassSamples() { return s.target.image ? 1u : s.sampleCount; }

    uint32_t PassGeneration() { return s.passGen; }

    VkExtent2D Extent()
    {
        if (s.target.image) return s.target.image->extent;
        return s.scene.handle != VK_NULL_HANDLE ? s.scene.extent : s.extent;
    }

    uint32_t Slot() { return s.fi; }

    uint64_t Serial() { return s.open ? s.serial : s.serial + 1; }

    uint64_t Completed() { return s.completed; }

    uint64_t Submitted() { return s.submitted; }

    bool UsedThisFrame(uint64_t serial) { return s.open && serial == s.serial; }

    bool WaitSerial(uint64_t serial)
    {
        stall::Scope waitSerialScope("frame:WaitSerial");
        if (serial <= s.completed) return true;
        if (serial > s.submitted || !s.dapi) return false;
        for (FrameSlot& slot : s.slots)
        {
            if (slot.serial < serial) continue;
            const VkResult r = stall::WaitFence("retired serial fence", s.device, 1, &slot.fence);
            if (r != VK_SUCCESS)
            {
                Fail("vkWaitForFences (a retired serial)", r);
                return false;
            }
            ++s.stats.serialWaits;
            if (slot.serial > s.completed) s.completed = slot.serial;
            break;
        }
        Poll();
        return serial <= s.completed;
    }

    void RetireBuffer(memory::Buffer& buffer, uint64_t lastUsed)
    {
        if (buffer.handle == VK_NULL_HANDLE && buffer.block.memory == VK_NULL_HANDLE) return;
        Retired e;
        e.buffer = buffer;
        Retire(e, lastUsed);
        buffer = memory::Buffer();
    }

    void RetireImage(texture::Image& image, uint64_t lastUsed)
    {
        if (image.handle == VK_NULL_HANDLE) return;
        ForgetImage(image);
        Retired e;
        e.image = image;
        Retire(e, lastUsed);
        image = texture::Image();
    }

    void RetireRaw(VkFramebuffer framebuffer, VkImageView view, VkImage image, const memory::Block& block, uint64_t lastUsed)
    {
        Retired e;
        e.framebuffer = framebuffer;
        e.view        = view;
        e.rawImage    = image;
        e.rawBlock    = block;
        Retire(e, lastUsed);
    }

    bool Present(bool visible)
    {
        if (s.failed) return false;
        if (!EnsureFrame()) return false;

        if (visible)
        {
            // The scene gets a pass when nothing opened one (its clear colour is then what the
            // window shows), and the present pass puts it on the acquired swapchain image.
            if (!s.sceneTouched)
            {
                const detail::Target kept = s.target;
                SetTarget(nullptr, 0);
                BeginPass();
                EndPass();
                s.target = kept;
            }
            EndPass();
            if (s.scene.handle != VK_NULL_HANDLE && s.scene.layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL && Acquire())
            {
                if (!present::Record(s.slots[s.fi].cmd, s.image, s.fi))
                {
                    // Nothing can be drawn on the acquired image: it is presented as it is rather
                    // than left acquired.
                    if (!s.loggedNoPresent)
                    {
                        s.loggedNoPresent = true;
                        Write(Error, "vulkan: frame: the present pass cannot be recorded; the window shows nothing");
                    }
                }
            }
        }

        FinishFrame(true);
        memory::Tick();

        if (s.rebuild && !s.failed)
        {
            // Out of date, suboptimal, a lost surface or a WM_SIZE: rebuilt once, here, between frames; the
            // caller does the context's half (Rebind) with the window it owns, a lost surface dropped first.
            s.rebuild = false;
            if (s.dapi) s.dapi->DeviceWaitIdle(s.device);
            s.completed = s.submitted;
            CollectRetired(true);
            DropImageObjects();
            if (s.surfaceLost)
            {
                s.surfaceLost = false;
                context::ReleaseWindow();
            }
            return true;
        }
        return false;
    }

    void RequestRebuild()
    {
        // Also with nothing standing (the swapchain went down while the window was minimised): the
        // rebuild at the next Present is what brings it back at the restored size.
        if (s.dapi) s.rebuild = true;
    }

    void ReleaseSwapchain()
    {
        if (!s.dapi || !s.device || !context::Live()) return;
        FinishFrame(true);
        s.dapi->DeviceWaitIdle(s.device);
        s.completed = s.submitted;
        CollectRetired(true);
        DropImageObjects();
        s.rebuild = false;
    }

    void Destroy()
    {
        GxRecording::Drain();
        if (!s.dapi || !s.device) return;
        if (context::Live())
        {
            ReleaseSwapchain();
            DestroyDeviceObjects();
        }
        else
        {
            for (FrameSlot& slot : s.slots) delete[] slot.dedicated;
        }
        delete[] s.retired;
        s = State();
    }

    uint64_t Count() { return s.presentedCount; }

    bool Failed() { return s.failed; }

    void GetStats(Stats& out) { out = s.stats; }
}

// Keep an opaque world layer on the device. Both planes must survive: the
// later character, sky and particle passes still need the original depth.
bool GxRecording::WorldLayer(bool restore)
{
    using namespace gxvk::vk::frame;
    if (SampleCount() > 1 || !s.open || !s.layerSupported || s.queryActive || s.target.image) return false;
    if (!restore) s.layerImage = VK_NULL_HANDLE;
    if (!gxvk::vk::frame::Pass()) return false;
    const Framebuffer& fb = s.fbs[s.passFb];
    if (fb.format != kSceneFormat || fb.layer != 0) return false;
    DepthBuffer& depth = s.depths[fb.depth];
    const VkDeviceSize plane = VkDeviceSize(fb.extent.width) * fb.extent.height * 4;
    if (restore && (s.layerImage != fb.image || s.layer.size != plane * 2)) return false;
    if (!s.layer.handle) {
        if (restore || !memory::CreateBuffer(plane * 2, VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT, memory::Where::DeviceLocal, s.layer)) return false;
    }
    if (s.layer.size != plane * 2) return false;
    EndPass();
    const auto cmd = s.slots[s.fi].cmd;
    const auto& d = *s.dapi;
    VkImageMemoryBarrier barriers[2]{};
    VkBufferImageCopy regions[2]{};
    for (unsigned i = 0; i < 2; ++i) {
        auto& copy = regions[i];
        copy.bufferOffset = i * plane;
        copy.imageSubresource.aspectMask = i ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
        copy.imageSubresource.layerCount = 1;
        copy.imageExtent = {fb.extent.width, fb.extent.height, 1};
        auto& b = barriers[i];
        b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = i ? depth.image : fb.image;
        b.subresourceRange = {copy.imageSubresource.aspectMask, 0, 1, 0, 1};
        if (i && s.depthFormat == VK_FORMAT_D24_UNORM_S8_UINT)
            b.subresourceRange.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
        b.oldLayout = i ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        b.newLayout = restore ? VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        b.srcAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        b.dstAccessMask = restore ? VK_ACCESS_TRANSFER_WRITE_BIT : VK_ACCESS_TRANSFER_READ_BIT;
    }
    // A single cache is shared by all in-flight frames on the graphics queue.
    VkMemoryBarrier order{};
    order.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    order.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT;
    order.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
    d.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0, 1, &order, 0, nullptr, 2, barriers);
    for (unsigned i = 0; i < 2; ++i) {
        auto& b = barriers[i];
        if (restore) d.CmdCopyBufferToImage(cmd, s.layer.handle, b.image, b.newLayout, 1, &regions[i]);
        else d.CmdCopyImageToBuffer(cmd, b.image, b.newLayout, s.layer.handle, 1, &regions[i]);
        std::swap(b.oldLayout, b.newLayout);
        std::swap(b.srcAccessMask, b.dstAccessMask);
    }
    d.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 0, nullptr, 0, nullptr, 2, barriers);
    s.layerImage = fb.image;
    if (restore) gxvk::vk::pipelines::ReserveUniforms(s.fi);
    return true;
}
