#include "VulkanGraphicsPipeline.hpp"

namespace lve {

void VulkanGraphicsPipeline::init(VulkanCore& core, VkDescriptorPool descPool, const fspath& vsPath, const fspath& fsPath) {
  m_device = core.getDevice();
  m_descriptorPool = descPool;

  m_vs.createShaderModuleFromText(m_device, vsPath);
  m_fs.createShaderModuleFromText(m_device, fsPath);
  m_descriptorSetLayouts = createDescriptorSetLayouts(core);

  m_pipeline = createPipeline(
    core.getWindow(),
    m_vs.shaderModule,
    m_fs.shaderModule,
    core.getSwapchainSurfaceFormat().format,
    core.getDepthFormat(),
    VK_COMPARE_OP_LESS,
    nullptr,
    nullptr
  );
}

void VulkanGraphicsPipeline::init(
  VulkanCore& core,
  VkDescriptorPool descPool,
  VkShaderModule vs,
  VkShaderModule fs,
  VkSpecializationInfo* specInfoVS,
  VkSpecializationInfo* specInfoFS
) {
  m_device = core.getDevice();
  m_descriptorPool = descPool;
  m_descriptorSetLayouts = createDescriptorSetLayouts(core);

  m_pipeline = createPipeline(
    core.getWindow(),
    vs,
    fs,
    core.getSwapchainSurfaceFormat().format,
    core.getDepthFormat(),
    VK_COMPARE_OP_LESS,
    specInfoVS,
    specInfoFS
  );
}

void VulkanGraphicsPipeline::init(
  VulkanCore& core,
  VkFormat colorFormat,
  VkDescriptorPool descPool,
  VkShaderModule vs,
  VkShaderModule fs,
  VkSpecializationInfo* specInfoVS,
  VkSpecializationInfo* specInfoFS
) {
  m_device = core.getDevice();
  m_descriptorPool = descPool;
  m_descriptorSetLayouts = createDescriptorSetLayouts(core);

  m_pipeline = createPipeline(
    core.getWindow(),
    vs,
    fs,
    colorFormat,
    core.getDepthFormat(),
    VK_COMPARE_OP_LESS,
    specInfoVS,
    specInfoFS
  );
}

void VulkanGraphicsPipeline::bind(VkCommandBuffer cmdBuf, VkDescriptorSet descSet) {
  bind(cmdBuf, std::vector<VkDescriptorSet>{descSet});
}

void VulkanGraphicsPipeline::bind(VkCommandBuffer cmdBuf, const std::vector<VkDescriptorSet>& descriptorSets) {
  vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
  vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
}

void VulkanGraphicsPipeline::bind(VkCommandBuffer cmdBuf) {
  vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
}

void VulkanGraphicsPipeline::allocateDescriptorSets(u32 descCount, std::vector<VkDescriptorSet>& descriptorSets, u32 descSetLayoutIndex) {
  assert(descriptorSets.empty());

  std::vector<VkDescriptorSetLayout> layouts(descCount, m_descriptorSetLayouts[descSetLayoutIndex]);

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

void VulkanGraphicsPipeline::destroy(bool destroyLayouts) {
  m_vs.destroy(m_device);
  m_fs.destroy(m_device);

  if (destroyLayouts)
    for (VkDescriptorSetLayout& layout : m_descriptorSetLayouts)
      vkDestroyDescriptorSetLayout(m_device, layout, nullptr);

  vkDestroyPipelineLayout(m_device, m_pipelineLayout, nullptr);
  vkDestroyPipeline(m_device, m_pipeline, nullptr);
}

std::vector<VkPushConstantRange> VulkanGraphicsPipeline::getPushConstantRange() const {
  return {};
}
VkCullModeFlags VulkanGraphicsPipeline::getCullMode() const {
  return VK_CULL_MODE_BACK_BIT;
}

VkCullModeFlags VulkanGraphicsPipeline::getDepthTestEnable() const {
  return VK_TRUE;
}

VkPipeline VulkanGraphicsPipeline::createPipeline(
  GLFWwindow* window,
  VkShaderModule vs,
  VkShaderModule fs,
  VkFormat colorFormat,
  VkFormat depthFormat,
  VkCompareOp depthCompareOp,
  VkSpecializationInfo* specInfoVS,
  VkSpecializationInfo* specInfoFS
) {
  std::array<VkPipelineShaderStageCreateInfo, 2> shaderStageInfos{
    VkPipelineShaderStageCreateInfo {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
      .pNext = nullptr,
      .flags = 0,
      .stage = VK_SHADER_STAGE_VERTEX_BIT,
      .module = vs,
      .pName = "main",
      .pSpecializationInfo = specInfoVS,
    },
    {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
      .pNext = nullptr,
      .flags = 0,
      .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
      .module = fs,
      .pName = "main",
      .pSpecializationInfo = specInfoFS,
    }
  };

  VkPipelineVertexInputStateCreateInfo vertexInputStateInfo{};
  vertexInputStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

  VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateInfo{};
  inputAssemblyStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
  inputAssemblyStateInfo.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  inputAssemblyStateInfo.primitiveRestartEnable = VK_FALSE;

  VkExtent2D windowExtent = utils::GetWindowExtent(window);

  VkViewport viewport{
    .x = 0.f,
    .y = static_cast<float>(windowExtent.height),
    .width = static_cast<float>(windowExtent.width),
    .height = -static_cast<float>(windowExtent.height),
    .minDepth = 0.f,
    .maxDepth = 1.f,
  };

  VkRect2D scissor{
    .offset{},
    .extent = windowExtent,
  };

  VkPipelineViewportStateCreateInfo viewportStateInfo{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0,
    .viewportCount = 1,
    .pViewports = &viewport,
    .scissorCount = 1,
    .pScissors = &scissor,
  };

  VkPipelineRasterizationStateCreateInfo rasterStateInfo{};
  rasterStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
  rasterStateInfo.polygonMode = VK_POLYGON_MODE_FILL;
  rasterStateInfo.cullMode = getCullMode();
  rasterStateInfo.frontFace = VK_FRONT_FACE_CLOCKWISE;
  rasterStateInfo.lineWidth = 1.f;

  VkPipelineMultisampleStateCreateInfo multisampleStateInfo{};
  multisampleStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
  multisampleStateInfo.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
  multisampleStateInfo.sampleShadingEnable = VK_FALSE;
  multisampleStateInfo.minSampleShading = 1.f;

  VkPipelineDepthStencilStateCreateInfo depthStencilStateInfo{};
  depthStencilStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
  depthStencilStateInfo.depthTestEnable = getDepthTestEnable();
  depthStencilStateInfo.depthWriteEnable = VK_TRUE;
  depthStencilStateInfo.depthCompareOp = depthCompareOp;
  depthStencilStateInfo.depthBoundsTestEnable = VK_FALSE;
  depthStencilStateInfo.stencilTestEnable = VK_FALSE;
  depthStencilStateInfo.front = {};
  depthStencilStateInfo.back = {};
  depthStencilStateInfo.minDepthBounds = 0.f;
  depthStencilStateInfo.maxDepthBounds = 1.f;

  VkPipelineColorBlendAttachmentState blendAttachState{};
  blendAttachState.blendEnable = VK_FALSE;
  blendAttachState.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

  VkPipelineColorBlendStateCreateInfo blendStateInfo{};
  blendStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
  blendStateInfo.logicOpEnable = VK_FALSE;
  blendStateInfo.logicOp = VK_LOGIC_OP_COPY;
  blendStateInfo.attachmentCount = 1;
  blendStateInfo.pAttachments = &blendAttachState;

  VkPipelineLayoutCreateInfo layoutInfo{};
  layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  layoutInfo.setLayoutCount = m_descriptorSetLayouts.size();
  layoutInfo.pSetLayouts = m_descriptorSetLayouts.data();

  std::vector<VkPushConstantRange> pushConstantRange = getPushConstantRange();
  if (!pushConstantRange.empty()) {
    layoutInfo.pushConstantRangeCount = pushConstantRange.size();
    layoutInfo.pPushConstantRanges = pushConstantRange.data();
  }

  VkResult res = vkCreatePipelineLayout(m_device, &layoutInfo, nullptr, &m_pipelineLayout);
  CHECK_VK_RESULT(res, "vkCreatePipelineLayout");

  VkPipelineRenderingCreateInfo renderingInfo{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR,
    .pNext = nullptr,
    .viewMask = 0,
    .colorAttachmentCount = 1,
    .pColorAttachmentFormats = &colorFormat,
    .depthAttachmentFormat = depthFormat,
    .stencilAttachmentFormat = VK_FORMAT_UNDEFINED,
  };

  VkGraphicsPipelineCreateInfo pipelineInfo{};
  pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  pipelineInfo.pNext = &renderingInfo;
  pipelineInfo.stageCount = shaderStageInfos.size();
  pipelineInfo.pStages = shaderStageInfos.data();
  pipelineInfo.pVertexInputState   = &vertexInputStateInfo;
  pipelineInfo.pInputAssemblyState = &inputAssemblyStateInfo;
  pipelineInfo.pViewportState      = &viewportStateInfo;
  pipelineInfo.pRasterizationState = &rasterStateInfo;
  pipelineInfo.pMultisampleState   = &multisampleStateInfo;
  pipelineInfo.pDepthStencilState  = &depthStencilStateInfo;
  pipelineInfo.pColorBlendState    = &blendStateInfo;
  pipelineInfo.layout = m_pipelineLayout;
  pipelineInfo.subpass = 0;
  pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;
  pipelineInfo.basePipelineIndex = -1;

  VkPipeline pipeline;
  res = vkCreateGraphicsPipelines(m_device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline);
  CHECK_VK_RESULT(res, "vkCreateGraphicsPipelines");
  dprint("Created graphics pipeline");

  return pipeline;
}

} // namespace lve

