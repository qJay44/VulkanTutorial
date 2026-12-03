#pragma once

#include "../VulkanComputePipeline.hpp"

namespace lve {

class TexGenComputePipeline : public VulkanComputePipeline {
public:
  enum Binding {
    Binding_Image,
    Binding_UBO,
    Binding_NumBindings,
  };

  TexGenComputePipeline() = default;

  void updateDescriptorSets(
    std::vector<VkDescriptorSet>& descriptorSets,
    const VulkanTexture& tex,
    const std::vector<VulkanBufferAndMemory>& UBOs
  );

protected:
  virtual VkDescriptorSetLayout createDescriptorSetLayout(VulkanCore& core); // Just override?
};

} // namespace lve

