#pragma once

#include "VulkanCore.hpp"
#include "VulkanShader.hpp"

namespace lve {

class VulkanComputePipeline {
public:
  VulkanComputePipeline() = default;

  void init(VulkanCore& core, VkDescriptorPool descPool, const fspath& path);

	void recordCommandBuffer(VkDescriptorSet descSet, VkCommandBuffer cmdBuf, u32 groupCountX, u32 groupCountY, u32 groupCountZ);
  void allocateDescriptorSets(u32 descCount, std::vector<VkDescriptorSet>& descriptorSets);

  void destroy();

protected:
  VkDevice m_device = VK_NULL_HANDLE;
  u32 m_numImages = 0;

protected:
  virtual VkDescriptorSetLayout createDescriptorSetLayout(VulkanCore& core) = 0;

private:
  VulkanShader m_cs;
  VkPipeline m_pipeline = VK_NULL_HANDLE;
  VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE; // shared pool, don't destroy
  VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;

private:
  void createPipelineLayout();
  void createPipeline();
};

} // namespace lve

