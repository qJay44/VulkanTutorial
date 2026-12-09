#pragma once

#include "../VulkanGraphicsPipeline.hpp"

namespace lve {

class ToneMappingPipeline : public VulkanGraphicsPipeline {
public:
  enum Binding {
    Binding_Texture2D,
    Binding_NumBindings,
  };

  enum ToneMap : u32 {
    ToneMap_NoToneMap,
    ToneMap_Reinhard,
  };

  ToneMappingPipeline() = default;

  void init(VulkanCore& core, VkDescriptorPool descPool);
  void bind(VkCommandBuffer cmdBuf, VkDescriptorSet& descSet);
  void allocateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets);
  void updateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets, const std::vector<OffscreenImage>& offscreenImages);
	void recordCommandBuffer(VkCommandBuffer cmdBuf);
  void destroy();

protected:
  std::vector<VkDescriptorSetLayout> createDescriptorSetLayouts(VulkanCore& core) override;
  std::vector<VkPushConstantRange> getPushConstantRange() const override;
  VkCullModeFlags getCullMode() const override;
  VkCullModeFlags getDepthTestEnable() const override;

private:
  u32 m_numImages = 0;
  // [m_vs] and [m_fs] are now protected members of VulkanGraphicsPipeline
};

} // namespace lve

