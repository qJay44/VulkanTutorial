#include "TexGenComputePipeline.hpp"

namespace lve {

void TexGenComputePipeline::updateDescriptorSets(
  std::vector<VkDescriptorSet>& descriptorSets,
  const VulkanTexture& tex,
  const std::vector<VulkanBufferAndMemory>& UBOs
) {
  std::vector<VkWriteDescriptorSet> writeDescriptorSets(m_numImages * Binding_NumBindings);
  std::vector<VkDescriptorBufferInfo> bufferInfo_Uniforms(m_numImages);

  for (u32 imageIdx = 0; imageIdx < m_numImages; imageIdx++) {
    bufferInfo_Uniforms[imageIdx].buffer = UBOs[imageIdx].m_buffer;;
    bufferInfo_Uniforms[imageIdx].offset = 0;
    bufferInfo_Uniforms[imageIdx].range = VK_WHOLE_SIZE;
  }

  VkDescriptorImageInfo imageInfo{
    .sampler = tex.m_sampler,
    .imageView = tex.m_imageView,
    .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
  };

  for (u32 imageIdx = 0, wdsIdx = 0; imageIdx < m_numImages; imageIdx++) {
    VkDescriptorSet dstSet = descriptorSets[imageIdx];

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_Image,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
      .pImageInfo = &imageInfo,
      .pBufferInfo = nullptr,
      .pTexelBufferView = nullptr,
    };

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_UBO,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .pImageInfo = nullptr,
      .pBufferInfo = &bufferInfo_Uniforms[imageIdx],
      .pTexelBufferView = nullptr,
    };
  };

  vkUpdateDescriptorSets(m_device, writeDescriptorSets.size(), writeDescriptorSets.data(), 0, nullptr);
}

VkDescriptorSetLayout TexGenComputePipeline::createDescriptorSetLayout(VulkanCore& core) {
  std::vector<VkDescriptorSetLayoutBinding> layoutBindings;

  layoutBindings.push_back({
    .binding = Binding_Image,
    .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    .pImmutableSamplers = nullptr,
  });

  layoutBindings.push_back({
    .binding = Binding_UBO,
    .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    .pImmutableSamplers = nullptr,
  });

  return core.createDescriptorSetLayout(layoutBindings);
}

} // namespace lve

