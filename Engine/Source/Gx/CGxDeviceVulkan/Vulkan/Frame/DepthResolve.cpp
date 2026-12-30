// Resolving the multisampled scene depth: a compute pass stores sample 0 of the multisampled depth
// image in a float buffer and the transfer stage copies that buffer into the effect's depth image.
// (No vkCmdCopyImage can read a multisampled depth attachment, and depth formats are not storage
// images); the single-sample scene keeps the plain image copy in Readback.cpp.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame/Internal.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame/DepthResolveSpirv.inc"

using namespace gxvk::vk::frame::detail;

namespace
{
    constexpr VkPipelineStageFlags kReaders = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    constexpr uint32_t kGroup = 8;

    struct Resolver
    {
        VkDevice              device    = VK_NULL_HANDLE;
        VkShaderModule        shader    = VK_NULL_HANDLE;
        VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
        VkPipelineLayout      layout    = VK_NULL_HANDLE;
        VkPipeline            pipeline  = VK_NULL_HANDLE;
        VkSampler             sampler   = VK_NULL_HANDLE;
        VkDescriptorPool      pool      = VK_NULL_HANDLE;
        VkDescriptorSet       set       = VK_NULL_HANDLE;
        memory::Buffer        buffer;
        VkExtent2D            extent    = { 0, 0 };
        bool                  failed    = false;
    };

    Resolver g;

    void DestroyObjects()
    {
        if (g.device != VK_NULL_HANDLE && s.dapi && s.device == g.device)
        {
            const loader::Device& d = *s.dapi;
            if (g.pool != VK_NULL_HANDLE) d.DestroyDescriptorPool(g.device, g.pool, nullptr);
            if (g.pipeline != VK_NULL_HANDLE) d.DestroyPipeline(g.device, g.pipeline, nullptr);
            if (g.layout != VK_NULL_HANDLE) d.DestroyPipelineLayout(g.device, g.layout, nullptr);
            if (g.setLayout != VK_NULL_HANDLE) d.DestroyDescriptorSetLayout(g.device, g.setLayout, nullptr);
            if (g.shader != VK_NULL_HANDLE) d.DestroyShaderModule(g.device, g.shader, nullptr);
            if (g.sampler != VK_NULL_HANDLE) d.DestroySampler(g.device, g.sampler, nullptr);
            memory::DestroyBuffer(g.buffer);
        }
        g = Resolver();
    }

