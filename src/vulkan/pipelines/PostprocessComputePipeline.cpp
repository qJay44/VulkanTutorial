#include "PostprocessComputePipeline.hpp"

namespace lve {

void PostprocessComputePipeline::updateDescriptorSets(
  std::vector<VkDescriptorSet>& descriptorSets,
  const std::vector<VkImageView>& swapChainImageViews,
  const std::vector<OffscreenImage>& offlineImages
) {
  u32 descCount = descriptorSets.size();
  std::vector<VkWriteDescriptorSet> writeDescriptorSets(descCount * Binding_NumBindings);

  std::vector<VkDescriptorImageInfo> imageInputInfos(descCount);
  std::vector<VkDescriptorImageInfo> imageOutputInfos(descCount);

  for (u32 i = 0, wdsIdx = 0; i < descCount; i++) {
    VkDescriptorSet dstSet = descriptorSets[i];

    imageInputInfos[i] = {
      .sampler = nullptr,                                 // Storage image do not use a sampler
      .imageView = offlineImages[i].m_color->m_imageView,
      .imageLayout = VK_IMAGE_LAYOUT_GENERAL,             // Matches Synchronization2 barrier layout
    };

    imageOutputInfos[i] = {
      .sampler = nullptr,                                 // Storage image do not use a sampler
      .imageView = swapChainImageViews[i],
      .imageLayout = VK_IMAGE_LAYOUT_GENERAL,             // Matches Synchronization2 barrier layout
    };

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_ImageInput,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
      .pImageInfo = &imageInputInfos[i],
      .pBufferInfo = nullptr,
      .pTexelBufferView = nullptr,
    };

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_ImageOutput,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
      .pImageInfo = &imageOutputInfos[i],
      .pBufferInfo = nullptr,
      .pTexelBufferView = nullptr,
    };
  };

  vkUpdateDescriptorSets(m_device, writeDescriptorSets.size(), writeDescriptorSets.data(), 0, nullptr);
}

VkDescriptorSetLayout PostprocessComputePipeline::createDescriptorSetLayout(VulkanCore& core) {
  std::vector<VkDescriptorSetLayoutBinding> layoutBindings;

  layoutBindings.push_back({
    .binding = Binding_ImageInput,
    .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    .pImmutableSamplers = nullptr,
  });

  layoutBindings.push_back({
    .binding = Binding_ImageOutput,
    .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    .pImmutableSamplers = nullptr,
  });

  return core.createDescriptorSetLayout(layoutBindings);
}

} // namespace lve

