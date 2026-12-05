#include "LightingProgram.hpp"

namespace lve {

void LightingProgram::init(
  VulkanCore& core,
  VkDescriptorPool descPool,
  VkDescriptorSetLayout textureDescSetLayout,
  VkDescriptorSet textureDescSet,
  VkShaderModule vs,
  VkShaderModule fs,
  LightingMode lightingMode
) {
  m_textureDescSetLayout = textureDescSetLayout;
  m_textureDescSet = textureDescSet;
  m_numImages = core.getNumImages();

  VkSpecializationMapEntry specMapEntry{
    .constantID = 0,
    .offset = 0,
    .size = sizeof(u32),
  };

  VkSpecializationInfo specInfo{
    .mapEntryCount = 1,
    .pMapEntries = &specMapEntry,
    .dataSize = sizeof(u32),
    .pData = &lightingMode,
  };

  VulkanGraphicsPipeline::init(core, descPool, vs, fs, nullptr, &specInfo);
}

size_t LightingProgram::getUniformBuffersSizeVS(size_t numSubmeshes) {
  return numSubmeshes * sizeof(UniformDataVS);
}

size_t LightingProgram::getUniformBuffersSizeFS() {
  return sizeof(UniformDataFS);
}

void LightingProgram::destroy() {
  VulkanGraphicsPipeline::destroy(false);
  // The first layout was created externally and belongs to the global texture array,
	// so we don't destroy it here.
	// The second layout was created by this class, so we destroy it.
  vkDestroyDescriptorSetLayout(m_device, m_descriptorSetLayouts[1], nullptr);
}

void LightingProgram::bind(u32 imageIndex, VkCommandBuffer cmdBuf, VkDescriptorSet& descSet, u32 baseTextureIndex) {
  (void) imageIndex;

  std::vector<VkDescriptorSet> descSets = {m_textureDescSet, descSet};
  VulkanGraphicsPipeline::bind(cmdBuf, descSets);

  vkCmdPushConstants(cmdBuf, m_pipelineLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(u32), &baseTextureIndex);
}

void LightingProgram::allocateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets) {
	// The first descriptor set layout belongs to the global texture array.
  // The second descriptor set layout belongs to the per-model data (vertex/index buffers, uniforms, etc). Here
  // we allocate descriptor sets for the second layout, hence the index 1 in the call below.
  VulkanGraphicsPipeline::allocateDescriptorSets(m_numImages, descriptorSets, 1);
}

void LightingProgram::updateDescriptorSets(
  const ModelDesc& modelDesc,
  std::vector<VkDescriptorSet>& descSets,
  std::vector<VulkanBufferAndMemory>& ubosVS,
  std::vector<VulkanBufferAndMemory>& ubosFS
) {
  std::vector<VkDescriptorBufferInfo> bufferInfo_UniformsVS(descSets.size());

  for (size_t i = 0; i < descSets.size(); i++) {
    bufferInfo_UniformsVS[i].buffer = ubosVS[i].m_buffer;
    bufferInfo_UniformsVS[i].offset = 0;
    bufferInfo_UniformsVS[i].range = VK_WHOLE_SIZE;
  }

  std::vector<VkDescriptorBufferInfo> bufferInfo_UniformsFS(descSets.size());

  for (size_t i = 0; i < descSets.size(); i++) {
    bufferInfo_UniformsFS[i].buffer = ubosFS[i].m_buffer;
    bufferInfo_UniformsFS[i].offset = 0;
    bufferInfo_UniformsFS[i].range = VK_WHOLE_SIZE;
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

  std::vector<VkWriteDescriptorSet> writeDescriptorSets(descSets.size() * Binding_NumBindings);

  for (u32 i = 0, wdsIdx = 0; i < descSets.size(); i++) {
    VkDescriptorSet dstSet = descSets[i];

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
      .dstBinding = Binding_UniformVS,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .pImageInfo = nullptr,
      .pBufferInfo = &bufferInfo_UniformsVS[i],
      .pTexelBufferView = nullptr,
    };

    writeDescriptorSets[wdsIdx++] = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .pNext = nullptr,
      .dstSet = dstSet,
      .dstBinding = Binding_UniformFS,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .pImageInfo = nullptr,
      .pBufferInfo = &bufferInfo_UniformsFS[i],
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

void LightingProgram::updateUniformBuffers(
  u32 imageIndex,
  const mat4& WVP,
  const mat4& world,
  const std::vector<mat4>& submeshTransformations,
  const vec4& ambientLight,
  const vec3& lightDir,
  const vec4& lightColor,
  std::vector<VulkanBufferAndMemory>& ubosVS,
  std::vector<VulkanBufferAndMemory>& ubosFS
) {
  std::vector<UniformDataVS> uboDatasVS(submeshTransformations.size());

  for (size_t i = 0; i < uboDatasVS.size(); i++) {
    mat4 worldAndBase = world * submeshTransformations[i];
    mat4 normalMatrix = glm::transpose(glm::inverse(mat3(worldAndBase)));

    uboDatasVS[i].WVP = WVP * submeshTransformations[i];
    uboDatasVS[i].normalMatrix = normalMatrix;
  }

  ubosVS[imageIndex].update(m_device, uboDatasVS.data(), sizeof(UniformDataVS) * uboDatasVS.size());

  UniformDataFS uboDataFS{
    .ambientLight = ambientLight,
    .lightDir = vec4(lightDir, 0.f),
    .lightColor = lightColor,
  };

  ubosFS[imageIndex].update(m_device, &uboDataFS, sizeof(UniformDataFS));
}

std::vector<VkDescriptorSetLayout> LightingProgram::createDescriptorSetLayouts(VulkanCore& core) {
  std::vector<VkDescriptorSetLayoutBinding> layoutBindings{
    {
      .binding = Binding_VB,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
    },
    {
      .binding = Binding_IB,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
    },
    {
      .binding = Binding_UniformVS,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
    },
    {
      .binding = Binding_UniformFS,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
      .pImmutableSamplers = nullptr,
    },
    {
      .binding = Binding_MetaData,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
    }
  };

  return {m_textureDescSetLayout, core.createDescriptorSetLayout(layoutBindings)};
}

std::vector<VkPushConstantRange> LightingProgram::getPushConstantRange() const {
  return {
    VkPushConstantRange{
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
      .offset = 0,
      .size = sizeof(u32)
    }
  };
}

} // namespace lve

