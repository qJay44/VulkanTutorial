#pragma once

#include "../VulkanGraphicsPipeline.hpp"

namespace lve {

class FullscreenQuadPipeline : public VulkanGraphicsPipeline {
public:
  enum Binding {
    Binding_Texture2D,
    Binding_NumBindings,
  };

  FullscreenQuadPipeline() = default;

  void updateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets, const VulkanTexture& tex);
	void recordCommandBuffer(VkCommandBuffer cmdBuf);

protected:
  virtual std::vector<VkDescriptorSetLayout> createDescriptorSetLayouts(VulkanCore& core);
  virtual VkCullModeFlags getCullMode() const;
};

} // namespace lve

