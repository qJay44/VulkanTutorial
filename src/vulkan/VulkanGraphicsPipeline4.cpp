#include "VulkanGraphicsPipeline4.hpp"

namespace lve {

constexpr u32 MAX_TEXTURES = 4096; // NOTE: Choose according to litmits and memory

VulkanGraphicsPipeline4::VulkanGraphicsPipeline4(const PipelineDescriptor& desc)
  : m_device(desc.device), m_numImages(desc.numImages)
{
  if (!desc.isTex2D) {
    error("[VulkanGraphicsPipeline4::VulkanGraphicsPipeline4] [desc.isTex2D] is required");
  }

  createDescriptorSetLayout(desc);
  initCommon(desc);
}

VulkanGraphicsPipeline4::~VulkanGraphicsPipeline4() {
  vkDestroyPipelineLayout(m_device, m_pipelineLayout, nullptr);
  vkDestroyPipeline(m_device, m_pipeline, nullptr);
  vkDestroyDescriptorPool(m_device, m_descriptorPool, nullptr);
  vkDestroyDescriptorSetLayout(m_device, m_descriptorSetLayout, nullptr);
  dprint("Destroyed graphics pipeline");
}

void VulkanGraphicsPipeline4::bind(VkCommandBuffer cmdBuf) {
  vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
}

void VulkanGraphicsPipeline4::allocateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets) {
  u32 maxSets            = m_numImages;                // 1 set per image: 0
  u32 uniformBufferCount = m_numImages * 1;            // 1 UBO per image: Matrices (just WVP right now)
  u32 storageBufferCount = m_numImages * 3;            // 3 SSBO per image: VB, IB, MetaData
  u32 textureCount       = m_numImages * MAX_TEXTURES; // 1 Array of textures per image

  createDescriptorPool(textureCount, uniformBufferCount, storageBufferCount, maxSets);
  allocateDescriptorSetsInternal(descriptorSets);
}

void VulkanGraphicsPipeline4::updateDescriptorSets(const ModelDesc& modelDesc, std::vector<VkDescriptorSet>& descriptorSets) {
  u32 numBindings = Binding_NumBindings;

  std::vector<VkWriteDescriptorSet> writeDescriptorSets(m_numImages * numBindings);
  std::vector<VkDescriptorBufferInfo> bufferInfo_Uniforms(m_numImages);

  for (u32 imageIdx = 0; imageIdx < m_numImages; imageIdx++) {
    bufferInfo_Uniforms[imageIdx].buffer = modelDesc.m_uniforms[imageIdx];
    bufferInfo_Uniforms[imageIdx].offset = 0;
    bufferInfo_Uniforms[imageIdx].range = VK_WHOLE_SIZE;
  }

  u32 textureCount = modelDesc.m_materials.size();
  std::vector<VkDescriptorImageInfo> imageInfos(textureCount);

  for (size_t i = 0; i < textureCount; i++) {
    imageInfos[i].sampler = modelDesc.m_materials[i].m_sampler;
    imageInfos[i].imageView = modelDesc.m_materials[i].m_imageView;
    imageInfos[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  }

  VkDescriptorBufferInfo bufferInfo_VB{
    .buffer = modelDesc.m_vb,
    .offset = 0,
    .range = VK_WHOLE_SIZE,
  };

  VkDescriptorBufferInfo bufferInfo_IB{
    .buffer = modelDesc.m_ib,
    .offset = 0,
    .range = VK_WHOLE_SIZE,
  };

  VkDescriptorBufferInfo metaDataBufferInfo{
    .buffer = modelDesc.m_metaData,
    .offset = 0,
    .range = VK_WHOLE_SIZE,
  };

  for (u32 imageIdx = 0, wdsIdx = 0; imageIdx < m_numImages; imageIdx++) {
    VkDescriptorSet dstSet = descriptorSets[imageIdx];

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_VB,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .pImageInfo = nullptr,
      .pBufferInfo = &bufferInfo_VB,
      .pTexelBufferView = nullptr,
    };

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_IB,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .pImageInfo = nullptr,
      .pBufferInfo = &bufferInfo_IB,
      .pTexelBufferView = nullptr,
    };

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_Texture2D,
      .dstArrayElement = 0,
      .descriptorCount = textureCount,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .pImageInfo = imageInfos.data(),
      .pBufferInfo = nullptr,
      .pTexelBufferView = nullptr,
    };

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_Uniform,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .pImageInfo = nullptr,
      .pBufferInfo = &bufferInfo_Uniforms[imageIdx],
      .pTexelBufferView = nullptr,
    };

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_MetaData,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .pImageInfo = nullptr,
      .pBufferInfo = &metaDataBufferInfo,
      .pTexelBufferView = nullptr,
    };
  };

  vkUpdateDescriptorSets(m_device, writeDescriptorSets.size(), writeDescriptorSets.data(), 0, nullptr);
}

VkPipelineLayout VulkanGraphicsPipeline4::getPipelineLayout() const {
  return m_pipelineLayout;
}

