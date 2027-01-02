// NVIDIA DLSS Super Resolution through Streamline (Vulkan) for the low-resolution world scene
// (coaUpscaler = 2, or 3 = automatic: DLSS on an NVIDIA adapter, FSR 3.1 elsewhere). The FSR 3.1 path has already
// drawn the motion-vector image from the camera matrices and the world depth: this reads that image, the depth and
// the low-resolution colour, and writes the display-size picture the FSR1 pass then puts into the scene.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame/Internal.hpp"

#include <sl.h>
#include <sl_dlss.h>
#include <sl_helpers_vk.h>

#include <windows.h>

#include <cmath>
#include <cstring>
#include <string>

namespace gxvk::vk::frame::detail
{
    namespace
    {
        struct DlssApi
        {
            sl::Result (*init)(const sl::Preferences&, uint64_t) = nullptr;
            sl::Result (*shutdown)() = nullptr;
            sl::Result (*newFrameToken)(sl::FrameToken*&, const uint32_t*) = nullptr;
            sl::Result (*setConstants)(const sl::Constants&, const sl::FrameToken&, const sl::ViewportHandle&) = nullptr;
            sl::Result (*setTagForFrame)(const sl::FrameToken&, const sl::ViewportHandle&, const sl::ResourceTag*, uint32_t, sl::CommandBuffer*) = nullptr;
            sl::Result (*evaluateFeature)(sl::Feature, const sl::FrameToken&, const sl::BaseStructure**, uint32_t, sl::CommandBuffer*) = nullptr;
            sl::Result (*featureFunction)(sl::Feature, const char*, void*&) = nullptr;
            sl::Result (*featureSupported)(sl::Feature, const sl::AdapterInfo&) = nullptr;
            sl::Result (*setVulkanInfo)(const sl::VulkanInfo&) = nullptr;
            sl::Result (*dlssSetOptions)(const sl::ViewportHandle&, const sl::DLSSOptions&) = nullptr;
        };

        struct DlssState
        {
            bool tried = false;      // slInit was attempted
            bool ready = false;      // DLSS can be evaluated
            bool failed = false;
            uint32_t rw = 0, rh = 0, dw = 0, dh = 0;
            uint32_t frameIndex = 0;
            int mode = -1;           // sl::DLSSMode the options were set for
            bool optionsSet = false;
            DlssApi api;
            sl::ViewportHandle viewport{ 0 };
        };

        DlssState dl;

