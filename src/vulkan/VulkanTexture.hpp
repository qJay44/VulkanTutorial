#pragma once

#include "../model/Texture.hpp"

namespace lve {

struct VulkanTexture : public Texture {
  VulkanTexture(class VulkanCore* core, const std::string& dbgName = "");

  VulkanCore* m_core = nullptr;
  std::string dbgName = "";

  VkDeviceMemory m_mem    = VK_NULL_HANDLE;
  VkSampler m_sampler     = VK_NULL_HANDLE;
  VkImage m_image         = VK_NULL_HANDLE;
  VkImageView m_imageView = VK_NULL_HANDLE;
  VkImageLayout m_layout  = VK_IMAGE_LAYOUT_UNDEFINED;

  void load(const void* data, size_t dataSize, bool isSRGB) override;
  void load(const fspath& path, bool isSRGB) override;
  void destroyTexture() override;
  void destroy();

  void loadEctCubemap(const fspath& path);

  void imageMemoryBarrier(
    VkCommandBuffer cmd,
    VkImageLayout newLayout,
    VkPipelineStageFlags srcStageMask,
    VkPipelineStageFlags dstStageMask
  );
};

} // namespace lve

