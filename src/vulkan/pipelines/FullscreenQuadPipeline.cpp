#include "FullscreenQuadPipeline.hpp"

namespace lve {

void FullscreenQuadPipeline::updateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets, const VulkanTexture& tex) {
  std::vector<VkWriteDescriptorSet> writeDescriptorSets(descriptorSets.size());

  VkDescriptorImageInfo imageInfo{
    .sampler = tex.m_sampler,
    .imageView = tex.m_imageView,
    .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
  };

  for (size_t i = 0; i < descriptorSets.size(); i++) {
    VkDescriptorSet dstSet = descriptorSets[i];

    writeDescriptorSets[i] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_Texture2D,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .pImageInfo = &imageInfo,
      .pBufferInfo = nullptr,
      .pTexelBufferView = nullptr,
    };
  };

  vkUpdateDescriptorSets(m_device, writeDescriptorSets.size(), writeDescriptorSets.data(), 0, nullptr);
}

void FullscreenQuadPipeline::recordCommandBuffer(VkCommandBuffer cmdBuf) {
  u32 vertexCount   = 3;
  u32 instanceCount = 1;
  u32 firstVertex   = 0;
  u32 firstInstance = 0;
  vkCmdDraw(cmdBuf, vertexCount, instanceCount, firstVertex, firstInstance);
}

std::vector<VkDescriptorSetLayout> FullscreenQuadPipeline::createDescriptorSetLayouts(VulkanCore& core) {
  std::vector<VkDescriptorSetLayoutBinding> layoutBindings;

  layoutBindings.push_back({
    .binding = Binding_Texture2D,
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
    .pImmutableSamplers = nullptr,
  });

  return {core.createDescriptorSetLayout(layoutBindings)};
}

VkCullModeFlags FullscreenQuadPipeline::getCullMode() const {
  return VK_CULL_MODE_FRONT_BIT;
}

} // namespace lve