        bool Inv4(const float m[16], float out[16])
        {
            float a[4][8];
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c) a[r][c] = m[r * 4 + c];
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c) a[r][4 + c] = (r == c) ? 1.0f : 0.0f;
            for (int col = 0; col < 4; ++col)
            {
                int pivot = col;
                for (int r = col + 1; r < 4; ++r)
                    if (std::fabs(a[r][col]) > std::fabs(a[pivot][col])) pivot = r;
                if (std::fabs(a[pivot][col]) < 1e-20f) return false;
                if (pivot != col)
                    for (int c = 0; c < 8; ++c) std::swap(a[col][c], a[pivot][c]);
                const float inv = 1.0f / a[col][col];
                for (int c = 0; c < 8; ++c) a[col][c] *= inv;
                for (int r = 0; r < 4; ++r)
                {
                    if (r == col) continue;
                    const float f = a[r][col];
                    if (f == 0.0f) continue;
                    for (int c = 0; c < 8; ++c) a[r][c] -= f * a[col][c];
                }
            }
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c) out[r * 4 + c] = a[r][4 + c];
            return true;
        }

        sl::Resource MakeResource(const texture::Image& image, VkImageLayout layout, uint32_t width, uint32_t height)
        {
            sl::Resource r(sl::ResourceType::eTex2d, reinterpret_cast<void*>(image.handle), nullptr,
                reinterpret_cast<void*>(image.view), static_cast<uint32_t>(layout));
            r.width = width;
            r.height = height;
            r.nativeFormat = static_cast<uint32_t>(image.format);
            r.mipLevels = 1;
            r.arrayLayers = 1;
            r.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_STORAGE_BIT;
            return r;
        }

        sl::Resource MakeDepthResource(VkImage image, VkImageView view, VkFormat format, uint32_t width, uint32_t height)
        {
            sl::Resource r(sl::ResourceType::eTex2d, reinterpret_cast<void*>(image), nullptr, reinterpret_cast<void*>(view),
                static_cast<uint32_t>(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
            r.width = width;
            r.height = height;
            r.nativeFormat = static_cast<uint32_t>(format);
            r.mipLevels = 1;
            r.arrayLayers = 1;
            r.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
            return r;
        }

        template <typename T>
        bool Resolve(HMODULE m, const char* name, T& out)
        {
            out = reinterpret_cast<T>(GetProcAddress(m, name));
            return out != nullptr;
        }
    }

    bool DlssPreferred()
    {
        static int cached = -1;
        if (cached >= 0) return cached != 0;
        cached = 0;
        const context::Handles* h = context::Get();
        HMODULE vk = h ? GetModuleHandleW(L"vulkan-1.dll") : nullptr;
        auto gipa = vk ? reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(vk, "vkGetInstanceProcAddr")) : nullptr;
        auto props = gipa ? reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(gipa(h->instance, "vkGetPhysicalDeviceProperties")) : nullptr;
        if (props)
        {
            VkPhysicalDeviceProperties p{};
            props(h->physical, &p);
            cached = p.vendorID == 0x10DE ? 1 : 0;   // NVIDIA
        }
        return cached != 0;
    }

    bool DlssRun(VkCommandBuffer cmd, const texture::Image& color, const texture::Image& motion, texture::Image& output,
                 VkImage depthImage, VkFormat depthFormat, VkImageView depthView,
                 uint32_t rw, uint32_t rh, uint32_t dw, uint32_t dh,
                 const float proj[16], const float view[16], const float clipToPrev[16], const float pos[3],
                 float fovY, float nearZ, float farZ, float jitterX, float jitterY, bool reset)
    {
        if (dl.failed) return false;
        if (!cmd || !s.dapi || rw == 0 || rh == 0 || dw == 0 || dh == 0) return false;

        if (!dl.tried)
        {
            dl.tried = true;
            wchar_t exe[MAX_PATH];
            const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
            std::wstring dir(exe, n);
            const size_t slash = dir.find_last_of(L'\\');
            if (slash == std::wstring::npos) { dl.failed = true; return false; }
            dir.resize(slash);
            static std::wstring pluginDir, logDir;
            pluginDir = dir + L"\\Vulkan";
            logDir = dir + L"\\Logs";
            static const wchar_t* paths[1];
            paths[0] = pluginDir.c_str();
            HMODULE m = LoadLibraryW((pluginDir + L"\\sl.interposer.dll").c_str());
            if (!m)
            {
                dl.failed = true;
                Write(Info, "vulkan: dlss: Streamline interposer not loaded from Vulkan\\sl.interposer.dll (%lu)", GetLastError());
                return false;
            }
            const bool ok = Resolve(m, "slInit", dl.api.init) && Resolve(m, "slShutdown", dl.api.shutdown) &&
                Resolve(m, "slGetNewFrameToken", dl.api.newFrameToken) && Resolve(m, "slSetConstants", dl.api.setConstants) &&
                Resolve(m, "slSetTagForFrame", dl.api.setTagForFrame) && Resolve(m, "slEvaluateFeature", dl.api.evaluateFeature) &&
                Resolve(m, "slGetFeatureFunction", dl.api.featureFunction) && Resolve(m, "slIsFeatureSupported", dl.api.featureSupported) &&
                Resolve(m, "slSetVulkanInfo", dl.api.setVulkanInfo);
            if (!ok) { dl.failed = true; Write(Error, "vulkan: dlss: Streamline exports missing"); return false; }

            sl::Preferences pref{};
            pref.logLevel = sl::LogLevel::eDefault;
            pref.pathsToPlugins = paths;
            pref.numPathsToPlugins = 1;
            pref.pathToLogsAndData = logDir.c_str();
            pref.flags = sl::PreferenceFlags::eUseManualHooking | sl::PreferenceFlags::eUseFrameBasedResourceTagging |
                sl::PreferenceFlags::eDisableCLStateTracking;
            sl::Feature features[1] = { sl::kFeatureDLSS };
            pref.featuresToLoad = features;
            pref.numFeaturesToLoad = 1;
            pref.engine = sl::EngineType::eCustom;
            pref.engineVersion = "CoA64";
            pref.projectId = 0;
            pref.renderAPI = sl::RenderAPI::eVulkan;
            sl::Result r = dl.api.init(pref, sl::kSDKVersion);
            if (r != sl::Result::eOk) { dl.failed = true; Write(Error, "vulkan: dlss: slInit failed (%d)", (int)r); return false; }

            const context::Handles* h = context::Get();
            if (!h) { dl.failed = true; return false; }
            sl::VulkanInfo vi{};
            vi.instance = h->instance;
            vi.physicalDevice = h->physical;
            vi.device = h->device;
            vi.graphicsQueueFamily = h->graphicsFamily;
            vi.graphicsQueueIndex = 0;
            vi.computeQueueFamily = h->graphicsFamily;
            vi.computeQueueIndex = 0;
            r = dl.api.setVulkanInfo(vi);
            if (r != sl::Result::eOk) { dl.failed = true; Write(Error, "vulkan: dlss: slSetVulkanInfo failed (%d)", (int)r); return false; }

            sl::AdapterInfo adapter{};
            adapter.vkPhysicalDevice = h->physical;
            r = dl.api.featureSupported(sl::kFeatureDLSS, adapter);
            if (r != sl::Result::eOk) { dl.failed = true; Write(Info, "vulkan: dlss: not supported on this adapter (%d)", (int)r); return false; }
            void* fn = nullptr;
            r = dl.api.featureFunction(sl::kFeatureDLSS, "slDLSSSetOptions", fn);
            if (r != sl::Result::eOk || !fn) { dl.failed = true; Write(Error, "vulkan: dlss: slDLSSSetOptions missing (%d)", (int)r); return false; }
            dl.api.dlssSetOptions = reinterpret_cast<decltype(dl.api.dlssSetOptions)>(fn);
            dl.ready = true;
            Write(Info, "vulkan: dlss: Streamline DLSS ready");
        }
        if (!dl.ready) return false;

        // The DLSS preset follows the render resolution: its optimal render size is what coaRenderScale asks for.
        const float ratio = static_cast<float>(dw) / static_cast<float>(rw);
        const sl::DLSSMode mode = ratio >= 2.5f ? sl::DLSSMode::eUltraPerformance : ratio >= 1.9f ? sl::DLSSMode::eMaxPerformance :
            ratio >= 1.6f ? sl::DLSSMode::eBalanced : ratio >= 1.25f ? sl::DLSSMode::eMaxQuality : sl::DLSSMode::eDLAA;
        if (!dl.optionsSet || dl.mode != static_cast<int>(mode) || dl.rw != rw || dl.rh != rh || dl.dw != dw || dl.dh != dh)
        {
            sl::DLSSOptions opt{};
            opt.mode = mode;
            opt.outputWidth = dw;
            opt.outputHeight = dh;
            opt.colorBuffersHDR = sl::Boolean::eFalse;
            const sl::Result r = dl.api.dlssSetOptions(dl.viewport, opt);
            if (r != sl::Result::eOk) { dl.failed = true; Write(Error, "vulkan: dlss: slDLSSSetOptions failed (%d)", (int)r); return false; }
            dl.optionsSet = true;
            dl.mode = static_cast<int>(mode);
            dl.rw = rw; dl.rh = rh; dl.dw = dw; dl.dh = dh;
            Write(Info, "vulkan: dlss: options mode %d, %ux%u -> %ux%u", (int)mode, rw, rh, dw, dh);
        }

        sl::FrameToken* token = nullptr;
        sl::Result r = dl.api.newFrameToken(token, &dl.frameIndex);
        ++dl.frameIndex;
        if (r != sl::Result::eOk || !token) { Write(Error, "vulkan: dlss: slGetNewFrameToken failed (%d)", (int)r); return false; }

        float clipToCamera[16], prevClipToClip[16];
        if (!Inv4(proj, clipToCamera) || !Inv4(clipToPrev, prevClipToClip)) return false;

        sl::Constants c{};
        std::memcpy(&c.cameraViewToClip, proj, sizeof c.cameraViewToClip);
        std::memcpy(&c.clipToCameraView, clipToCamera, sizeof c.clipToCameraView);
        std::memcpy(&c.clipToPrevClip, clipToPrev, sizeof c.clipToPrevClip);
        std::memcpy(&c.prevClipToClip, prevClipToClip, sizeof c.prevClipToClip);
        float lens[16] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f };   // no lens distortion
        std::memcpy(&c.clipToLensClip, lens, sizeof c.clipToLensClip);
        c.jitterOffset = sl::float2(jitterX, jitterY);
        c.mvecScale = sl::float2(1.0f, 1.0f);   // the motion pass writes pixels
        c.cameraPinholeOffset = sl::float2(0.0f, 0.0f);
        c.cameraPos = sl::float3(pos[0], pos[1], pos[2]);
        c.cameraRight = sl::float3(view[0], view[1], view[2]);
        c.cameraUp = sl::float3(view[4], view[5], view[6]);
        c.cameraFwd = sl::float3(view[8], view[9], view[10]);
        c.cameraNear = nearZ;
        c.cameraFar = farZ;
        c.cameraFOV = fovY;
        c.cameraAspectRatio = static_cast<float>(rw) / static_cast<float>(rh);
        c.depthInverted = sl::Boolean::eTrue;   // the depth the FSR 3.1 pass reads as inverted
        c.cameraMotionIncluded = sl::Boolean::eTrue;
        c.motionVectors3D = sl::Boolean::eFalse;
        c.reset = reset ? sl::Boolean::eTrue : sl::Boolean::eFalse;
        c.orthographicProjection = sl::Boolean::eFalse;
        c.motionVectorsDilated = sl::Boolean::eFalse;
        c.motionVectorsJittered = sl::Boolean::eFalse;
        r = dl.api.setConstants(c, *token, dl.viewport);
        if (r != sl::Result::eOk) { Write(Error, "vulkan: dlss: slSetConstants failed (%d)", (int)r); return false; }

        sl::Resource colorRes = MakeResource(color, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, rw, rh);
        sl::Resource motionRes = MakeResource(motion, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, rw, rh);
        sl::Resource outputRes = MakeResource(output, VK_IMAGE_LAYOUT_GENERAL, dw, dh);
        sl::Resource depthRes = MakeDepthResource(depthImage, depthView, depthFormat, rw, rh);
        sl::Extent render{}; render.top = 0; render.left = 0; render.width = rw; render.height = rh;
        sl::Extent display{}; display.top = 0; display.left = 0; display.width = dw; display.height = dh;
        sl::ResourceTag tags[4];
        uint32_t tagCount = 0;
        tags[tagCount++] = sl::ResourceTag(&depthRes, sl::kBufferTypeDepth, sl::ResourceLifecycle::eOnlyValidNow, &render);
        tags[tagCount++] = sl::ResourceTag(&motionRes, sl::kBufferTypeMotionVectors, sl::ResourceLifecycle::eOnlyValidNow, &render);
        tags[tagCount++] = sl::ResourceTag(&colorRes, sl::kBufferTypeScalingInputColor, sl::ResourceLifecycle::eOnlyValidNow, &render);
        tags[tagCount++] = sl::ResourceTag(&outputRes, sl::kBufferTypeScalingOutputColor, sl::ResourceLifecycle::eOnlyValidNow, &display);
        sl::CommandBuffer* commands = reinterpret_cast<sl::CommandBuffer*>(cmd);
        r = dl.api.setTagForFrame(*token, dl.viewport, tags, tagCount, commands);
        if (r != sl::Result::eOk) { Write(Error, "vulkan: dlss: slSetTagForFrame failed (%d)", (int)r); return false; }
        const sl::BaseStructure* inputs[] = { &dl.viewport };
        r = dl.api.evaluateFeature(sl::kFeatureDLSS, *token, inputs, 1, commands);
        if (r != sl::Result::eOk && r != sl::Result::eWarnOutOfVRAM)
        {
            Write(Error, "vulkan: dlss: slEvaluateFeature failed (%d)", (int)r);
            return false;
        }
        return true;
    }

    void DlssDrop()
    {
        if (dl.api.shutdown && dl.ready) dl.api.shutdown();
        dl = DlssState();
    }
}
