// The FSR1 world upscale: one full-screen pass from the low-resolution world scene to the display-size
// scene (EASU + RCAS in one fragment shader, see Shaders/Fsr1.frag). Only used while coaRenderScale < 1.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame/Internal.hpp"

#include "Engine/Source/Gx/CGxDeviceVulkan/Shaders/Fsr1Spirv.inc"

namespace gxvk::vk::frame::detail
{
    namespace
    {
        struct UpscaleState
        {
            VkShaderModule        vert     = VK_NULL_HANDLE;
            VkShaderModule        frag     = VK_NULL_HANDLE;
            VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
            VkPipelineLayout      layout   = VK_NULL_HANDLE;
            VkDescriptorPool      pool     = VK_NULL_HANDLE;
            VkSampler             sampler  = VK_NULL_HANDLE;
            VkDescriptorSet       sets[2]  = {};
            VkPipeline            pipe     = VK_NULL_HANDLE;
            VkRenderPass          pass     = VK_NULL_HANDLE;
            bool                  failed   = false;
            bool                  logged   = false;
        };
        UpscaleState u;

        bool UpscaleModule(const uint32_t* words, size_t bytes, VkShaderModule& out, const char* what)
        {
            VkShaderModuleCreateInfo info = {};
            info.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            info.codeSize = bytes;
            info.pCode    = words;
            const VkResult r = s.dapi->CreateShaderModule(s.device, &info, nullptr, &out);
            if (r != VK_SUCCESS)
            {
                out = VK_NULL_HANDLE;
                Write(Error, "vulkan: fsr1: vkCreateShaderModule (%s) failed: %s", what, ResultName(r));
                return false;
            }
            return true;
        }

        bool UpscaleObjects()
        {
            if (u.setLayout != VK_NULL_HANDLE) return true;
            const loader::Device& d = *s.dapi;
            VkDescriptorSetLayoutBinding binding = {};
            binding.binding         = 0;
            binding.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            binding.descriptorCount = 1;
            binding.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;
            VkDescriptorSetLayoutCreateInfo setInfo = {};
            setInfo.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            setInfo.bindingCount = 1;
            setInfo.pBindings    = &binding;
            VkResult r = d.CreateDescriptorSetLayout(s.device, &setInfo, nullptr, &u.setLayout);
            if (r != VK_SUCCESS) { Write(Error, "vulkan: fsr1: descriptor set layout failed: %s", ResultName(r)); return false; }

            VkPushConstantRange range = {};
            range.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
            range.offset     = 0;
            range.size       = 48;
            VkPipelineLayoutCreateInfo layoutInfo = {};
            layoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            layoutInfo.setLayoutCount         = 1;
            layoutInfo.pSetLayouts            = &u.setLayout;
            layoutInfo.pushConstantRangeCount = 1;
            layoutInfo.pPushConstantRanges    = &range;
            r = d.CreatePipelineLayout(s.device, &layoutInfo, nullptr, &u.layout);
            if (r != VK_SUCCESS) { Write(Error, "vulkan: fsr1: pipeline layout failed: %s", ResultName(r)); return false; }

            VkSamplerCreateInfo sampler = {};
            sampler.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
            sampler.magFilter    = VK_FILTER_NEAREST;
            sampler.minFilter    = VK_FILTER_NEAREST;
            sampler.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_NEAREST;
            sampler.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sampler.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sampler.maxLod       = 0.0f;
            r = d.CreateSampler(s.device, &sampler, nullptr, &u.sampler);
            if (r != VK_SUCCESS) { Write(Error, "vulkan: fsr1: sampler failed: %s", ResultName(r)); return false; }

            VkDescriptorPoolSize size = {};
            size.type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            size.descriptorCount = 2;
            VkDescriptorPoolCreateInfo poolInfo = {};
            poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            poolInfo.maxSets       = 2;
            poolInfo.poolSizeCount = 1;
            poolInfo.pPoolSizes    = &size;
            r = d.CreateDescriptorPool(s.device, &poolInfo, nullptr, &u.pool);
            if (r != VK_SUCCESS) { Write(Error, "vulkan: fsr1: descriptor pool failed: %s", ResultName(r)); return false; }
            for (uint32_t i = 0; i < 2; ++i)
            {
                VkDescriptorSetAllocateInfo alloc = {};
                alloc.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
                alloc.descriptorPool     = u.pool;
                alloc.descriptorSetCount = 1;
                alloc.pSetLayouts        = &u.setLayout;
                r = d.AllocateDescriptorSets(s.device, &alloc, &u.sets[i]);
                if (r != VK_SUCCESS) { u.sets[i] = VK_NULL_HANDLE; Write(Error, "vulkan: fsr1: descriptor set failed: %s", ResultName(r)); return false; }
            }
            if (!UpscaleModule(kFsr1Vert, sizeof kFsr1Vert, u.vert, "Fsr1.vert")
                || !UpscaleModule(kFsr1Frag, sizeof kFsr1Frag, u.frag, "Fsr1.frag"))
                return false;
            return true;
        }

