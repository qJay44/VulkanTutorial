#pragma once

#include "../model/Texture.hpp"

namespace lve {

struct VulkanTexture : public Texture {
  VulkanTexture(class VulkanCore* core);

  VulkanCore* m_core = nullptr;
  VkImage m_image         = VK_NULL_HANDLE;
  VkImageView m_imageView = VK_NULL_HANDLE;
  VkDeviceMemory m_mem    = VK_NULL_HANDLE;
  VkSampler m_sampler     = VK_NULL_HANDLE;

  void load(const void* data, size_t dataSize, bool isSRGB) override;
  void load(const fspath& path, bool isSRGB) override;
  void destroy() override;

  void loadEctCubemap(const fspath& path);
};

} // namespace lve

