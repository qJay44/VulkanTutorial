#pragma once

#include "../VulkanComputePipeline.hpp"

namespace lve {

class PostprocessComputePipeline : public VulkanComputePipeline {
public:

  enum Binding {
    Binding_ImageInput,
    Binding_ImageOutput,
    Binding_NumBindings,
  };

  PostprocessComputePipeline() = default;

  void updateDescriptorSets(
    std::vector<VkDescriptorSet>& descriptorSets,
    const std::vector<VkImageView>& swapChainImageViews,
    const std::vector<OffscreenImage>& offlineImages
  );

protected:
  virtual VkDescriptorSetLayout createDescriptorSetLayout(VulkanCore& core);
};

} // namespace lve

