#include "VulkanComputePipeline.hpp"

namespace lve {

void VulkanComputePipeline::init(VulkanCore& core, VkDescriptorPool descPool, const fspath& path) {
  m_device = core.getDevice();
  m_numImages = core.getNumImages();
  m_descriptorPool = descPool;

  m_descriptorSetLayout = createDescriptorSetLayout(core);
  createPipelineLayout();
  m_cs.createShaderModuleFromText(m_device, path);
  createPipeline();
}

void VulkanComputePipeline::recordCommandBuffer(VkDescriptorSet descSet, VkCommandBuffer cmdBuf, u32 groupCountX, u32 groupCountY, u32 groupCountZ) {
  vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE, m_pipeline);
  vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE, m_pipelineLayout, 0, 1, &descSet, 0, nullptr);
  vkCmdDispatch(cmdBuf, groupCountX, groupCountY, groupCountZ);
}

void VulkanComputePipeline::allocateDescriptorSets(u32 descCount, std::vector<VkDescriptorSet>& descriptorSets) {
  assert(descriptorSets.empty());

  std::vector<VkDescriptorSetLayout> layouts(descCount, m_descriptorSetLayout);

  VkDescriptorSetAllocateInfo allocInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
    .pNext = nullptr,
    .descriptorPool = m_descriptorPool,
    .descriptorSetCount = static_cast<u32>(layouts.size()),
    .pSetLayouts = layouts.data(),
  };

  descriptorSets.resize(descCount);

  VkResult res = vkAllocateDescriptorSets(m_device, &allocInfo, descriptorSets.data());
  CHECK_VK_RESULT(res, "vkAllocateDescriptorSets");
}

void VulkanComputePipeline::destroy() {
  m_cs.destroy(m_device);
  vkDestroyPipelineLayout(m_device, m_pipelineLayout, nullptr);
  vkDestroyPipeline(m_device, m_pipeline, nullptr);
  vkDestroyDescriptorSetLayout(m_device, m_descriptorSetLayout, nullptr);
}

void VulkanComputePipeline::createPipelineLayout() {
  VkPipelineLayoutCreateInfo layoutInfo{};
  layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  layoutInfo.setLayoutCount = 1;
  layoutInfo.pSetLayouts = &m_descriptorSetLayout;

  VkResult res = vkCreatePipelineLayout(m_device, &layoutInfo, nullptr, &m_pipelineLayout);
  CHECK_VK_RESULT(res, "vkCreatePipelineLayout");
}

void VulkanComputePipeline::createPipeline() {
  VkPipelineShaderStageCreateInfo shaderStageCreateInfo{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0,
    .stage = VK_SHADER_STAGE_COMPUTE_BIT,
    .module = m_cs.shaderModule,
    .pName = "main",
    .pSpecializationInfo = nullptr
  };

  VkComputePipelineCreateInfo cpCreateInfo{
    .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0,
    .stage = shaderStageCreateInfo,
    .layout = m_pipelineLayout,
    .basePipelineHandle = VK_NULL_HANDLE,
    .basePipelineIndex = -1,
  };

  VkResult res = vkCreateComputePipelines(m_device, nullptr, 1, &cpCreateInfo, nullptr, &m_pipeline);
  CHECK_VK_RESULT(res, "vkCreateComputePipelines");
}

} // namespace lve

