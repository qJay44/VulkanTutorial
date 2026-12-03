#pragma once

#include "VulkanMesh.hpp"

namespace lve {

class VulkanGraphicsPipeline1 {
public:
  VulkanGraphicsPipeline1() = default;
  ~VulkanGraphicsPipeline1();

  void init(
    VkDevice device,
    GLFWwindow* window,
    VkRenderPass renderPass,
    VkShaderModule vs,
    VkShaderModule fs,
    const VulkanMesh* mesh,
    u32 numImages,
    const std::vector<VulkanBufferAndMemory>& uniformBuffers,
    size_t uniformDataSize
  );

  void bind(VkCommandBuffer cmdBuf, u32 imageIndex);
  void destroy();

private:
  VkDevice m_device = nullptr;
  VkPipeline m_pipeline = nullptr;
  VkPipelineLayout m_pipelineLayout = nullptr;
  VkDescriptorPool m_descriptorPool;
  VkDescriptorSetLayout m_descriptorSetLayout;
  std::vector<VkDescriptorSet> m_descriptorSets;

private:
  void createDescriptorSets(
    const VulkanMesh* mesh,
    u32 numImages,
    const std::vector<VulkanBufferAndMemory>& uniformBuffers,
    size_t uniformDataSize
  );

  void createDescriptorPool(u32 numImages);
  void createDescriptorSetLayout(const std::vector<VulkanBufferAndMemory>& uniformBuffers, VulkanTexture* tex);
  void allocateDescriptorSets(u32 numImages);

  void updateDescriptorSets(
    const VulkanMesh* mesh,
    u32 numImages,
    const std::vector<VulkanBufferAndMemory>& uniformBuffers,
    size_t uniformDataSize
  );
};

} // namespace lve