    bool CreateObjects()
    {
        if (g.pipeline != VK_NULL_HANDLE && g.device == s.device) return true;
        if (g.device != s.device) g = Resolver();   // a new VkDevice: the old objects died with it
        if (g.failed) return false;
        const loader::Device& d = *s.dapi;
        g.device = s.device;
        bool ok = true;

        VkShaderModuleCreateInfo sm = {};
        sm.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        sm.codeSize = sizeof(kDepthResolveSpv);
        sm.pCode    = kDepthResolveSpv;
        ok = d.CreateShaderModule(s.device, &sm, nullptr, &g.shader) == VK_SUCCESS;

        VkDescriptorSetLayoutBinding bind[2] = {};
        bind[0].binding         = 0;
        bind[0].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bind[0].descriptorCount = 1;
        bind[0].stageFlags      = VK_SHADER_STAGE_COMPUTE_BIT;
        bind[1].binding         = 1;
        bind[1].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        bind[1].descriptorCount = 1;
        bind[1].stageFlags      = VK_SHADER_STAGE_COMPUTE_BIT;
        VkDescriptorSetLayoutCreateInfo sl = {};
        sl.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        sl.bindingCount = 2;
        sl.pBindings    = bind;
        if (ok) ok = d.CreateDescriptorSetLayout(s.device, &sl, nullptr, &g.setLayout) == VK_SUCCESS;

        VkPushConstantRange push = {};
        push.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        push.size       = 8;
        VkPipelineLayoutCreateInfo pl = {};
        pl.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pl.setLayoutCount         = 1;
        pl.pSetLayouts            = &g.setLayout;
        pl.pushConstantRangeCount = 1;
        pl.pPushConstantRanges    = &push;
        if (ok) ok = d.CreatePipelineLayout(s.device, &pl, nullptr, &g.layout) == VK_SUCCESS;

        if (ok)
        {
            VkComputePipelineCreateInfo ci = {};
            ci.sType              = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
            ci.stage.sType        = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            ci.stage.stage        = VK_SHADER_STAGE_COMPUTE_BIT;
            ci.stage.module       = g.shader;
            ci.stage.pName        = "main";
            ci.layout             = g.layout;
            ok = d.CreateComputePipelines(s.device, VK_NULL_HANDLE, 1, &ci, nullptr, &g.pipeline) == VK_SUCCESS;
        }

        if (ok)
        {
            VkSamplerCreateInfo sa = {};
            sa.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
            sa.magFilter    = VK_FILTER_NEAREST;
            sa.minFilter    = VK_FILTER_NEAREST;
            sa.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_NEAREST;
            sa.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sa.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sa.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sa.maxLod       = 0.0f;
            ok = d.CreateSampler(s.device, &sa, nullptr, &g.sampler) == VK_SUCCESS;
        }

        if (ok)
        {
            VkDescriptorPoolSize sizes[2] = {};
            sizes[0].type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            sizes[0].descriptorCount = 1;
            sizes[1].type            = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            sizes[1].descriptorCount = 1;
            VkDescriptorPoolCreateInfo pi = {};
            pi.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            pi.maxSets       = 1;
            pi.poolSizeCount = 2;
            pi.pPoolSizes    = sizes;
            ok = d.CreateDescriptorPool(s.device, &pi, nullptr, &g.pool) == VK_SUCCESS;
        }

        if (ok)
        {
            VkDescriptorSetAllocateInfo ai = {};
            ai.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            ai.descriptorPool     = g.pool;
            ai.descriptorSetCount = 1;
            ai.pSetLayouts        = &g.setLayout;
            ok = d.AllocateDescriptorSets(s.device, &ai, &g.set) == VK_SUCCESS;
        }

        if (!ok)
        {
            g.failed = true;
            Write(Warn, "vulkan: frame: could not set up the multisampled depth resolve; depth-driven effects stay off while the scene is multisampled");
            DestroyObjects();
            g.failed = true;
            return false;
        }
        return true;
    }
}

namespace gxvk::vk::frame::detail
{
    /// Copies sample 0 of `source` (the multisampled scene depth) into `dst` (a single-sample
    /// depth image waiting in SHADER_READ_ONLY_OPTIMAL). The depth image returns to its
    /// attachment layout afterwards.
    bool ResolveDepthTo(VkCommandBuffer cmd, const DepthBuffer& source, const VkExtent2D extent, VkImage dst)
    {
        if (!CreateObjects()) return false;
        const loader::Device& d = *s.dapi;
        const VkDeviceSize bytes = static_cast<VkDeviceSize>(extent.width) * extent.height * sizeof(float);
        if (g.buffer.handle == VK_NULL_HANDLE || g.extent.width != extent.width || g.extent.height != extent.height)
        {
            if (g.buffer.handle != VK_NULL_HANDLE)
            {
                d.DeviceWaitIdle(s.device);
                memory::DestroyBuffer(g.buffer);
            }
            if (!memory::CreateBuffer(bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, memory::Where::DeviceLocal, g.buffer))
            {
                Write(Warn, "vulkan: frame: no buffer for the multisampled depth resolve (%ux%u)", extent.width, extent.height);
                return false;
            }
            g.extent = extent;
        }

        VkDescriptorImageInfo ii = {};
        ii.sampler     = g.sampler;
        ii.imageView   = source.sampledView;
        ii.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkDescriptorBufferInfo bi = {};
        bi.buffer = g.buffer.handle;
        bi.range  = VK_WHOLE_SIZE;
        VkWriteDescriptorSet w[2] = {};
        w[0].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w[0].dstSet          = g.set;
        w[0].dstBinding      = 0;
        w[0].descriptorCount = 1;
        w[0].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w[0].pImageInfo      = &ii;
        w[1].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w[1].dstSet          = g.set;
        w[1].dstBinding      = 1;
        w[1].descriptorCount = 1;
        w[1].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        w[1].pBufferInfo     = &bi;
        d.UpdateDescriptorSets(s.device, 2, w, 0, nullptr);

        VkImageMemoryBarrier imageToRead = {};
        imageToRead.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        imageToRead.srcAccessMask       = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        imageToRead.dstAccessMask       = VK_ACCESS_SHADER_READ_BIT;
        imageToRead.oldLayout           = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        imageToRead.newLayout           = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageToRead.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        imageToRead.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        imageToRead.image               = source.image;
        imageToRead.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        imageToRead.subresourceRange.levelCount = 1;
        imageToRead.subresourceRange.layerCount = 1;

        VkBufferMemoryBarrier bufferToWrite = {};
        bufferToWrite.sType               = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
        bufferToWrite.srcAccessMask       = VK_ACCESS_TRANSFER_READ_BIT;
        bufferToWrite.dstAccessMask       = VK_ACCESS_SHADER_WRITE_BIT;
        bufferToWrite.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        bufferToWrite.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        bufferToWrite.buffer              = g.buffer.handle;
        bufferToWrite.size                = VK_WHOLE_SIZE;
        d.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 1, &bufferToWrite, 1, &imageToRead);

