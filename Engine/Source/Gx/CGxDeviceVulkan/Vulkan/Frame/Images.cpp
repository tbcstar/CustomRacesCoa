// The swapchain-derived objects: the image list, the per-image views and semaphores, the scene image
// at the swapchain's size and the present pass over them, and the acquire.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame/Internal.hpp"

#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Present.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Stall.hpp"

namespace gxvk::vk::frame::detail
{
    namespace present = gxvk::vk::present;
    namespace stall   = gxvk::vk::stall;

    /// Destroys what names the swapchain: the views, the semaphores, the present pass's framebuffers,
    /// the scene image and the framebuffers over it. The caller has waited for the device.
    void DropImageObjects()
    {
        if (!s.dapi || !s.device) return;
        const loader::Device& d = *s.dapi;
        present::Drop();
        memory::DestroyBuffer(s.layer);
        s.layerImage = VK_NULL_HANDLE;
        if (s.scene.handle != VK_NULL_HANDLE)
        {
            DropFramebuffersOf(s.scene.handle, false);
            texture::DestroyIdle(s.scene);
        }
        if (s.sceneMS.handle != VK_NULL_HANDLE)
        {
            DropFramebuffersOf(s.sceneMS.handle, false);
            texture::DestroyIdle(s.sceneMS);
        }
        if (s.sceneLow.handle != VK_NULL_HANDLE)
        {
            DropFramebuffersOf(s.sceneLow.handle, false);
            texture::DestroyIdle(s.sceneLow);
        }
        if (s.sceneLowMS.handle != VK_NULL_HANDLE)
        {
            DropFramebuffersOf(s.sceneLowMS.handle, false);
            texture::DestroyIdle(s.sceneLowMS);
        }
        UpscaleDrop();
        Fsr3Drop();
        for (uint32_t i = 0; i < kMaxImages; ++i)
        {
            if (s.views[i] != VK_NULL_HANDLE) d.DestroyImageView(s.device, s.views[i], nullptr);
            if (s.renderFinished[i] != VK_NULL_HANDLE) d.DestroySemaphore(s.device, s.renderFinished[i], nullptr);
            s.views[i]          = VK_NULL_HANDLE;
            s.renderFinished[i] = VK_NULL_HANDLE;
            s.imagesInFlight[i] = VK_NULL_HANDLE;
            s.images[i]         = VK_NULL_HANDLE;
        }
        s.imageCount = 0;
        s.extent     = VkExtent2D{ 0, 0 };
        s.swapGen    = UINT32_MAX;
    }

