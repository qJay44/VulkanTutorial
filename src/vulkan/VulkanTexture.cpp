#include "VulkanTexture.hpp"

#include "VulkanCore.hpp"
#include "stb/stb_image.h"

namespace lve {

VulkanTexture::VulkanTexture(class VulkanCore* core, const std::string& dbgName)
  : m_core(core), dbgName(dbgName) {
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

void VulkanTexture::destroyTexture() {
  VkDevice device = m_core->getDevice();

  if (m_sampler   != VK_NULL_HANDLE) vkDestroySampler(device, m_sampler, nullptr);
  if (m_mem       != VK_NULL_HANDLE) vkFreeMemory(device, m_mem, nullptr);
  if (m_imageView != VK_NULL_HANDLE) vkDestroyImageView(device, m_imageView, nullptr);
  if (m_image     != VK_NULL_HANDLE) vkDestroyImage(device, m_image, nullptr);

  m_imageView = VK_NULL_HANDLE;
  m_image     = VK_NULL_HANDLE;
  m_sampler   = VK_NULL_HANDLE;
  m_mem       = VK_NULL_HANDLE;
}

void VulkanTexture::destroy() {
  destroyTexture();
  // destroyImage(m_core->getDevice());
}

void VulkanTexture::loadEctCubemap(const fspath& path) {
  assert(m_core);
  m_core->createTextureCubemap(path, this);
}

void VulkanTexture::imageMemoryBarrier(
	VkCommandBuffer cmd,
	VkImageLayout newLayout,
	VkPipelineStageFlags srcStageMask,
	VkPipelineStageFlags dstStageMask
) {
	VkAccessFlags srcAccessMask = 0;
	VkAccessFlags dstAccessMask = 0;

	// ------------------------------------------------------------
	// 1. Derive srcAccessMask from srcStageMask
	// ------------------------------------------------------------

	// Any shader stage may read or write storage images
	if (srcStageMask & (VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
		VK_PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT |
		VK_PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT |
		VK_PIPELINE_STAGE_GEOMETRY_SHADER_BIT |
		VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
		VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
		VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR))
	{
		srcAccessMask |= VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
	}

	if (srcStageMask & VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT)
		srcAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

	if (srcStageMask & VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT)
		srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
		VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

	if (srcStageMask & VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT)
		srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

	if (srcStageMask & VK_PIPELINE_STAGE_TRANSFER_BIT)
		srcAccessMask |= VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;

	// ------------------------------------------------------------
	// 2. Derive dstAccessMask from dstStageMask
	// ------------------------------------------------------------

	if (dstStageMask & (VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
		VK_PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT |
		VK_PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT |
		VK_PIPELINE_STAGE_GEOMETRY_SHADER_BIT |
		VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
		VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
		VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR))
	{
		dstAccessMask |= VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
	}

	if (dstStageMask & VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT)
		dstAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

	if (dstStageMask & VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT)
		dstAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
		VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

	if (dstStageMask & VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT)
		dstAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

	if (dstStageMask & VK_PIPELINE_STAGE_TRANSFER_BIT)
		dstAccessMask |= VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;

	// ------------------------------------------------------------
	// 3. Build the barrier
	// ------------------------------------------------------------

	VkImageSubresourceRange Range = {
		.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
		.baseMipLevel = 0,
		.levelCount = VK_REMAINING_MIP_LEVELS,
		.baseArrayLayer = 0,
		.layerCount = VK_REMAINING_ARRAY_LAYERS
	};

	VkImageMemoryBarrier barrier{};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.oldLayout = m_layout;
	barrier.newLayout = newLayout;
	barrier.srcAccessMask = srcAccessMask;
	barrier.dstAccessMask = dstAccessMask;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = m_image;
	barrier.subresourceRange = Range;

	// ------------------------------------------------------------
	// 4. Issue the barrier
	// ------------------------------------------------------------

	vkCmdPipelineBarrier(
		cmd,
		srcStageMask,
		dstStageMask,
		0,
		0, nullptr,
		0, nullptr,
		1, &barrier
	);

	// Track new layout
	m_layout = newLayout;
}

} // namespace lve

