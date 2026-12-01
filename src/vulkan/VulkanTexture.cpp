#include "VulkanTexture.hpp"

#include "VulkanCore.hpp"
#include "stb/stb_image.h"

namespace lve {

VulkanTexture::VulkanTexture(class VulkanCore *core) : m_core(core) {
}

void VulkanTexture::load(const void* data, size_t dataSize, bool isSRGB) {
  assert(m_core);

  int imgWidth, imgHeight, imgChannels;
  void* pixels = stbi_load_from_memory((const stbi_uc*)data, dataSize, &imgWidth, &imgHeight, &imgChannels, 0);

  VkFormat format = isSRGB ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
  VkExtent3D imageExtent{
    .width = static_cast<u32>(imgWidth),
    .height = static_cast<u32>(imgHeight),
    .depth = 1
  };

  m_core->createTextureFromData(pixels, format, imageExtent, this, false);
}

void VulkanTexture::load(const fspath& path, bool isSRGB) {
  assert(m_core);
  VkFormat format = isSRGB ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
  m_core->createTexture2D(path, this, format);
}

void VulkanTexture::destroy() {
  VkDevice device = m_core->getDevice();

  if (m_sampler   != VK_NULL_HANDLE) vkDestroySampler(device, m_sampler, nullptr);
  if (m_imageView != VK_NULL_HANDLE) vkDestroyImageView(device, m_imageView, nullptr);
  if (m_image     != VK_NULL_HANDLE) vkDestroyImage(device, m_image, nullptr);
  if (m_mem       != VK_NULL_HANDLE) vkFreeMemory(device, m_mem, nullptr);

  m_sampler   = VK_NULL_HANDLE;
  m_imageView = VK_NULL_HANDLE;
  m_image     = VK_NULL_HANDLE;
  m_mem       = VK_NULL_HANDLE;
}

void VulkanTexture::loadEctCubemap(const fspath& path) {
  assert(m_core);
  m_core->createTextureCubemap(path, this);
}

} // namespace lve

