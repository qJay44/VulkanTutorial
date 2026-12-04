#include "LightingProgram.hpp"

namespace lve {

void LightingProgram::init(
  VulkanCore& core,
  VkDescriptorPool descPool,
  VkShaderModule vs,
  VkShaderModule fs,
  LightingMode lightingMode
) {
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
  allocateDescriptorSets(core.getNumImages(), m_descSets);
}

void LightingProgram::destroy() {
  VulkanGraphicsPipeline::destroy();
}

void LightingProgram::bind(u32 imageIndex, VkCommandBuffer cmdBuf) {
  VulkanGraphicsPipeline::bind(cmdBuf, m_descSets[imageIndex]);
}

void LightingProgram::updateDescriptorSets(
  const ModelDesc& modelDesc,
  std::vector<VulkanBufferAndMemory>& ubosVS,
  std::vector<VulkanBufferAndMemory>& ubosFS
) {
  std::vector<VkDescriptorBufferInfo> bufferInfo_UniformsVS(m_descSets.size());

  for (size_t i = 0; i < m_descSets.size(); i++) {
    bufferInfo_UniformsVS[i].buffer = ubosVS[i].m_buffer;
    bufferInfo_UniformsVS[i].offset = 0;
    bufferInfo_UniformsVS[i].range = VK_WHOLE_SIZE;
  }

  std::vector<VkDescriptorBufferInfo> bufferInfo_UniformsFS(m_descSets.size());

  for (size_t i = 0; i < m_descSets.size(); i++) {
    bufferInfo_UniformsFS[i].buffer = ubosFS[i].m_buffer;
    bufferInfo_UniformsFS[i].offset = 0;
    bufferInfo_UniformsFS[i].range = VK_WHOLE_SIZE;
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

  std::vector<VkWriteDescriptorSet> writeDescriptorSets(m_descSets.size() * Binding_NumBindings);

  for (u32 i = 0, wdsIdx = 0; i < m_descSets.size(); i++) {
    VkDescriptorSet dstSet = m_descSets[i];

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

VkDescriptorSetLayout LightingProgram::createDescriptorSetLayout(VulkanCore& core) {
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
      .binding = Binding_Texture2D,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .descriptorCount = MAX_TEXTURES,
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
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

  return core.createDescriptorSetLayout(layoutBindings);
}

} // namespace lve

