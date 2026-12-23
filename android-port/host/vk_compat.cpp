// Stand-ins for VK_KHR_maintenance5/6, VK_KHR_load_store_op_none and nullDescriptor on drivers without them.
// One device at a time, which is how the game uses Direct3D.
#include "vk_compat.h"
#include <cstring>
#include <mutex>
#include <vector>

namespace dxvk::vkcompat {
  Missing g_missing;

  namespace {
    PFN_vkCmdBindIndexBuffer s_bindIndexBuffer; PFN_vkCmdBindDescriptorSets s_bindSets; PFN_vkCmdPushConstants s_pushConstants;
    PFN_vkCreateGraphicsPipelines s_createGraphics; PFN_vkCreateComputePipelines s_createCompute;
    PFN_vkCmdBeginRendering s_beginRendering; PFN_vkUpdateDescriptorSets s_updateSets;
    PFN_vkCreateImage s_createImage; PFN_vkDestroyImage s_destroyImage; PFN_vkGetImageSubresourceLayout s_subresourceLayout;
    PFN_vkCreateShaderModule s_createModule; PFN_vkDestroyShaderModule s_destroyModule; PFN_vkQueueSubmit2 s_submit; PFN_vkGetDeviceQueue s_getQueue;

    // 64 KB of zeroes, bound wherever the game leaves a buffer slot empty
    constexpr VkDeviceSize kZeroSize = 65536;
    VkDevice s_zeroDevice; VkBuffer s_zeroBuffer;
    std::mutex s_zeroLock;

