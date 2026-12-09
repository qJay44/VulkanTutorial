#pragma once

#include "../model/Texture.hpp"
#include "VulkanBaseImage.hpp"

namespace lve {

struct VulkanTexture : public VulkanBaseImage, public Texture {
  VulkanTexture(class VulkanCore* core, const std::string& dbgName = "");

  VulkanCore* m_core = nullptr;
  VkDeviceMemory m_mem = VK_NULL_HANDLE;
  VkSampler m_sampler  = VK_NULL_HANDLE;

  void load(const void* data, size_t dataSize, bool isSRGB) override;
  void load(const fspath& path, bool isSRGB) override;
  void destroy() override;

  void loadEctCubemap(const fspath& path);

  void imageMemoryBarrier(
    VkCommandBuffer cmd,
    VkImageLayout newLayout,
    VkPipelineStageFlags srcStageMask,
    VkPipelineStageFlags dstStageMask
  );
};

struct OffscreenImage {
  VulkanTexture* m_color;
  VulkanTexture* m_depth;

  void destroy();
};

} // namespace lve

