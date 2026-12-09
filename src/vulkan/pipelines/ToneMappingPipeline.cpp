#include "ToneMappingPipeline.hpp"

namespace lve {

void ToneMappingPipeline::init(VulkanCore& core, VkDescriptorPool descPool) {
  m_numImages = core.getNumImages();
  m_vs.createShaderModuleFromText(core.getDevice(), "src/shaders/fullscreen2.vert");
  m_fs.createShaderModuleFromText(core.getDevice(), "src/shaders/tonemap.frag");
  VulkanGraphicsPipeline::init(core, descPool, m_vs.shaderModule, m_fs.shaderModule, nullptr, nullptr);
}

void ToneMappingPipeline::bind(VkCommandBuffer cmdBuf, VkDescriptorSet& descSet) {
  VulkanGraphicsPipeline::bind(cmdBuf, descSet);
  u32 pushConstant = ToneMap_Reinhard;

  vkCmdPushConstants(cmdBuf, m_pipelineLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(u32), &pushConstant);
}

void ToneMappingPipeline::allocateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets) {
  VulkanGraphicsPipeline::allocateDescriptorSets(m_numImages, descriptorSets, 0);
}

void ToneMappingPipeline::updateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets, const std::vector<OffscreenImage>& offscreenImages) {
  u32 descCount = descriptorSets.size();
  std::vector<VkWriteDescriptorSet> writeDescriptorSets(descCount);
  std::vector<VkDescriptorImageInfo> imageInfos(descCount);

  for (u32 i = 0; i < descCount; i++) {
    VkDescriptorSet dstSet = descriptorSets[i];

    imageInfos[i] = {
      .sampler = offscreenImages[i].m_color->m_sampler,
      .imageView = offscreenImages[i].m_color->m_imageView,
      .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };

    writeDescriptorSets[i] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_Texture2D,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .pImageInfo = &imageInfos[i],
      .pBufferInfo = nullptr,
      .pTexelBufferView = nullptr,
    };
  };

  vkUpdateDescriptorSets(m_device, writeDescriptorSets.size(), writeDescriptorSets.data(), 0, nullptr);
}

void ToneMappingPipeline::recordCommandBuffer(VkCommandBuffer cmdBuf) {
  u32 vertexCount   = 3;
  u32 instanceCount = 1;
  u32 firstVertex   = 0;
  u32 firstInstance = 0;
  vkCmdDraw(cmdBuf, vertexCount, instanceCount, firstVertex, firstInstance);
}

void ToneMappingPipeline::destroy() {
  VulkanGraphicsPipeline::destroy(true);
}

std::vector<VkDescriptorSetLayout> ToneMappingPipeline::createDescriptorSetLayouts(VulkanCore& core) {
  std::vector<VkDescriptorSetLayoutBinding> layoutBindings = {
    {
      .binding = Binding_Texture2D,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
      .pImmutableSamplers = nullptr,
    },
  };

  return {core.createDescriptorSetLayout(layoutBindings)};
}

std::vector<VkPushConstantRange> ToneMappingPipeline::getPushConstantRange() const {
  return {
    VkPushConstantRange{
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
      .offset = 0,
      .size = sizeof(u32)
    }
  };
}

VkCullModeFlags ToneMappingPipeline::getCullMode() const {
  return VK_CULL_MODE_NONE;
}

VkCullModeFlags ToneMappingPipeline::getDepthTestEnable() const {
  return VK_FALSE;
}

} // namespace lve

