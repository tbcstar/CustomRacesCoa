// FSR 3.1 temporal upscale of the low-resolution world scene (coaRenderScale < 1 and coaUpscaler = 1):
// a motion-vector pass from the depth and the camera matrices, then the FidelityFX FSR 3.1 dispatch
// (ThirdParty/fsr3). The upscaled frame is the source of the FSR1 EASU+RCAS pass that draws the
// display-size scene.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame/Internal.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Shaders/Fsr3MotionSpirv.inc"

#include <ffx_fsr3upscaler.h>
#include <ffx_vk.h>
#include <ffx_wowee_fsr3_permutation_set.h>

#include <cmath>
#include <cstring>
#include <vector>

namespace gxvk::vk::frame::detail
{
    namespace
    {
        // The committed FSR 3.1 permutations were built for this set of options.
        constexpr uint32_t kFsr3Flags = FFX_FSR3UPSCALER_ENABLE_DEPTH_INVERTED;
        static_assert(WOWEE_FSR3_ONLY_INVERTED_DEPTH == 1, "the depth direction must match the built permutations");
        static_assert(WOWEE_FSR3_ONLY_LOW_RESOLUTION_MOTION_VECTORS == 1, "motion vectors at the render size");
        static_assert(WOWEE_FSR3_ONLY_JITTERED_MOTION_VECTORS == 0, "motion vectors without the jitter");

        struct Fsr3State
        {
            bool     wanted = false;   // coaUpscaler asks for FSR 3.1
            bool     ready  = false;   // the context exists for rw x rh -> dw x dh
            bool     failed = false;
            uint32_t rw = 0, rh = 0, dw = 0, dh = 0;
            FfxFsr3UpscalerContext context = {};
            bool contextCreated = false;
            std::vector<unsigned char> scratch;
            bool sharedInit = false;
            bool logged = false;
            texture::Image motion;
            texture::Image output;
            texture::Image dilatedDepth, dilatedMotion, prevNearest;

            // motion-vector pass
            VkShaderModule vert = VK_NULL_HANDLE, frag = VK_NULL_HANDLE;
            VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
            VkPipelineLayout layout = VK_NULL_HANDLE;
            VkDescriptorPool pool = VK_NULL_HANDLE;
            VkSampler sampler = VK_NULL_HANDLE;
            VkDescriptorSet set = VK_NULL_HANDLE;
            VkPipeline pipe = VK_NULL_HANDLE;
            VkRenderPass pipePass = VK_NULL_HANDLE;

            // camera: the unjittered projection of this frame, and the previous frame's view-projection
            bool  havePending = false;
            float pendProj[16] = {}, pendView[16] = {}, pendPos[3] = {};
            float pendFov = 0, pendNear = 0, pendFar = 0;
            bool  haveCur = false, havePrev = false;
            float curVP[16] = {}, prevVP[16] = {}, curPos[3] = {}, prevPos[3] = {};
            float fov = 0, nearZ = 0, farZ = 0;
            float jitterX = 0, jitterY = 0;
            uint64_t frames = 0;
            bool reset = true;
        };
        Fsr3State f3;

        // ---- small row-major 4x4 helpers --------------------------------------------------------
        void Mul4(const float a[16], const float b[16], float out[16])
        {
            float t[16];
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c)
                {
                    float v = 0.0f;
                    for (int k = 0; k < 4; ++k) v += a[r * 4 + k] * b[k * 4 + c];
                    t[r * 4 + c] = v;
                }
            std::memcpy(out, t, sizeof t);
        }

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

