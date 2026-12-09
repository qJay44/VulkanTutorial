#pragma once

#include "VulkanCore.hpp"
#include "VulkanShader.hpp"

namespace lve {

class VulkanGraphicsPipeline {
public:
  VulkanGraphicsPipeline() = default;

  void init(
    VulkanCore& core,
    VkDescriptorPool descPool,
    const fspath& vsPath,
    const fspath& fsPath
  );

  void init(
    VulkanCore& core,
    VkDescriptorPool descPool,
    VkShaderModule vs,
    VkShaderModule fs,
    VkSpecializationInfo* specInfoVS,
    VkSpecializationInfo* specInfoFS
  );

  void init(
    VulkanCore& core,
    VkFormat colorFormat,
    VkDescriptorPool descPool,
    VkShaderModule vs,
    VkShaderModule fs,
    VkSpecializationInfo* specInfoVS,
    VkSpecializationInfo* specInfoFS
  );

  void bind(VkCommandBuffer cmdBuf, VkDescriptorSet descSet);
  void bind(VkCommandBuffer cmdBuf, const std::vector<VkDescriptorSet>& descSets);
  void bind(VkCommandBuffer cmdBuf);
  void allocateDescriptorSets(u32 descCount, std::vector<VkDescriptorSet>& descriptorSets, u32 descSetLayoutIndex);

  void destroy(bool destroyLayouts);

protected:
  VulkanShader m_vs;
  VulkanShader m_fs;
  VkDevice m_device = VK_NULL_HANDLE;
  std::vector<VkDescriptorSetLayout> m_descriptorSetLayouts{VK_NULL_HANDLE};
  VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;

protected:
  virtual std::vector<VkDescriptorSetLayout> createDescriptorSetLayouts(VulkanCore& core) = 0;
  virtual std::vector<VkPushConstantRange> getPushConstantRange() const;
  virtual VkCullModeFlags getCullMode() const;
  virtual VkCullModeFlags getDepthTestEnable() const;

private:
  VkPipeline m_pipeline = VK_NULL_HANDLE;
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE; // shared pool, don't destroy

private:
  // Why return, and not write directly to [m_pipeline]?
  VkPipeline createPipeline(
    GLFWwindow* window,
    VkShaderModule vs,
    VkShaderModule fs,
    VkFormat colorFormat,
    VkFormat depthFormat,
    VkCompareOp depthCompareOp,
    VkSpecializationInfo* specInfoVS,
    VkSpecializationInfo* specInfoFS
  );
};

} // namespace lve

