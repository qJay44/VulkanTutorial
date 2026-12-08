#pragma once

namespace lve::wrappers {

void beginCommandBuffer(VkCommandBuffer commandBuffer, VkCommandBufferUsageFlags usageFlags);
void endCommandBuffer(VkCommandBuffer commandBuffer, std::string_view errMsg = "vkEndCommandBuffer");
VkSemaphore createSemaphore(VkDevice device);

void imageMemBarrier(
  VkCommandBuffer cmdBuf,
  VkImage image,
  VkFormat format,
  u32 layerCount,
  u32 mipLevels,
  u32 baseMipLevel,
  VkImageLayout oldLayout,
  VkImageLayout newLayout
);

void imageMemBarrier2(
  VkCommandBuffer cmdBuf,
  VkImage image,
  VkFormat format,
  u32 layerCount,
  u32 mipLevels,
  u32 baseMipLevel,
  VkImageLayout oldLayout,
  VkImageLayout newLayout
);

VkImageView createImageView(
  VkDevice device,
  VkImage image,
  VkFormat format,
  VkImageAspectFlags aspectFlags,
  u32 mipLevels,
  bool isCubemap
);

VkSampler createTextureSampler(
  VkDevice device,
  VkFilter magFilter,
  VkFilter minFilter,
  VkSamplerAddressMode addressMode,
  float maxAnisotropy
);

} // namespace lve::wrappers