        /// Row-major matrix to the column-major order a GLSL mat4 is read from.
        void ToCol(const float m[16], float out[16])
        {
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c) out[c * 4 + r] = m[r * 4 + c];
        }

        float RadicalInverse(uint32_t i, uint32_t base)
        {
            float f = 1.0f, result = 0.0f;
            while (i > 0)
            {
                f /= static_cast<float>(base);
                result += f * static_cast<float>(i % base);
                i /= base;
            }
            return result;
        }

        uint32_t JitterPhaseCount(uint32_t renderWidth, uint32_t displayWidth)
        {
            if (renderWidth == 0) return 8;
            const double ratio = static_cast<double>(displayWidth) / renderWidth;
            const double count = std::round(8.0 * ratio * ratio);
            return count < 8.0 ? 8u : static_cast<uint32_t>(count);
        }

        void ImageBarrier(VkCommandBuffer cmd, VkImage image, VkImageAspectFlags aspect, VkImageLayout from,
                          VkImageLayout to, VkPipelineStageFlags srcStage, VkAccessFlags srcAccess,
                          VkPipelineStageFlags dstStage, VkAccessFlags dstAccess)
        {
            VkImageMemoryBarrier b = {};
            b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            b.srcAccessMask = srcAccess;
            b.dstAccessMask = dstAccess;
            b.oldLayout = from;
            b.newLayout = to;
            b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            b.image = image;
            b.subresourceRange.aspectMask = aspect;
            b.subresourceRange.baseMipLevel = 0;
            b.subresourceRange.levelCount = 1;
            b.subresourceRange.baseArrayLayer = 0;
            b.subresourceRange.layerCount = 1;
            s.dapi->CmdPipelineBarrier(cmd, srcStage, dstStage, 0, 0, nullptr, 0, nullptr, 1, &b);
        }

        bool MotionModule(const uint32_t* words, size_t bytes, VkShaderModule& out, const char* what)
        {
            VkShaderModuleCreateInfo info = {};
            info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            info.codeSize = bytes;
            info.pCode = words;
            const VkResult r = s.dapi->CreateShaderModule(s.device, &info, nullptr, &out);
            if (r != VK_SUCCESS)
            {
                out = VK_NULL_HANDLE;
                if (!f3.logged) { f3.logged = true; Write(Error, "vulkan: fsr3: vkCreateShaderModule (%s) failed: %s", what, ResultName(r)); }
                return false;
            }
            return true;
        }

        bool MotionObjects()
        {
            if (f3.setLayout != VK_NULL_HANDLE) return true;
            const loader::Device& d = *s.dapi;
            VkDescriptorSetLayoutBinding binding = {};
            binding.binding = 0;
            binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            binding.descriptorCount = 1;
            binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
            VkDescriptorSetLayoutCreateInfo setInfo = {};
            setInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            setInfo.bindingCount = 1;
            setInfo.pBindings = &binding;
            VkResult r = d.CreateDescriptorSetLayout(s.device, &setInfo, nullptr, &f3.setLayout);
            if (r != VK_SUCCESS) { if (!f3.logged) { f3.logged = true; Write(Error, "vulkan: fsr3: descriptor set layout failed: %s", ResultName(r)); } return false; }

            VkPushConstantRange range = {};
            range.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
            range.offset = 0;
            range.size = 80;   // mat4 curToPrev + vec4 info
            VkPipelineLayoutCreateInfo layoutInfo = {};
            layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            layoutInfo.setLayoutCount = 1;
            layoutInfo.pSetLayouts = &f3.setLayout;
            layoutInfo.pushConstantRangeCount = 1;
            layoutInfo.pPushConstantRanges = &range;
            r = d.CreatePipelineLayout(s.device, &layoutInfo, nullptr, &f3.layout);
            if (r != VK_SUCCESS) { Write(Error, "vulkan: fsr3: pipeline layout failed: %s", ResultName(r)); return false; }

            VkSamplerCreateInfo sampler = {};
            sampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
            sampler.magFilter = VK_FILTER_NEAREST;
            sampler.minFilter = VK_FILTER_NEAREST;
            sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
            sampler.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sampler.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sampler.maxLod = 0.0f;
            r = d.CreateSampler(s.device, &sampler, nullptr, &f3.sampler);
            if (r != VK_SUCCESS) { Write(Error, "vulkan: fsr3: sampler failed: %s", ResultName(r)); return false; }

            VkDescriptorPoolSize size = {};
            size.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            size.descriptorCount = 1;
            VkDescriptorPoolCreateInfo poolInfo = {};
            poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            poolInfo.maxSets = 1;
            poolInfo.poolSizeCount = 1;
            poolInfo.pPoolSizes = &size;
            r = d.CreateDescriptorPool(s.device, &poolInfo, nullptr, &f3.pool);
            if (r != VK_SUCCESS) { Write(Error, "vulkan: fsr3: descriptor pool failed: %s", ResultName(r)); return false; }

            VkDescriptorSetAllocateInfo alloc = {};
            alloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            alloc.descriptorPool = f3.pool;
            alloc.descriptorSetCount = 1;
            alloc.pSetLayouts = &f3.setLayout;
            r = d.AllocateDescriptorSets(s.device, &alloc, &f3.set);
            if (r != VK_SUCCESS) { Write(Error, "vulkan: fsr3: descriptor set failed: %s", ResultName(r)); return false; }

            if (!MotionModule(kFsr3MotionVert, sizeof kFsr3MotionVert, f3.vert, "vertex")
                || !MotionModule(kFsr3MotionFrag, sizeof kFsr3MotionFrag, f3.frag, "fragment"))
                return false;
            return true;
        }

        bool MotionPipeline(VkRenderPass pass)
        {
            if (f3.pipe != VK_NULL_HANDLE) return f3.pipePass == pass;
            if (!MotionObjects()) return false;
            const loader::Device& d = *s.dapi;
            VkPipelineShaderStageCreateInfo stages[2] = {};
            stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
            stages[0].module = f3.vert;
            stages[0].pName = "main";
            stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[1].module = f3.frag;
            stages[1].pName = "main";
            VkPipelineVertexInputStateCreateInfo vertexInput = {};
            vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            VkPipelineInputAssemblyStateCreateInfo assembly = {};
            assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            VkPipelineViewportStateCreateInfo viewport = {};
            viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            viewport.viewportCount = 1;
            viewport.scissorCount = 1;
            VkPipelineRasterizationStateCreateInfo raster = {};
            raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            raster.polygonMode = VK_POLYGON_MODE_FILL;
            raster.cullMode = VK_CULL_MODE_NONE;
            raster.frontFace = VK_FRONT_FACE_CLOCKWISE;
            raster.lineWidth = 1.0f;
            VkPipelineMultisampleStateCreateInfo multisample = {};
            multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
            VkPipelineColorBlendAttachmentState blendAtt = {};
            blendAtt.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            VkPipelineColorBlendStateCreateInfo blend = {};
            blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            blend.attachmentCount = 1;
            blend.pAttachments = &blendAtt;
            VkDynamicState dyn[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
            VkPipelineDynamicStateCreateInfo dynamic = {};
            dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
            dynamic.dynamicStateCount = 2;
            dynamic.pDynamicStates = dyn;
            VkGraphicsPipelineCreateInfo info = {};
            info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            info.stageCount = 2;
            info.pStages = stages;
            info.pVertexInputState = &vertexInput;
            info.pInputAssemblyState = &assembly;
            info.pViewportState = &viewport;
            info.pRasterizationState = &raster;
            info.pMultisampleState = &multisample;
            info.pColorBlendState = &blend;
            info.pDynamicState = &dynamic;
            info.layout = f3.layout;
            info.renderPass = pass;
            info.subpass = 0;
            const VkResult r = d.CreateGraphicsPipelines(s.device, VK_NULL_HANDLE, 1, &info, nullptr, &f3.pipe);
            if (r != VK_SUCCESS)
            {
                f3.pipe = VK_NULL_HANDLE;
                if (!f3.logged) { f3.logged = true; Write(Error, "vulkan: fsr3: the motion pipeline could not be made: %s", ResultName(r)); }
                return false;
            }
            f3.pipePass = pass;
            return true;
        }

        void Fsr3DestroyImages()
        {
            if (f3.motion.handle != VK_NULL_HANDLE) DropFramebuffersOf(f3.motion.handle, false);
            texture::DestroyIdle(f3.motion);
            texture::DestroyIdle(f3.output);
            texture::DestroyIdle(f3.dilatedDepth);
            texture::DestroyIdle(f3.dilatedMotion);
            texture::DestroyIdle(f3.prevNearest);
            f3.motion = texture::Image();
            f3.output = texture::Image();
            f3.dilatedDepth = texture::Image();
            f3.dilatedMotion = texture::Image();
            f3.prevNearest = texture::Image();
            f3.sharedInit = false;
        }

        void Fsr3Destroy()
        {
            if (f3.contextCreated && s.dapi) ffxFsr3UpscalerContextDestroy(&f3.context);
            f3.contextCreated = false;
            f3.context = FfxFsr3UpscalerContext();
            f3.scratch.clear();
            Fsr3DestroyImages();
            f3.ready = false;
            f3.failed = false;
            f3.haveCur = f3.havePrev = f3.havePending = false;
            f3.reset = true;
        }

        bool Fsr3Ensure(uint32_t rw, uint32_t rh, uint32_t dw, uint32_t dh)
        {
            if (f3.ready && f3.rw == rw && f3.rh == rh && f3.dw == dw && f3.dh == dh) return true;
            if (f3.failed) return false;
            const context::Handles* h = context::Get();
            if (!h || !h->physical || !s.dapi) return false;
            Fsr3Destroy();
            f3.rw = rw; f3.rh = rh; f3.dw = dw; f3.dh = dh;

            if (!texture::CreateTarget(rw, rh, 1, false, VK_FORMAT_R16G16_SFLOAT, f3.motion)
                || !texture::CreateTarget(dw, dh, 1, false, VK_FORMAT_R8G8B8A8_UNORM, f3.output, true)
                || !texture::CreateTarget(rw, rh, 1, false, VK_FORMAT_R32_SFLOAT, f3.dilatedDepth, true)
                || !texture::CreateTarget(rw, rh, 1, false, VK_FORMAT_R16G16_SFLOAT, f3.dilatedMotion, true)
                || !texture::CreateTarget(rw, rh, 1, false, VK_FORMAT_R32_UINT, f3.prevNearest, true))
            {
                f3.failed = true;
                Write(Error, "vulkan: fsr3: the upscaler images could not be made");
                return false;
            }

            VkDeviceContext vkCtx = {};
            vkCtx.vkDevice = s.device;
            vkCtx.vkPhysicalDevice = h->physical;
            vkCtx.vkDeviceProcAddr = h->iapi ? h->iapi->GetDeviceProcAddr : nullptr;

            const size_t scratchSize = ffxGetScratchMemorySizeVK(h->physical, FFX_FSR3UPSCALER_CONTEXT_COUNT);
            f3.scratch.resize(scratchSize);
            FfxInterface backend = {};
            FfxErrorCode rc = ffxGetInterfaceVK(&backend, ffxGetDeviceVK(&vkCtx), f3.scratch.data(), scratchSize, FFX_FSR3UPSCALER_CONTEXT_COUNT);
            if (rc != FFX_OK) { f3.failed = true; Write(Error, "vulkan: fsr3: the FSR 3.1 backend interface is not available (%d)", static_cast<int>(rc)); return false; }

            FfxFsr3UpscalerContextDescription desc = {};
            desc.backendInterface = backend;
            desc.flags = kFsr3Flags;
            desc.maxRenderSize = { rw, rh };
            desc.maxUpscaleSize = { dw, dh };
            rc = ffxFsr3UpscalerContextCreate(&f3.context, &desc);
            if (rc != FFX_OK) { f3.failed = true; Write(Error, "vulkan: fsr3: context creation failed (%d)", static_cast<int>(rc)); return false; }
            f3.contextCreated = true;

            f3.ready = true;
            f3.reset = true;
            Write(Info, "vulkan: fsr3: FSR 3.1 upscaler ready, %ux%u -> %ux%u", rw, rh, dw, dh);
            return true;
        }
    }

    void Fsr3SetWanted(bool on)
    {
        if (f3.wanted == on) return;
        f3.wanted = on;
        f3.reset = true;
        if (!on) f3.havePending = false;
    }

    bool Fsr3SetCamera(float proj[16], const float view[16], const float pos[3], float fovY, float nearZ, float farZ)
    {
        if (!f3.wanted || !proj || !view) return false;
        // The [0,1] projection XformSetProjection renders with (GL range remapped).
        float native[16];
        std::memcpy(native, proj, sizeof native);
        if (native[15] == 0.0f && native[10] != 0.0f)
        {
            const float minZ = -(native[14] / (native[10] + 1.0f));
            const float maxZ = -(native[14] / (native[10] - 1.0f));
            native[10] = maxZ / (maxZ - minZ);
            native[14] = maxZ * minZ / (minZ - maxZ);
        }
        std::memcpy(f3.pendProj, native, sizeof native);
        std::memcpy(f3.pendView, view, sizeof f3.pendView);
        std::memcpy(f3.pendPos, pos, sizeof f3.pendPos);
        f3.pendFov = fovY;
        f3.pendNear = nearZ;
        f3.pendFar = farZ;
        f3.havePending = true;

        if (f3.rw == 0 || f3.dw == 0) return false;
        const uint32_t phases = JitterPhaseCount(f3.rw, f3.dw);
        const uint32_t index = static_cast<uint32_t>(s.serial % phases);
        f3.jitterX = RadicalInverse(index, 2) - 0.5f;
        f3.jitterY = RadicalInverse(index, 3) - 0.5f;
        proj[8] += 2.0f * f3.jitterX / static_cast<float>(f3.rw);   // row 2, col 0: the z term of clip x
        proj[9] -= 2.0f * f3.jitterY / static_cast<float>(f3.rh);   // row 2, col 1: the z term of clip y
        return true;
    }

    void Fsr3CommitCamera()
    {
        if (!f3.wanted || !f3.havePending) return;
        float vp[16];
        Mul4(f3.pendProj, f3.pendView, vp);
        bool reset = f3.reset || !f3.haveCur;
        if (f3.haveCur)
        {
            const float dx = f3.pendPos[0] - f3.curPos[0];
            const float dy = f3.pendPos[1] - f3.curPos[1];
            const float dz = f3.pendPos[2] - f3.curPos[2];
            if (dx * dx + dy * dy + dz * dz > 25.0f) reset = true;   // teleported: the history is an other place
        }
        if (f3.haveCur) { std::memcpy(f3.prevVP, f3.curVP, sizeof f3.prevVP); }
        else            { std::memcpy(f3.prevVP, vp, sizeof f3.prevVP); }
        std::memcpy(f3.curVP, vp, sizeof f3.curVP);
        if (f3.haveCur) std::memcpy(f3.prevPos, f3.curPos, sizeof f3.curPos);
        std::memcpy(f3.curPos, f3.pendPos, sizeof f3.curPos);
        f3.havePrev = f3.haveCur;
        f3.haveCur = true;
        f3.fov = f3.pendFov;
        f3.nearZ = f3.pendNear;
        f3.farZ = f3.pendFar;
        f3.reset = reset;
    }

    void Fsr3Drop()
    {
        if (f3.contextCreated && s.dapi) ffxFsr3UpscalerContextDestroy(&f3.context);
        f3.contextCreated = false;
        f3.context = FfxFsr3UpscalerContext();
        f3.scratch.clear();
        Fsr3DestroyImages();
        if (s.dapi)
        {
            const loader::Device& d = *s.dapi;
            if (f3.pipe != VK_NULL_HANDLE) d.DestroyPipeline(s.device, f3.pipe, nullptr);
            if (f3.layout != VK_NULL_HANDLE) d.DestroyPipelineLayout(s.device, f3.layout, nullptr);
            if (f3.setLayout != VK_NULL_HANDLE) d.DestroyDescriptorSetLayout(s.device, f3.setLayout, nullptr);
            if (f3.vert != VK_NULL_HANDLE) d.DestroyShaderModule(s.device, f3.vert, nullptr);
            if (f3.frag != VK_NULL_HANDLE) d.DestroyShaderModule(s.device, f3.frag, nullptr);
            if (f3.sampler != VK_NULL_HANDLE) d.DestroySampler(s.device, f3.sampler, nullptr);
            if (f3.pool != VK_NULL_HANDLE) d.DestroyDescriptorPool(s.device, f3.pool, nullptr);
        }
        f3.pipe = VK_NULL_HANDLE; f3.layout = VK_NULL_HANDLE; f3.setLayout = VK_NULL_HANDLE;
        f3.vert = VK_NULL_HANDLE; f3.frag = VK_NULL_HANDLE; f3.sampler = VK_NULL_HANDLE; f3.pool = VK_NULL_HANDLE; f3.set = VK_NULL_HANDLE;
        f3.pipePass = VK_NULL_HANDLE;
        f3.ready = false; f3.failed = false;
        f3.haveCur = f3.havePrev = f3.havePending = false;
        f3.reset = true;
    }

    const texture::Image* Fsr3Output()
    {
        return f3.ready && f3.output.handle != VK_NULL_HANDLE ? &f3.output : nullptr;
    }

    bool Fsr3Run(VkCommandBuffer cmd, uint32_t depthIndex)
    {
        if (!f3.wanted || !cmd || !s.dapi) return false;
        if (s.sampleCount != 1) return false;
        if (depthIndex == UINT32_MAX || depthIndex >= s.depthCount) return false;
        const DepthBuffer& dep = s.depths[depthIndex];
        if (dep.image == VK_NULL_HANDLE) return false;
        const texture::Image& color = s.scene;
        const uint32_t rw = color.extent.width, rh = color.extent.height;
        const uint32_t dw = s.sceneLow.extent.width, dh = s.sceneLow.extent.height;
        if (rw == 0 || rh == 0 || dw == 0 || dh == 0) return false;
        if (!f3.haveCur || !f3.havePrev) return false;
        if (!Fsr3Ensure(rw, rh, dw, dh)) return false;

        const loader::Device& d = *s.dapi;
        const VkImageAspectFlags depthAspect = VK_IMAGE_ASPECT_DEPTH_BIT;
        const VkPipelineStageFlags compute = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;

        // ---- the motion-vector pass: curToPrev * clip(cur) -> uv delta in pixels -----------------
        ImageBarrier(cmd, dep.image, depthAspect, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                     VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                     VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
                     VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | compute, VK_ACCESS_SHADER_READ_BIT);

        float inv[16], rel[16];
        if (!Inv4(f3.curVP, inv)) return false;
        Mul4(f3.prevVP, inv, rel);
        struct Push
        {
            float curToPrev[16];
            float info[4];
        } push = {};
        ToCol(rel, push.curToPrev);
        push.info[0] = static_cast<float>(rw);
        push.info[1] = static_cast<float>(rh);

        bool ok = false;
        SetTarget(&f3.motion, 0);
        if (VkCommandBuffer mcmd = Pass())
        {
            if (MotionPipeline(RenderPass()))
            {
                VkDescriptorImageInfo image = {};
                image.sampler = f3.sampler;
                image.imageView = dep.sampledView != VK_NULL_HANDLE ? dep.sampledView : dep.view;
                image.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                VkWriteDescriptorSet write = {};
                write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                write.dstSet = f3.set;
                write.dstBinding = 0;
                write.descriptorCount = 1;
                write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                write.pImageInfo = &image;
                d.UpdateDescriptorSets(s.device, 1, &write, 0, nullptr);

                d.CmdBindPipeline(mcmd, VK_PIPELINE_BIND_POINT_GRAPHICS, f3.pipe);
                d.CmdBindDescriptorSets(mcmd, VK_PIPELINE_BIND_POINT_GRAPHICS, f3.layout, 0, 1, &f3.set, 0, nullptr);
                d.CmdPushConstants(mcmd, f3.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
                VkViewport viewport = {};
                viewport.width = static_cast<float>(rw);
                viewport.height = static_cast<float>(rh);
                viewport.maxDepth = 1.0f;
                VkRect2D scissor = {};
                scissor.extent = { rw, rh };
                d.CmdSetViewport(mcmd, 0, 1, &viewport);
                d.CmdSetScissor(mcmd, 0, 1, &scissor);
                d.CmdDraw(mcmd, 3, 1, 0, 0);
                ok = true;
            }
            EndPass();
        }
        SetTarget(nullptr, 0);
        if (!ok)
        {
            ImageBarrier(cmd, dep.image, depthAspect, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                         VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, compute, VK_ACCESS_SHADER_READ_BIT,
                         VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                         VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
            return false;
        }

        // r55: DLSS on NVIDIA reads the same motion image and writes the same output image.
        if (s.upscalerDlss)
        {
            const bool done = DlssRun(cmd, color, f3.motion, f3.output, dep.image, s.depthFormat,
                dep.sampledView != VK_NULL_HANDLE ? dep.sampledView : dep.view, rw, rh, dw, dh,
                f3.pendProj, f3.pendView, rel, f3.curPos, f3.fov, f3.nearZ, f3.farZ, f3.jitterX, f3.jitterY, f3.reset);
            ImageBarrier(cmd, dep.image, depthAspect, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                         VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, compute, VK_ACCESS_SHADER_READ_BIT,
                         VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                         VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
            if (done)
            {
                ImageBarrier(cmd, f3.output.handle, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL,
                             VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute, VK_ACCESS_SHADER_WRITE_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
                f3.reset = false;
            }
            return done;
        }

        // ---- the FSR 3.1 dispatch ----------------------------------------------------------------
        ImageBarrier(cmd, f3.output.handle, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                     VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, compute, VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT);
        if (!f3.sharedInit)
        {
            for (VkImage img : { f3.dilatedDepth.handle, f3.dilatedMotion.handle, f3.prevNearest.handle })
                ImageBarrier(cmd, img, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                             VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, compute | VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT);
            f3.sharedInit = true;
            f3.reset = true;
        }

        auto resource = [](VkImage image, VkFormat format, uint32_t w, uint32_t h, uint32_t usage, uint32_t state)
        {
            FfxApiResourceDescription desc = {};
            desc.type = FFX_API_RESOURCE_TYPE_TEXTURE2D;
            desc.format = ffxGetSurfaceFormatVK(format);
            desc.width = w;
            desc.height = h;
            desc.depth = 1;
            desc.mipCount = 1;
            desc.flags = FFX_API_RESOURCE_FLAGS_NONE;
            desc.usage = usage;
            return ffxGetResourceVK(reinterpret_cast<void*>(image), desc, nullptr, static_cast<FfxApiResourceState>(state));
        };

        FfxFsr3UpscalerDispatchDescription dd = {};
        dd.commandList = ffxGetCommandListVK(cmd);
        dd.color = resource(color.handle, color.format, rw, rh, FFX_API_RESOURCE_USAGE_READ_ONLY, FFX_API_RESOURCE_STATE_COMPUTE_READ);
        dd.depth = resource(dep.image, s.depthFormat, rw, rh, FFX_API_RESOURCE_USAGE_DEPTHTARGET, FFX_API_RESOURCE_STATE_COMPUTE_READ);
        dd.motionVectors = resource(f3.motion.handle, f3.motion.format, rw, rh, FFX_API_RESOURCE_USAGE_READ_ONLY, FFX_API_RESOURCE_STATE_COMPUTE_READ);
        dd.output = resource(f3.output.handle, f3.output.format, dw, dh, FFX_API_RESOURCE_USAGE_UAV, FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
        dd.dilatedDepth = resource(f3.dilatedDepth.handle, f3.dilatedDepth.format, rw, rh, FFX_API_RESOURCE_USAGE_UAV, FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
        dd.dilatedMotionVectors = resource(f3.dilatedMotion.handle, f3.dilatedMotion.format, rw, rh, FFX_API_RESOURCE_USAGE_UAV, FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
        dd.reconstructedPrevNearestDepth = resource(f3.prevNearest.handle, f3.prevNearest.format, rw, rh, FFX_API_RESOURCE_USAGE_UAV, FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
        dd.jitterOffset = { f3.jitterX, f3.jitterY };
        dd.motionVectorScale = { 1.0f, 1.0f };   // the motion pass writes pixels
        dd.renderSize = { rw, rh };
        dd.upscaleSize = { dw, dh };
        dd.enableSharpening = false;
        dd.sharpness = 0.0f;
        dd.frameTimeDelta = 16.7f;
        dd.preExposure = 1.0f;
        dd.reset = f3.reset;
        dd.cameraNear = f3.nearZ;
        dd.cameraFar = f3.farZ;
        dd.cameraFovAngleVertical = f3.fov;
        dd.viewSpaceToMetersFactor = 1.0f;
        dd.flags = 0;
        const FfxErrorCode rc = ffxFsr3UpscalerContextDispatch(&f3.context, &dd);

        ImageBarrier(cmd, f3.output.handle, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     compute, VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT,
                     VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
        ImageBarrier(cmd, dep.image, depthAspect, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, compute, VK_ACCESS_SHADER_READ_BIT,
                     VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                     VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);

        if (rc != FFX_OK)
        {
            if (!f3.logged) { f3.logged = true; Write(Error, "vulkan: fsr3: dispatch failed (%d)", static_cast<int>(rc)); }
            return false;
        }
        f3.reset = false;
        f3.frames++;
        return true;
    }
}