    VkBuffer zeroBuffer(VkDevice device, PFN_vkGetDeviceProcAddr get) {
      std::lock_guard lock(s_zeroLock);
      if (s_zeroDevice == device && s_zeroBuffer) return s_zeroBuffer;
      #define FN(fn) auto fn = reinterpret_cast<PFN_##fn>(get(device, #fn))
      FN(vkCreateBuffer); FN(vkGetBufferMemoryRequirements); FN(vkAllocateMemory); FN(vkMapMemory); FN(vkUnmapMemory); FN(vkBindBufferMemory);
      #undef FN
      VkBufferCreateInfo info = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO }; info.size = kZeroSize;
      info.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
      VkBuffer buffer = VK_NULL_HANDLE; if (vkCreateBuffer(device, &info, nullptr, &buffer)) return VK_NULL_HANDLE;
      VkMemoryRequirements need; vkGetBufferMemoryRequirements(device, buffer, &need);
      const uint32_t types = need.memoryTypeBits & g_missing.hostMemoryTypes; if (!types) return VK_NULL_HANDLE;
      VkMemoryAllocateInfo alloc = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO }; alloc.allocationSize = need.size; alloc.memoryTypeIndex = __builtin_ctz(types);
      VkDeviceMemory memory = VK_NULL_HANDLE; void* data = nullptr;
      if (vkAllocateMemory(device, &alloc, nullptr, &memory) || vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &data)) return VK_NULL_HANDLE;
      std::memset(data, 0, kZeroSize); vkUnmapMemory(device, memory); vkBindBufferMemory(device, buffer, memory, 0);
      s_zeroDevice = device; return s_zeroBuffer = buffer;
    }

    // The black pictures for empty texture slots (nullImage): made with the device, filled by a command buffer of their own
    // that goes ahead of the first one on the graphics queue.
    struct Black { VkDevice device; VkImage image[3]; VkImageView view[VK_IMAGE_VIEW_TYPE_CUBE_ARRAY + 1]; VkCommandBuffer fill; VkQueue queue; };
    Black s_black;

    void makeBlack(VkDevice device, uint32_t family, VkQueue queue, PFN_vkGetDeviceProcAddr get) {
      #define FN(fn) auto fn = reinterpret_cast<PFN_##fn>(get(device, #fn))
      FN(vkCreateImage); FN(vkGetImageMemoryRequirements); FN(vkAllocateMemory); FN(vkBindImageMemory); FN(vkCreateImageView); FN(vkCreateCommandPool);
      FN(vkAllocateCommandBuffers); FN(vkBeginCommandBuffer); FN(vkEndCommandBuffer); FN(vkCmdPipelineBarrier2); FN(vkCmdClearColorImage);
      #undef FN
      std::lock_guard lock(s_zeroLock); if (s_black.device == device) return;
      Black b = { }; b.device = device; b.queue = queue;
      VkCommandPoolCreateInfo pool = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO }; pool.queueFamilyIndex = family; VkCommandPool commands = VK_NULL_HANDLE; if (vkCreateCommandPool(device, &pool, nullptr, &commands)) return;
      VkCommandBufferAllocateInfo ask = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO }; ask.commandPool = commands; ask.commandBufferCount = 1; if (vkAllocateCommandBuffers(device, &ask, &b.fill)) return;
      VkCommandBufferBeginInfo begin = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO }; begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT; vkBeginCommandBuffer(b.fill, &begin);
      for (int type = 0; type < 3; type++) {  // VK_IMAGE_TYPE_1D, 2D and 3D
        VkImageCreateInfo info = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO }; info.imageType = VkImageType(type); info.format = VK_FORMAT_R8G8B8A8_UNORM; info.extent = { 1, 1, 1 }; info.mipLevels = 1; info.arrayLayers = type == 1 ? 6 : 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT; info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; if (type == 1) info.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
        if (vkCreateImage(device, &info, nullptr, &b.image[type])) return;
        VkMemoryRequirements need; vkGetImageMemoryRequirements(device, b.image[type], &need);
        VkMemoryAllocateInfo alloc = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO }; alloc.allocationSize = need.size; alloc.memoryTypeIndex = __builtin_ctz(need.memoryTypeBits);
        VkDeviceMemory memory = VK_NULL_HANDLE; if (vkAllocateMemory(device, &alloc, nullptr, &memory) || vkBindImageMemory(device, b.image[type], memory, 0)) return;
        VkImageMemoryBarrier2 barrier = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 }; barrier.image = b.image[type]; barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, info.arrayLayers };
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        VkDependencyInfo dependency = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO }; dependency.imageMemoryBarrierCount = 1; dependency.pImageMemoryBarriers = &barrier; vkCmdPipelineBarrier2(b.fill, &dependency);
        const VkClearColorValue black = {{ 0.0f, 0.0f, 0.0f, 1.0f }}; vkCmdClearColorImage(b.fill, b.image[type], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &barrier.subresourceRange);
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT; barrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT; vkCmdPipelineBarrier2(b.fill, &dependency);
      }
      vkEndCommandBuffer(b.fill);
      for (auto type : { VK_IMAGE_VIEW_TYPE_1D, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_VIEW_TYPE_3D, VK_IMAGE_VIEW_TYPE_CUBE, VK_IMAGE_VIEW_TYPE_1D_ARRAY, VK_IMAGE_VIEW_TYPE_2D_ARRAY }) {
        const bool cube = type == VK_IMAGE_VIEW_TYPE_CUBE; VkImageViewCreateInfo view = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO }; view.viewType = type; view.format = VK_FORMAT_R8G8B8A8_UNORM; view.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, cube ? 6u : 1u };
        view.image = b.image[type == VK_IMAGE_VIEW_TYPE_1D || type == VK_IMAGE_VIEW_TYPE_1D_ARRAY ? 0 : type == VK_IMAGE_VIEW_TYPE_3D ? 2 : 1]; if (vkCreateImageView(device, &view, nullptr, &b.view[type])) return;
      }
      s_black = b;
    }

    PFN_vkGetDeviceProcAddr s_getProc;
    void VKAPI_CALL getQueue(VkDevice device, uint32_t family, uint32_t index, VkQueue* queue) {
      s_getQueue(device, family, index, queue); if (*queue && family == g_missing.graphicsFamily) makeBlack(device, family, *queue, s_getProc);
    }

    // DXVK holds the queue's lock here
    VkResult VKAPI_CALL submit(VkQueue queue, uint32_t n, const VkSubmitInfo2* infos, VkFence fence) {
      if (s_black.fill && queue == s_black.queue) {
        VkCommandBufferSubmitInfo fill = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO }; fill.commandBuffer = s_black.fill; s_black.fill = VK_NULL_HANDLE;
        VkSubmitInfo2 info = { VK_STRUCTURE_TYPE_SUBMIT_INFO_2 }; info.commandBufferInfoCount = 1; info.pCommandBufferInfos = &fill; const VkResult r = s_submit(queue, 1, &info, VK_NULL_HANDLE); if (r) return r;
      }
      return s_submit(queue, n, infos, fence);
    }

    PFN_vkCmdBindVertexBuffers2 s_bindVertexBuffers;

    void VKAPI_CALL bindVertexBuffers2(VkCommandBuffer cmd, uint32_t first, uint32_t n, const VkBuffer* buffers, const VkDeviceSize* offsets, const VkDeviceSize* sizes, const VkDeviceSize* strides) {
      VkBuffer b[32]; VkDeviceSize o[32], z[32];
      if (n > 32) return s_bindVertexBuffers(cmd, first, n, buffers, offsets, sizes, strides);
      for (uint32_t i = 0; i < n; i++) {
        b[i] = buffers[i] ? buffers[i] : s_zeroBuffer; o[i] = buffers[i] ? offsets[i] : 0; z[i] = buffers[i] && sizes ? sizes[i] : (buffers[i] ? VK_WHOLE_SIZE : kZeroSize);
      }
      s_bindVertexBuffers(cmd, first, n, b, o, z, strides);
    }

    void VKAPI_CALL bindIndexBuffer2(VkCommandBuffer cmd, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize, VkIndexType type) {
      if (buffer || s_zeroBuffer) s_bindIndexBuffer(cmd, buffer ? buffer : s_zeroBuffer, buffer ? offset : 0, type);
    }

    template<typename F> void eachBindPoint(VkShaderStageFlags stages, F&& f) {
      if (stages & VK_SHADER_STAGE_ALL_GRAPHICS) f(VK_PIPELINE_BIND_POINT_GRAPHICS);
      if (stages & VK_SHADER_STAGE_COMPUTE_BIT) f(VK_PIPELINE_BIND_POINT_COMPUTE);
    }

    void VKAPI_CALL bindSets2(VkCommandBuffer cmd, const VkBindDescriptorSetsInfo* i) {
      eachBindPoint(i->stageFlags, [&](VkPipelineBindPoint p) {
        s_bindSets(cmd, p, i->layout, i->firstSet, i->descriptorSetCount, i->pDescriptorSets, i->dynamicOffsetCount, i->pDynamicOffsets);
      });
    }

    void VKAPI_CALL pushConstants2(VkCommandBuffer cmd, const VkPushConstantsInfo* i) {
      s_pushConstants(cmd, i->layout, i->stageFlags, i->offset, i->size, i->pValues);
    }

    // a linear image's layout, from an image made only to ask
    void VKAPI_CALL deviceImageLayout(VkDevice device, const VkDeviceImageSubresourceInfo* info, VkSubresourceLayout2* layout) {
      VkImage image = VK_NULL_HANDLE; layout->subresourceLayout = { };
      if (s_createImage(device, info->pCreateInfo, nullptr, &image) != VK_SUCCESS) return;
      s_subresourceLayout(device, image, &info->pSubresource->imageSubresource, &layout->subresourceLayout);
      s_destroyImage(device, image, nullptr);
    }

    // A shader whose code hangs on the stage itself needs maintenance5: it gets a module of its own for the creation.
    struct Modules {
      VkDevice device; std::vector<VkShaderModule> made;
      explicit Modules(VkDevice d) : device(d) { }
      ~Modules() { for (auto m : made) s_destroyModule(device, m, nullptr); }
      void give(VkPipelineShaderStageCreateInfo& stage) {
        if (stage.module) return;
        for (auto* prev = reinterpret_cast<VkBaseInStructure*>(&stage); prev->pNext; prev = const_cast<VkBaseInStructure*>(prev->pNext)) {
          if (prev->pNext->sType != VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO) continue;
          VkShaderModuleCreateInfo info = *reinterpret_cast<const VkShaderModuleCreateInfo*>(prev->pNext); const void* rest = info.pNext; info.pNext = nullptr;
          if (s_createModule(device, &info, nullptr, &stage.module) == VK_SUCCESS) { made.push_back(stage.module); prev->pNext = static_cast<const VkBaseInStructure*>(rest); }
          return;
        }
      }
    };

    // the 64-bit creation flags taken out of a pipeline's chain into its own 32-bit ones (the same bits)
    template<typename T> void legacyFlags(T& info) {
      auto* prev = reinterpret_cast<VkBaseOutStructure*>(&info);
      while (prev->pNext) {
        if (prev->pNext->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO) {
          info.flags |= VkPipelineCreateFlags(reinterpret_cast<VkPipelineCreateFlags2CreateInfo*>(prev->pNext)->flags);
          prev->pNext = prev->pNext->pNext;
        } else prev = prev->pNext;
      }
    }

    VkResult VKAPI_CALL createGraphics(VkDevice device, VkPipelineCache cache, uint32_t n, const VkGraphicsPipelineCreateInfo* infos, const VkAllocationCallbacks* a, VkPipeline* out) {
      std::vector<VkGraphicsPipelineCreateInfo> own(infos, infos + n); for (auto& i : own) legacyFlags(i);
      Modules modules(device); std::vector<std::vector<VkPipelineShaderStageCreateInfo>> stages(n);
      for (uint32_t i = 0; i < n; i++) if (own[i].stageCount) { stages[i].assign(own[i].pStages, own[i].pStages + own[i].stageCount); for (auto& stage : stages[i]) modules.give(stage); own[i].pStages = stages[i].data(); }
      return s_createGraphics(device, cache, n, own.data(), a, out);
    }

    VkResult VKAPI_CALL createCompute(VkDevice device, VkPipelineCache cache, uint32_t n, const VkComputePipelineCreateInfo* infos, const VkAllocationCallbacks* a, VkPipeline* out) {
      std::vector<VkComputePipelineCreateInfo> own(infos, infos + n); for (auto& i : own) legacyFlags(i);
      Modules modules(device); for (auto& i : own) modules.give(i.stage);
      return s_createCompute(device, cache, n, own.data(), a, out);
    }

    // an attachment that is not touched is loaded instead: the same result, a little more work
    void VKAPI_CALL beginRendering(VkCommandBuffer cmd, const VkRenderingInfo* info) {
      VkRenderingInfo own = *info; VkRenderingAttachmentInfo color[8], depth, stencil;
      auto fix = [](VkRenderingAttachmentInfo& a) { if (a.loadOp == VK_ATTACHMENT_LOAD_OP_NONE) a.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD; };
      if (own.colorAttachmentCount && own.colorAttachmentCount <= 8) {
        for (uint32_t i = 0; i < own.colorAttachmentCount; i++) { color[i] = info->pColorAttachments[i]; fix(color[i]); }
        own.pColorAttachments = color;
      }
      if (own.pDepthAttachment) { depth = *own.pDepthAttachment; fix(depth); own.pDepthAttachment = &depth; }
      if (own.pStencilAttachment) { stencil = *own.pStencilAttachment; fix(stencil); own.pStencilAttachment = &stencil; }
      s_beginRendering(cmd, &own);
    }

    bool isNull(const VkWriteDescriptorSet& w) {
      switch (w.descriptorType) {
        case VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE: case VK_DESCRIPTOR_TYPE_STORAGE_IMAGE: case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
          return w.pImageInfo && !w.pImageInfo->imageView;
        case VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER: case VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER:
          return w.pTexelBufferView && !*w.pTexelBufferView;
        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER: case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
          return w.pBufferInfo && !w.pBufferInfo->buffer;
        default: return false;
      }
    }

    // An empty buffer slot gets the zeroes. An empty texture slot has its black picture already (nullImage); what is still
    // empty here (texel buffers, storage images) is left unwritten.
    void VKAPI_CALL updateSets(VkDevice device, uint32_t n, const VkWriteDescriptorSet* writes, uint32_t copies, const VkCopyDescriptorSet* copy) {
      thread_local std::vector<VkWriteDescriptorSet> own; own.clear();
      const VkDescriptorBufferInfo zeroes = { s_zeroBuffer, 0, kZeroSize };
      for (uint32_t i = 0; i < n; i++) {
        const bool buffer = writes[i].descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER || writes[i].descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        if (!isNull(writes[i])) own.push_back(writes[i]);
        else if (buffer && s_zeroBuffer) { own.push_back(writes[i]); own.back().pBufferInfo = &zeroes; }
      }
      if (!own.empty() || copies) s_updateSets(device, uint32_t(own.size()), own.data(), copies, copy);
    }
  }

  VkDescriptorImageInfo nullImage(VkImageViewType type) {
    VkDescriptorImageInfo info = { }; const bool known = g_missing.nullDescriptor && uint32_t(type) <= VK_IMAGE_VIEW_TYPE_CUBE_ARRAY && s_black.view[type];
    if (known) { info.imageView = s_black.view[type]; info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; }
    return info;
  }

  PFN_vkVoidFunction deviceProc(VkDevice device, PFN_vkGetDeviceProcAddr get, const char* name) {
    auto real = get(device, name);
    auto is = [name](const char* n) { return !std::strcmp(name, n); };
    #define REAL(var, fn) var = reinterpret_cast<PFN_##fn>(get(device, #fn))
    #define OURS(fn) return reinterpret_cast<PFN_vkVoidFunction>(&fn)
    if (g_missing.maintenance5) {
      if (is("vkCmdBindIndexBuffer2KHR")) { REAL(s_bindIndexBuffer, vkCmdBindIndexBuffer); OURS(bindIndexBuffer2); }
      if (is("vkCreateGraphicsPipelines")) { REAL(s_createGraphics, vkCreateGraphicsPipelines); REAL(s_createModule, vkCreateShaderModule); REAL(s_destroyModule, vkDestroyShaderModule); OURS(createGraphics); }
      if (is("vkCreateComputePipelines")) { REAL(s_createCompute, vkCreateComputePipelines); REAL(s_createModule, vkCreateShaderModule); REAL(s_destroyModule, vkDestroyShaderModule); OURS(createCompute); }
      if (is("vkGetDeviceImageSubresourceLayoutKHR")) {
        REAL(s_createImage, vkCreateImage); REAL(s_destroyImage, vkDestroyImage); REAL(s_subresourceLayout, vkGetImageSubresourceLayout); OURS(deviceImageLayout);
      }
    }
    if (g_missing.maintenance6) {
      if (is("vkCmdBindDescriptorSets2KHR")) { REAL(s_bindSets, vkCmdBindDescriptorSets); OURS(bindSets2); }
      if (is("vkCmdPushConstants2KHR")) { REAL(s_pushConstants, vkCmdPushConstants); OURS(pushConstants2); }
    }
    if (g_missing.loadOpNone && is("vkCmdBeginRendering")) { REAL(s_beginRendering, vkCmdBeginRendering); OURS(beginRendering); }
    if (g_missing.nullDescriptor && is("vkUpdateDescriptorSets")) { REAL(s_updateSets, vkUpdateDescriptorSets); OURS(updateSets); }
    if (g_missing.nullDescriptor && is("vkCmdBindVertexBuffers2")) { REAL(s_bindVertexBuffers, vkCmdBindVertexBuffers2); if (zeroBuffer(device, get)) OURS(bindVertexBuffers2); }
    if (g_missing.nullDescriptor && is("vkGetDeviceQueue")) { REAL(s_getQueue, vkGetDeviceQueue); s_getProc = get; OURS(getQueue); }
    if (g_missing.nullDescriptor && is("vkQueueSubmit2")) { REAL(s_submit, vkQueueSubmit2); OURS(submit); }
    return real;
  }
}