void VulkanGraphicsPipeline4::initCommon(const PipelineDescriptor& desc) {
  std::array<VkPipelineShaderStageCreateInfo, 2> shaderStageInfos{};
  shaderStageInfos[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  shaderStageInfos[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
  shaderStageInfos[0].module = desc.vs;
  shaderStageInfos[0].pName = "main";

  shaderStageInfos[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  shaderStageInfos[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
  shaderStageInfos[1].module = desc.fs;
  shaderStageInfos[1].pName = "main";

  VkPipelineVertexInputStateCreateInfo vertexInputStateInfo{};
  vertexInputStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

  VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateInfo{};
  inputAssemblyStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
  inputAssemblyStateInfo.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  inputAssemblyStateInfo.primitiveRestartEnable = VK_FALSE;

  VkExtent2D windowExtent = utils::GetWindowExtent(desc.window);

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
  rasterStateInfo.cullMode = VK_CULL_MODE_BACK_BIT;
  rasterStateInfo.frontFace = VK_FRONT_FACE_CLOCKWISE;
  rasterStateInfo.lineWidth = 1.f;

  VkPipelineMultisampleStateCreateInfo multisampleStateInfo{};
  multisampleStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
  multisampleStateInfo.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
  multisampleStateInfo.sampleShadingEnable = VK_FALSE;
  multisampleStateInfo.minSampleShading = 1.f;

  VkPipelineDepthStencilStateCreateInfo depthStencilStateInfo{};
  depthStencilStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
  depthStencilStateInfo.depthTestEnable = VK_TRUE;
  depthStencilStateInfo.depthWriteEnable = VK_TRUE;
  depthStencilStateInfo.depthCompareOp = desc.depthCompareOp;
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
  layoutInfo.setLayoutCount = 1;
  layoutInfo.pSetLayouts = &m_descriptorSetLayout;

  VkResult res = vkCreatePipelineLayout(m_device, &layoutInfo, nullptr, &m_pipelineLayout);
  CHECK_VK_RESULT(res, "vkCreatePipelineLayout");

  VkPipelineRenderingCreateInfo renderingInfo{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR,
    .pNext = nullptr,
    .viewMask = 0,
    .colorAttachmentCount = 1,
    .pColorAttachmentFormats = &desc.colorFormat,
    .depthAttachmentFormat = desc.depthFormat,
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

  res = vkCreateGraphicsPipelines(m_device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_pipeline);
  CHECK_VK_RESULT(res, "vkCreateGraphicsPipelines");
  dprint("Created graphics pipeline");
}

void VulkanGraphicsPipeline4::createDescriptorPool(u32 textureCount, u32 uniformBufferCount, u32 storageBufferCount, u32 maxSets) {
  std::vector<VkDescriptorPoolSize> poolSizes;

  if (textureCount)
    poolSizes.push_back({
      .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .descriptorCount = textureCount,
    });

  if (uniformBufferCount)
    poolSizes.push_back({
      .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .descriptorCount = uniformBufferCount,
    });

  if (storageBufferCount)
    poolSizes.push_back({
      .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = storageBufferCount,
    });

  VkDescriptorPoolCreateInfo poolInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0,
    .maxSets = maxSets,
    .poolSizeCount = static_cast<u32>(poolSizes.size()),
    .pPoolSizes = poolSizes.empty() ? nullptr : poolSizes.data(),
  };

  VkResult res = vkCreateDescriptorPool(m_device, &poolInfo, nullptr, &m_descriptorPool);
  CHECK_VK_RESULT(res, "vkCreateDescriptorPool");
  dprint("Created descriptor pool");
}

void VulkanGraphicsPipeline4::createDescriptorSetLayout(const PipelineDescriptor& desc) {
  std::vector<VkDescriptorSetLayoutBinding> layoutBindings;

  if (desc.isVB)
    layoutBindings.push_back({
      .binding = Binding_VB,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
    });

  if (desc.isIB)
    layoutBindings.push_back({
      .binding = Binding_IB,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
    });

  if (desc.isTex2D)
    layoutBindings.push_back({
      .binding = Binding_Texture2D,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .descriptorCount = MAX_TEXTURES,
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
      .pImmutableSamplers = nullptr,
    });

  if (desc.isUniform)
    layoutBindings.push_back({
      .binding = Binding_Uniform,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
    });

  layoutBindings.push_back({
    .binding = Binding_MetaData,
    .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
    .pImmutableSamplers = nullptr,
  });

  VkDescriptorSetLayoutCreateInfo layoutInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0, // Must be zero
    .bindingCount = static_cast<u32>(layoutBindings.size()),
    .pBindings = layoutBindings.data(),
  };

  VkResult res = vkCreateDescriptorSetLayout(m_device, &layoutInfo, nullptr, &m_descriptorSetLayout);
  CHECK_VK_RESULT(res, "vkCreateDescriptorSetLayout");
}

void VulkanGraphicsPipeline4::allocateDescriptorSetsInternal(std::vector<VkDescriptorSet> &descriptorSets) {
  std::vector<VkDescriptorSetLayout> layouts(m_numImages, m_descriptorSetLayout);

  VkDescriptorSetAllocateInfo allocInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
    .pNext = nullptr,
    .descriptorPool = m_descriptorPool,
    .descriptorSetCount = static_cast<u32>(layouts.size()),
    .pSetLayouts = layouts.data(),
  };

  descriptorSets.resize(m_numImages);

  VkResult res = vkAllocateDescriptorSets(m_device, &allocInfo, descriptorSets.data());
  CHECK_VK_RESULT(res, "vkAllocateDescriptorSets");
}

} // namespace lve