    /// The image list, the per-image views and semaphores, the scene image and the present pass for
    /// the swapchain that stands now.
    bool EnsureImageObjects(const context::Handles& h)
    {
        if (s.swapGen == context::SwapchainGeneration() && s.imageCount) return true;
        const loader::Device& d = *h.dapi;
        if (s.imageCount || s.scene.handle != VK_NULL_HANDLE)
        {
            // Earlier frames may still be presenting from these images or drawing into the scene, so only the
            // submitted frames' retirements are collected (the open frame may have named a retired resource).
            d.DeviceWaitIdle(s.device);
            s.completed = s.submitted;
            CollectRetired(false);
            DropImageObjects();
        }
        if (s.sampleCount != s.wantedSamples)
        {
            DestroyTargets();
            s.sampleCount = s.wantedSamples;
        }
        if (!ChooseDepthFormat(h)) return false;

        uint32_t count = 0;
        VkResult r = d.GetSwapchainImagesKHR(s.device, h.swapchain, &count, nullptr);
        if (r != VK_SUCCESS || count == 0 || count > kMaxImages)
        {
            Write(Error, "vulkan: frame: the swapchain has %u image(s) (%s); at most %u are tracked", count, ResultName(r), kMaxImages);
            s.failed = true;
            return false;
        }
        r = d.GetSwapchainImagesKHR(s.device, h.swapchain, &count, s.images);
        if (r != VK_SUCCESS)
        {
            Fail("vkGetSwapchainImagesKHR", r);
            return false;
        }

        VkSemaphoreCreateInfo sem = {};
        sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        for (uint32_t i = 0; i < count; ++i)
        {
            VkImageViewCreateInfo view = {};
            view.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            view.image    = s.images[i];
            view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view.format   = h.format;
            view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            view.subresourceRange.levelCount = 1;
            view.subresourceRange.layerCount = 1;
            r = d.CreateImageView(s.device, &view, nullptr, &s.views[i]);
            if (r != VK_SUCCESS)
            {
                s.views[i] = VK_NULL_HANDLE;
                Fail("vkCreateImageView", r);
                return false;
            }
            // Per IMAGE, not per frame: only re-acquiring an image proves its present consumed it.
            r = d.CreateSemaphore(s.device, &sem, nullptr, &s.renderFinished[i]);
            if (r != VK_SUCCESS)
            {
                s.renderFinished[i] = VK_NULL_HANDLE;
                Fail("vkCreateSemaphore (render finished)", r);
                return false;
            }
        }
        s.imageCount = count;
        s.extent     = h.extent;
        s.format     = h.format;
        s.swapGen    = context::SwapchainGeneration();

        // The scene: the engine's back buffer, an offscreen image of the swapchain's size that every draw
        // lands on and the present pass shows, born UNDEFINED; without it nothing is drawn and the frame retries.
        if (!texture::CreateTarget(h.extent.width, h.extent.height, 1, false, kSceneFormat, s.scene))
        {
            if (!s.loggedNoScene)
            {
                s.loggedNoScene = true;
                Write(Error, "vulkan: frame: the scene image (%ux%u) could not be made; nothing reaches the window", h.extent.width, h.extent.height);
            }
            DropImageObjects();
            return false;
        }
        if (s.sampleCount > 1 && !texture::CreateMultisampledTarget(h.extent.width, h.extent.height, kSceneFormat, s.sampleCount, s.sceneMS))
        {
            Write(Warn, "vulkan: frame: a %ux multisampled scene image could not be made; the scene falls back to one sample", s.sampleCount);
            s.sampleCount = 1;
            s.wantedSamples = 1;
        }
        // The low-resolution scene the world is drawn into while coaRenderScale < 1; the FSR1 pass takes
        // it back to the display size at the end of the world. Its depth is the ordinary one of its size.
        if (s.scaleEnabled && s.scene.handle != VK_NULL_HANDLE)
        {
            const uint32_t lw = (h.extent.width * s.scaleFactor + 0.5f) < 1.0f ? 1u : static_cast<uint32_t>(h.extent.width * s.scaleFactor + 0.5f);
            const uint32_t lh = (h.extent.height * s.scaleFactor + 0.5f) < 1.0f ? 1u : static_cast<uint32_t>(h.extent.height * s.scaleFactor + 0.5f);
            if (texture::CreateTarget(lw, lh, 1, false, kSceneFormat, s.sceneLow)
                && (s.sampleCount <= 1 || texture::CreateMultisampledTarget(lw, lh, kSceneFormat, s.sampleCount, s.sceneLowMS)))
            {
                Write(Info, "vulkan: frame: world render scale %.2f: a %ux%u scene beside the %ux%u one", s.scaleFactor, lw, lh, h.extent.width, h.extent.height);
            }
            else
            {
                Write(Warn, "vulkan: frame: the low-resolution scene (%ux%u) could not be made; the world stays at the display size", lw, lh);
                if (s.sceneLow.handle != VK_NULL_HANDLE) { DropFramebuffersOf(s.sceneLow.handle, false); texture::DestroyIdle(s.sceneLow); }
                if (s.sceneLowMS.handle != VK_NULL_HANDLE) { DropFramebuffersOf(s.sceneLowMS.handle, false); texture::DestroyIdle(s.sceneLowMS); }
                s.scaleEnabled = false;
                s.scaleFactor  = 1.0f;
            }
        }
        if (!present::Rebuild(h.format, h.extent, s.views, count, s.scene.view) && !s.loggedNoPresent)
        {
            s.loggedNoPresent = true;
            Write(Error, "vulkan: frame: the present pass could not be built; the scene is drawn but never shown");
        }
        return true;
    }

    /// The acquire, once a frame, for the present.
    bool Acquire()
    {
        stall::Scope acquireScope("frame:Acquire");
        if (s.acquired) return true;
        if (s.noImage) return false;
        const context::Handles* h = context::Get();
        FrameSlot&              slot = s.slots[s.fi];
        if (!h || h->swapchain == VK_NULL_HANDLE || h->extent.width == 0 || h->extent.height == 0)
        {
            s.noImage = true;
            if (h) s.rebuild = true;
            ++s.stats.noImage;
            return false;
        }
        if (!EnsureImageObjects(*h))
        {
            s.noImage = true;
            ++s.stats.noImage;
            return false;
        }
        // A bounded wait: a surface in a fullscreen handoff may hold the acquire, and the frame then goes on
        // without an image; OUT_OF_DATE rebuilds, SURFACE_LOST rebuilds the surface too.
        uint32_t image = 0;
        VkResult r = s.dapi->AcquireNextImageKHR(s.device, h->swapchain, kAcquireTimeoutNs, slot.imageAvailable, VK_NULL_HANDLE, &image);
        if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_ERROR_SURFACE_LOST_KHR || r == VK_TIMEOUT || r == VK_NOT_READY)
        {
            s.noImage = true;
            if (r != VK_TIMEOUT && r != VK_NOT_READY) s.rebuild = true;
            if (r == VK_ERROR_SURFACE_LOST_KHR) s.surfaceLost = true;
            ++s.stats.noImage;
            if (r != VK_ERROR_OUT_OF_DATE_KHR) Write(Debug, "vulkan: frame: vkAcquireNextImageKHR answered %s; no image this frame", ResultName(r));
            return false;
        }
        if (r == VK_SUBOPTIMAL_KHR) s.rebuild = true;
        else if (r != VK_SUCCESS)
        {
            Fail("vkAcquireNextImageKHR", r);
            return false;
        }
        if (image >= s.imageCount)
        {
            s.failed = true;
            return false;
        }
        if (s.imagesInFlight[image] != VK_NULL_HANDLE && s.imagesInFlight[image] != slot.fence)
        {
            const VkResult wait = stall::WaitFence("images in flight fence", s.device, 1, &s.imagesInFlight[image]);
            if (wait != VK_SUCCESS)
            {
                Fail("vkWaitForFences (images in flight)", wait);
                return false;
            }
        }
        s.imagesInFlight[image] = slot.fence;
        s.image    = image;
        s.acquired = true;
        return true;
    }
}