        d.CmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g.pipeline);
        d.CmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g.layout, 0, 1, &g.set, 0, nullptr);
        const uint32_t push[2] = { extent.width, extent.height };
        d.CmdPushConstants(cmd, g.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 8, push);
        d.CmdDispatch(cmd, (extent.width + kGroup - 1) / kGroup, (extent.height + kGroup - 1) / kGroup, 1);

        imageToRead.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        imageToRead.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        imageToRead.oldLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageToRead.newLayout     = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        VkImageMemoryBarrier dstToTransfer = {};
        dstToTransfer.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        dstToTransfer.srcAccessMask       = VK_ACCESS_SHADER_READ_BIT;
        dstToTransfer.dstAccessMask       = VK_ACCESS_TRANSFER_WRITE_BIT;
        dstToTransfer.oldLayout           = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        dstToTransfer.newLayout           = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        dstToTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        dstToTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        dstToTransfer.image               = dst;
        dstToTransfer.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        dstToTransfer.subresourceRange.levelCount = 1;
        dstToTransfer.subresourceRange.layerCount = 1;
        bufferToWrite.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        bufferToWrite.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        VkImageMemoryBarrier after[2] = { imageToRead, dstToTransfer };
        d.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | kReaders,
                             VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | kReaders,
                             0, 0, nullptr, 1, &bufferToWrite, 2, after);

        VkBufferImageCopy copy = {};
        copy.bufferOffset                    = 0;
        copy.bufferRowLength                 = 0;
        copy.bufferImageHeight               = 0;
        copy.imageSubresource.aspectMask     = VK_IMAGE_ASPECT_DEPTH_BIT;
        copy.imageSubresource.mipLevel       = 0;
        copy.imageSubresource.baseArrayLayer = 0;
        copy.imageSubresource.layerCount     = 1;
        copy.imageOffset                     = VkOffset3D{ 0, 0, 0 };
        copy.imageExtent                     = VkExtent3D{ extent.width, extent.height, 1 };
        d.CmdCopyBufferToImage(cmd, g.buffer.handle, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

        dstToTransfer.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        dstToTransfer.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        dstToTransfer.oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        dstToTransfer.newLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        d.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, kReaders, 0, 0, nullptr, 0, nullptr, 1, &dstToTransfer);
        return true;
    }
}

namespace gxvk::vk::frame::detail
{
    void DestroyDepthResolve()
    {
        DestroyObjects();
    }
}
