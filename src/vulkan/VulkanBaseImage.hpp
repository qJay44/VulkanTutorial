#pragma once

namespace lve {

struct VulkanBaseImage {
  VkImage m_image         = VK_NULL_HANDLE;
  VkImageView m_imageView = VK_NULL_HANDLE;
  VkImageLayout m_layout  = VK_IMAGE_LAYOUT_UNDEFINED;
  VkFormat m_format       = VK_FORMAT_UNDEFINED;
  bool m_isSwapchainImage   = false;
  std::string m_dbgName = "";

  VulkanBaseImage() = default;

  void initBaseImage(VkImageLayout layout, VkFormat format, bool isSwapchainImage = false, const std::string& dbgName = "");
  void destroy(VkDevice device);

  void transitionLayout(VkCommandBuffer cmdBuf, VkImageLayout newImageLayout);
  void transitionLayout(VkCommandBuffer cmdBuf, VkImageLayout oldImageLayout, VkImageLayout newImageLayout);
};

} // namespace lve

