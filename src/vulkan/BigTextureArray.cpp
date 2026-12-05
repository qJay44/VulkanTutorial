#include "BigTextureArray.hpp"

namespace lve {

void BigTextureArray::init(VkDevice device, VkDescriptorPool descPool, u32 maxTextures, u32 bindingPoint) {
  m_device = device;
  m_bindingPoint = bindingPoint;
  createDescriptorSetLayout(maxTextures);
  allocDescriptorSets(descPool, maxTextures);
}

void BigTextureArray::createTextureArray(const std::vector<ModelDesc>& modelDescs) {
  u32 totalTextureCount = 0;
  for (const ModelDesc& md : modelDescs)
    totalTextureCount += md.m_materials.size();

  assert(totalTextureCount);

  std::vector<VkDescriptorImageInfo> imageInfos(totalTextureCount);
  u32 index = 0;

  for (const ModelDesc& md : modelDescs) {
    for (size_t i = 0; i < md.m_materials.size(); i++) {
      imageInfos[index].sampler = md.m_materials[i].m_sampler;
      imageInfos[index].imageView = md.m_materials[i].m_imageView;
      imageInfos[index].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      index++;
    }
  }

  VkWriteDescriptorSet writeDescriptorSet{
    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
    .pNext = nullptr,
    .dstSet = m_descSet,
    .dstBinding = m_bindingPoint,
    .dstArrayElement = 0,
    .descriptorCount = totalTextureCount,
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .pImageInfo = imageInfos.data(),
    .pBufferInfo = nullptr,
    .pTexelBufferView = nullptr,
  };

  vkUpdateDescriptorSets(m_device, 1, &writeDescriptorSet, 0, nullptr);
}

void BigTextureArray::destroy() {
  vkDestroyDescriptorSetLayout(m_device, m_descSetLayout, nullptr);
}

VkDescriptorSetLayout BigTextureArray::getDescriptorSetLayout() const { return m_descSetLayout; }
VkDescriptorSet BigTextureArray::getDescriptorSets() const { return m_descSet; }

void BigTextureArray::createDescriptorSetLayout(u32 maxTextures) {
  VkDescriptorBindingFlags bindingFlags =
    VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
    VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT |
    VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;

  VkDescriptorSetLayoutBindingFlagsCreateInfo bindingFlagsCreateInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
    .pNext = nullptr,
    .bindingCount = 1, // Matches the number of bindings in layout
    .pBindingFlags = &bindingFlags,
  };

  VkDescriptorSetLayoutBinding layoutBinding{
    .binding = m_bindingPoint,
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .descriptorCount = maxTextures,
    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
    .pImmutableSamplers = nullptr,
  };

  VkDescriptorSetLayoutCreateInfo layoutCreateInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
    .pNext = &bindingFlagsCreateInfo,
    .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
    .bindingCount = 1,
    .pBindings = &layoutBinding,
  };

  VkResult res = vkCreateDescriptorSetLayout(m_device, &layoutCreateInfo, nullptr, &m_descSetLayout);
  CHECK_VK_RESULT(res, "vkCreateDescriptorSetLayout");
}

void BigTextureArray::allocDescriptorSets(VkDescriptorPool descPool, u32 maxTextures) {
  VkDescriptorSetVariableDescriptorCountAllocateInfo descSetVarSetCountAllocInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO,
    .pNext = nullptr,
    .descriptorSetCount = 1,
    .pDescriptorCounts = &maxTextures,
  };

  VkDescriptorSetAllocateInfo descSetAllocInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
    .pNext = &descSetVarSetCountAllocInfo,
    .descriptorPool = descPool,
    .descriptorSetCount = 1,
    .pSetLayouts = &m_descSetLayout,
  };

  VkResult res = vkAllocateDescriptorSets(m_device, &descSetAllocInfo, &m_descSet);
  CHECK_VK_RESULT(res, "vkAllocateDescriptorSets");
}

} // namespace lve

