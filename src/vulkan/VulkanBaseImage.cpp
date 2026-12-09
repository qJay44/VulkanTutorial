#include "VulkanBaseImage.hpp"

namespace lve {

void VulkanBaseImage::initBaseImage(VkImageLayout layout, VkFormat format, bool isSwapchainImage, const std::string& dbgName) {
  m_layout = layout;
  m_format = format;
  m_isSwapchainImage = isSwapchainImage;
  m_dbgName = dbgName;
}

void VulkanBaseImage::destroy(VkDevice device) {
  if (m_imageView != VK_NULL_HANDLE) vkDestroyImageView(device, m_imageView, nullptr);
  m_imageView = VK_NULL_HANDLE;

  if (!m_isSwapchainImage) {
    if (m_image != VK_NULL_HANDLE) vkDestroyImage(device, m_image, nullptr);
    m_image = VK_NULL_HANDLE;
  }
}

void VulkanBaseImage::transitionLayout(VkCommandBuffer cmdBuf, VkImageLayout newImageLayout) {
  transitionLayout(cmdBuf, m_layout, newImageLayout);
}

void VulkanBaseImage::transitionLayout(VkCommandBuffer cmdBuf, VkImageLayout oldImageLayout, VkImageLayout newImageLayout) {
  wrappers::imageMemBarrier2(cmdBuf, m_image, m_format, 1, 1, 0, oldImageLayout, newImageLayout);
  m_layout = newImageLayout;
}

} // namespace lve