        bool UpscalePipeline(VkRenderPass pass)
        {
            if (u.pipe != VK_NULL_HANDLE && u.pass == pass) return true;
            if (u.pipe != VK_NULL_HANDLE && s.dapi)
            {
                s.dapi->DestroyPipeline(s.device, u.pipe, nullptr);
                u.pipe = VK_NULL_HANDLE;
                u.pass = VK_NULL_HANDLE;
            }
            if (!UpscaleObjects()) return false;
            const loader::Device& d = *s.dapi;
            VkPipelineShaderStageCreateInfo stages[2] = {};
            stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
            stages[0].module = u.vert;
            stages[0].pName  = "main";
            stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[1].module = u.frag;
            stages[1].pName  = "main";
            VkPipelineVertexInputStateCreateInfo vertexInput = {};
            vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            VkPipelineInputAssemblyStateCreateInfo assembly = {};
            assembly.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            VkPipelineViewportStateCreateInfo viewport = {};
            viewport.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            viewport.viewportCount = 1;
            viewport.scissorCount  = 1;
            VkPipelineRasterizationStateCreateInfo raster = {};
            raster.sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            raster.polygonMode = VK_POLYGON_MODE_FILL;
            raster.cullMode    = VK_CULL_MODE_NONE;
            raster.frontFace   = VK_FRONT_FACE_CLOCKWISE;
            raster.lineWidth   = 1.0f;
            VkPipelineMultisampleStateCreateInfo multisample = {};
            multisample.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
            VkPipelineColorBlendAttachmentState blend = {};
            blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            VkPipelineColorBlendStateCreateInfo blending = {};
            blending.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            blending.attachmentCount = 1;
            blending.pAttachments    = &blend;
            const VkDynamicState dynamics[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
            VkPipelineDynamicStateCreateInfo dynamic = {};
            dynamic.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
            dynamic.dynamicStateCount = 2;
            dynamic.pDynamicStates    = dynamics;
            VkGraphicsPipelineCreateInfo info = {};
            info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            info.stageCount          = 2;
            info.pStages             = stages;
            info.pVertexInputState   = &vertexInput;
            info.pInputAssemblyState = &assembly;
            info.pViewportState      = &viewport;
            info.pRasterizationState = &raster;
            info.pMultisampleState   = &multisample;
            info.pColorBlendState    = &blending;
            info.pDynamicState       = &dynamic;
            info.layout              = u.layout;
            info.renderPass          = pass;
            info.subpass             = 0;
            const VkResult r = d.CreateGraphicsPipelines(s.device, VK_NULL_HANDLE, 1, &info, nullptr, &u.pipe);
            if (r != VK_SUCCESS)
            {
                u.pipe = VK_NULL_HANDLE;
                if (!u.logged) { u.logged = true; Write(Error, "vulkan: fsr1: the upscale pipeline could not be made: %s", ResultName(r)); }
                return false;
            }
            u.pass = pass;
            return true;
        }
    }

    void UpscaleDrop()
    {
        if (!s.dapi || !s.device) return;
        const loader::Device& d = *s.dapi;
        if (u.pipe != VK_NULL_HANDLE) d.DestroyPipeline(s.device, u.pipe, nullptr);
        if (u.layout != VK_NULL_HANDLE) d.DestroyPipelineLayout(s.device, u.layout, nullptr);
        if (u.setLayout != VK_NULL_HANDLE) d.DestroyDescriptorSetLayout(s.device, u.setLayout, nullptr);
        if (u.vert != VK_NULL_HANDLE) d.DestroyShaderModule(s.device, u.vert, nullptr);
        if (u.frag != VK_NULL_HANDLE) d.DestroyShaderModule(s.device, u.frag, nullptr);
        if (u.sampler != VK_NULL_HANDLE) d.DestroySampler(s.device, u.sampler, nullptr);
        if (u.pool != VK_NULL_HANDLE) d.DestroyDescriptorPool(s.device, u.pool, nullptr);
        u = UpscaleState();
    }

    /// Draws the low-resolution source over the whole (already open) target pass. The caller has
    /// opened the pass on target and has the command buffer. Returns false (and leaves the target
    /// as it was) when the pipeline cannot be made.
    bool UpscaleScene(VkCommandBuffer cmd, const texture::Image& target, const texture::Image& source)
    {
        if (!cmd || !s.dapi || target.handle == VK_NULL_HANDLE || source.handle == VK_NULL_HANDLE) return false;
        if (u.failed) return false;
        if (!UpscalePipeline(RenderPass())) { u.failed = true; return false; }
        const loader::Device& d = *s.dapi;
        VkDescriptorImageInfo image = {};
        image.sampler     = u.sampler;
        image.imageView   = source.view;
        image.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkWriteDescriptorSet write = {};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = u.sets[s.fi & 1u];
        write.dstBinding      = 0;
        write.descriptorCount = 1;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo      = &image;
        d.UpdateDescriptorSets(s.device, 1, &write, 0, nullptr);

        struct Push
        {
            float inInfo[4];
            float outInfo[4];
            float sharp[4];
        } push = {};
        push.inInfo[0]  = static_cast<float>(source.extent.width);
        push.inInfo[1]  = static_cast<float>(source.extent.height);
        push.inInfo[2]  = 1.0f / static_cast<float>(source.extent.width);
        push.inInfo[3]  = 1.0f / static_cast<float>(source.extent.height);
        push.outInfo[0] = static_cast<float>(target.extent.width);
        push.outInfo[1] = static_cast<float>(target.extent.height);
        push.outInfo[2] = 1.0f / static_cast<float>(target.extent.width);
        push.outInfo[3] = 1.0f / static_cast<float>(target.extent.height);
        push.sharp[0]   = 0.2f;

        d.CmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, u.pipe);
        d.CmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, u.layout, 0, 1, &u.sets[s.fi & 1u], 0, nullptr);
        d.CmdPushConstants(cmd, u.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
        VkViewport viewport = {};
        viewport.width    = static_cast<float>(target.extent.width);
        viewport.height   = static_cast<float>(target.extent.height);
        viewport.maxDepth = 1.0f;
        VkRect2D scissor = {};
        scissor.extent = target.extent;
        d.CmdSetViewport(cmd, 0, 1, &viewport);
        d.CmdSetScissor(cmd, 0, 1, &scissor);
        d.CmdDraw(cmd, 3, 1, 0, 0);
        return true;
    }
}
