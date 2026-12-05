#pragma once

#include "model_desc.hpp"

namespace lve {

class BigTextureArray {
public:
  void init(VkDevice device, VkDescriptorPool descPool, u32 maxTextures, u32 bindingPoint);
  void createTextureArray(const std::vector<ModelDesc>& modelDescs);
  void destroy();

  VkDescriptorSetLayout getDescriptorSetLayout() const;
  VkDescriptorSet getDescriptorSets() const;

private:
  VkDevice m_device = VK_NULL_HANDLE;
  VkDescriptorSetLayout m_descSetLayout = VK_NULL_HANDLE;
  VkDescriptorSet m_descSet = VK_NULL_HANDLE;
  u32 m_bindingPoint = 0;

private:
  void createDescriptorSetLayout(u32 maxTextures);
  void allocDescriptorSets(VkDescriptorPool descPool, u32 maxTextures);
};

} // namespace lve

