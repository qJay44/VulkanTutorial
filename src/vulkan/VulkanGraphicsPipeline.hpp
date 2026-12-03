#pragma once

#include "VulkanCore.hpp"
#include "VulkanShader.hpp"

namespace lve {

class VulkanGraphicsPipeline {
public:
  VulkanGraphicsPipeline() = default;

  void init(VulkanCore& core, VkDescriptorPool descPool, const fspath& vsPath, const fspath& fsPath);

  void bind(VkCommandBuffer cmdBuf, VkDescriptorSet& descriptorSet);
  void allocateDescriptorSets(u32 descCount, std::vector<VkDescriptorSet>& descriptorSets);

  void destroy();

protected:
  VkDevice m_device = VK_NULL_HANDLE;

protected:
  virtual VkDescriptorSetLayout createDescriptorSetLayout(VulkanCore& core) = 0;
  virtual VkCullModeFlags getCullMode() const;

private:
  VulkanShader m_vs;
  VulkanShader m_fs;
  VkPipeline m_pipeline = VK_NULL_HANDLE;
  VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE; // shared pool, don't destroy
  VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;

private:
  // Why return, and not write directly to [m_pipeline]?
  VkPipeline createPipeline(
    GLFWwindow* window,
    VkFormat colorFormat,
    VkFormat depthFormat,
    VkCompareOp depthCompareOp
  );
};

} // namespace lve

