#include "VulkanGraphicsPipeline3.hpp"

namespace lve {

constexpr u32 MAX_TEXTURES = 4096; // NOTE: Choose according to litmits and memory

VulkanGraphicsPipeline3::VulkanGraphicsPipeline3(const PipelineDescriptor& desc)
  : m_device(desc.device), m_numImages(desc.numImages)
{
  if (!desc.isTex2D) {
    error("[VulkanGraphicsPipeline3::VulkanGraphicsPipeline3] [desc.isTex2D] is required");
  }

  createDescriptorSetLayoutCommon(desc);
  createDescriptorSetLayoutTextures();
  initCommon(desc);
}

VulkanGraphicsPipeline3::~VulkanGraphicsPipeline3() {
  vkDestroyPipelineLayout(m_device, m_pipelineLayout, nullptr);
  vkDestroyPipeline(m_device, m_pipeline, nullptr);
  vkDestroyDescriptorPool(m_device, m_descriptorPool, nullptr);
  vkDestroyDescriptorSetLayout(m_device, m_descriptorSetLayoutCommon, nullptr);
  vkDestroyDescriptorSetLayout(m_device, m_descriptorSetLayoutTextures, nullptr);
  dprint("Destroyed graphics pipeline");
}

void VulkanGraphicsPipeline3::bind(VkCommandBuffer cmdBuf) {
  vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
}

void VulkanGraphicsPipeline3::allocateDescriptorSets(
  u32 numSubmeshes,
  std::vector<std::vector<VkDescriptorSet>>& descriptorSets,
  VkDescriptorSet& texturesDescriptorSet
) {
                                                   // E.g. numSubmenes = 1, m_numImages = 4

  u32 commonSetCount = numSubmeshes * m_numImages; // 4 sets (set = 0)
  u32 textureSetCount = 1;                         // 1 set  (set = 1)

  u32 maxSets = commonSetCount + textureSetCount;  // 5 sets to allocate
  u32 uniformBufferCount = commonSetCount * 1;     // 1 UBO per set 0 -> 4
  u32 storageBufferCount = commonSetCount * 2 + 1; // 2 SSBOs per set 0 -> 4, 1 SSBO for set 1
  u32 textureCount = MAX_TEXTURES;                 // MAX_TEXTURE samplers for set 1

  createDescriptorPool(textureCount, uniformBufferCount, storageBufferCount, maxSets);
  allocateDescriptorSetsCommon(numSubmeshes, descriptorSets);
  allocateDescriptorSetsTextures(texturesDescriptorSet);
}

void VulkanGraphicsPipeline3::updateDescriptorSets(
  const ModelDesc& modelDesc,
  std::vector<std::vector<VkDescriptorSet>>& descriptorSets,
  VkDescriptorSet& texturesDescriptorSet
) {
  updateDescriptorSetsCommon(modelDesc, descriptorSets);
  updateDescriptorSetsTextures(modelDesc, texturesDescriptorSet);
}

VkPipelineLayout VulkanGraphicsPipeline3::getPipelineLayout() const {
  return m_pipelineLayout;
}

void VulkanGraphicsPipeline3::initCommon(const PipelineDescriptor& desc) {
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

  std::vector<VkDescriptorSetLayout> setLayouts = {m_descriptorSetLayoutCommon, m_descriptorSetLayoutTextures};

  VkPipelineLayoutCreateInfo layoutInfo{};
  layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  layoutInfo.setLayoutCount = static_cast<u32>(setLayouts.size());
  layoutInfo.pSetLayouts = setLayouts.data();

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

void VulkanGraphicsPipeline3::createDescriptorPool(u32 textureCount, u32 uniformBufferCount, u32 storageBufferCount, u32 maxSets) {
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

void VulkanGraphicsPipeline3::createDescriptorSetLayoutCommon(const PipelineDescriptor& desc) {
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

  if (desc.isUniform)
    layoutBindings.push_back({
      .binding = Binding_Uniform,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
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

  VkResult res = vkCreateDescriptorSetLayout(m_device, &layoutInfo, nullptr, &m_descriptorSetLayoutCommon);
  CHECK_VK_RESULT(res, "vkCreateDescriptorSetLayout");
}

void VulkanGraphicsPipeline3::createDescriptorSetLayoutTextures() {
  std::vector<VkDescriptorSetLayoutBinding> layoutBindings = {
    {
      .binding = Binding_Texture2D,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .descriptorCount = MAX_TEXTURES,
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
      .pImmutableSamplers = nullptr,
    },
    {
      .binding = Binding_MetaData,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
    },
  };

  VkDescriptorSetLayoutCreateInfo layoutInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0, // Must be zero
    .bindingCount = static_cast<u32>(layoutBindings.size()),
    .pBindings = layoutBindings.data(),
  };

  VkResult res = vkCreateDescriptorSetLayout(m_device, &layoutInfo, nullptr, &m_descriptorSetLayoutTextures);
  CHECK_VK_RESULT(res, "vkCreateDescriptorSetLayout");
}

void VulkanGraphicsPipeline3::allocateDescriptorSetsCommon(u32 numSubmeshes, std::vector<std::vector<VkDescriptorSet>> &descriptorSets) {
  std::vector<VkDescriptorSetLayout> layouts(numSubmeshes, m_descriptorSetLayoutCommon);

  VkDescriptorSetAllocateInfo allocInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
    .pNext = nullptr,
    .descriptorPool = m_descriptorPool,
    .descriptorSetCount = static_cast<u32>(layouts.size()),
    .pSetLayouts = layouts.data(),
  };

  descriptorSets.resize(m_numImages);

  for (auto& submeshesDescSet : descriptorSets) {
    submeshesDescSet.resize(numSubmeshes);

    VkResult res = vkAllocateDescriptorSets(m_device, &allocInfo, submeshesDescSet.data());
    CHECK_VK_RESULT(res, "vkAllocateDescriptorSets (Common)");
  }
}

void VulkanGraphicsPipeline3::allocateDescriptorSetsTextures(VkDescriptorSet& descriptorSet) {
  VkDescriptorSetAllocateInfo allocInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
    .pNext = nullptr,
    .descriptorPool = m_descriptorPool,
    .descriptorSetCount = 1,
    .pSetLayouts = &m_descriptorSetLayoutTextures
  };

  VkResult res = vkAllocateDescriptorSets(m_device, &allocInfo, &descriptorSet);
  CHECK_VK_RESULT(res, "vkAllocateDescriptorSets (Textures)");
}

void VulkanGraphicsPipeline3::updateDescriptorSetsCommon(const ModelDesc& modelDesc, std::vector<std::vector<VkDescriptorSet>>& descriptorSets) {
  u32 numSubmeshes = (u32)descriptorSets[0].size();
  u32 numBindings = 3; // VB, IB, Uniform
  u32 descriptorWriteCount = m_numImages * numSubmeshes * numBindings;
  u32 wdsIdx = 0;

  std::vector<VkWriteDescriptorSet> writeDescriptorSet(descriptorWriteCount);

  std::vector<VkDescriptorBufferInfo> bufferInfo_VBs(numSubmeshes);
  std::vector<VkDescriptorBufferInfo> bufferInfo_IBs(numSubmeshes);
  std::vector<std::vector<VkDescriptorBufferInfo>> bufferInfo_Uniforms(m_numImages);

  for (u32 submeshIdx = 0; submeshIdx < numSubmeshes; submeshIdx++) {
    bufferInfo_VBs[submeshIdx].buffer = modelDesc.m_vb;
    bufferInfo_VBs[submeshIdx].offset = modelDesc.m_ranges[submeshIdx].m_vbRange.m_offset;
    bufferInfo_VBs[submeshIdx].range  = modelDesc.m_ranges[submeshIdx].m_vbRange.m_range;

    bufferInfo_IBs[submeshIdx].buffer = modelDesc.m_ib;
    bufferInfo_IBs[submeshIdx].offset = modelDesc.m_ranges[submeshIdx].m_ibRange.m_offset;
    bufferInfo_IBs[submeshIdx].range  = modelDesc.m_ranges[submeshIdx].m_ibRange.m_range;
  }

  for (u32 imageIdx = 0; imageIdx < m_numImages; imageIdx++) {
    auto& curr = bufferInfo_Uniforms[imageIdx];
    curr.reserve(numSubmeshes);

    for (u32 submeshIdx = 0; submeshIdx < numSubmeshes; submeshIdx++) {
      curr.push_back({
        .buffer = modelDesc.m_uniforms[imageIdx],
        .offset = modelDesc.m_ranges[submeshIdx].m_uniformRange.m_offset,
        .range  = modelDesc.m_ranges[submeshIdx].m_uniformRange.m_range,
      });
    }
  }

  for (u32 imageIdx = 0; imageIdx < m_numImages; imageIdx++) {
    for (u32 submeshIdx = 0; submeshIdx < numSubmeshes; submeshIdx++) {
      VkDescriptorSet dstSet = descriptorSets[imageIdx][submeshIdx];

      writeDescriptorSet[wdsIdx++] = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = nullptr,
        .dstSet = dstSet,
        .dstBinding = Binding_VB,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .pImageInfo = nullptr,
        .pBufferInfo = &bufferInfo_VBs[submeshIdx],
        .pTexelBufferView = nullptr,
      };

      writeDescriptorSet[wdsIdx++] = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = nullptr,
        .dstSet = dstSet,
        .dstBinding = Binding_IB,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .pImageInfo = nullptr,
        .pBufferInfo = &bufferInfo_IBs[submeshIdx],
        .pTexelBufferView = nullptr,
      };

      writeDescriptorSet[wdsIdx++] = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = nullptr,
        .dstSet = dstSet,
        .dstBinding = Binding_Uniform,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .pImageInfo = nullptr,
        .pBufferInfo = &bufferInfo_Uniforms[imageIdx][submeshIdx],
        .pTexelBufferView = nullptr,
      };
    }
  }

  vkUpdateDescriptorSets(m_device, descriptorWriteCount, writeDescriptorSet.data(), 0, nullptr);
}
void VulkanGraphicsPipeline3::updateDescriptorSetsTextures(const ModelDesc& modelDesc, VkDescriptorSet& texturesDescriptorSet) {
  u32 textureCount = modelDesc.m_materials.size();

  std::vector<VkDescriptorImageInfo> imageInfos(textureCount);
  for (size_t i = 0; i < textureCount; i++) {
    imageInfos[i].sampler = modelDesc.m_materials[i].m_sampler;
    imageInfos[i].imageView = modelDesc.m_materials[i].m_imageView;
    imageInfos[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  }

  VkDescriptorBufferInfo metaDataBufferInfo{
    .buffer = modelDesc.m_metaData,
    .offset = 0,
    .range = VK_WHOLE_SIZE,
  };

  std::vector<VkWriteDescriptorSet> writeDescriptorSet = {
    {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = texturesDescriptorSet,
      .dstBinding = Binding_Texture2D,
      .dstArrayElement = 0,
      .descriptorCount = textureCount,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .pImageInfo = imageInfos.data(),
      .pBufferInfo = nullptr,
      .pTexelBufferView = nullptr,
    },
    {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = texturesDescriptorSet,
      .dstBinding = Binding_MetaData,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .pImageInfo = nullptr,
      .pBufferInfo = &metaDataBufferInfo,
      .pTexelBufferView = nullptr,
    },
  };

  vkUpdateDescriptorSets(m_device, writeDescriptorSet.size(), writeDescriptorSet.data(), 0, nullptr);
}

} // namespace lve

