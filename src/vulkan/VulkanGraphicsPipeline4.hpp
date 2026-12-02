#pragma once

#include "model_desc.hpp"

namespace lve {

class VulkanGraphicsPipeline4 {
public:
  struct PipelineDescriptor {
    VkDevice device = VK_NULL_HANDLE;
    GLFWwindow* window = nullptr;
    VkShaderModule vs = VK_NULL_HANDLE;
    VkShaderModule fs = VK_NULL_HANDLE;
    u32 numImages = 0;
    VkFormat colorFormat = VK_FORMAT_UNDEFINED;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    VkCompareOp depthCompareOp = VK_COMPARE_OP_LESS;
    bool isVB = false;
    bool isIB = false;
    bool isUniform = false;
    bool isTex2D = false;
  };

  enum Binding {
    Binding_VB,
    Binding_IB,
    Binding_Texture2D,
    Binding_Uniform,
    Binding_MetaData,
    Binding_NumBindings,
  };

  VulkanGraphicsPipeline4(const PipelineDescriptor& desc);

  ~VulkanGraphicsPipeline4();

  void bind(VkCommandBuffer cmdBuf);

  void allocateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets);
  void updateDescriptorSets(const ModelDesc& modelDesc, std::vector<VkDescriptorSet>& descriptorSets);

  VkPipelineLayout getPipelineLayout() const;

private:
  VkDevice m_device = VK_NULL_HANDLE;
  u32 m_numImages = 0;

  VkPipeline m_pipeline = VK_NULL_HANDLE;
  VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
  VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;

private:
  void initCommon(const PipelineDescriptor& desc);

  void createDescriptorPool(u32 textureCount, u32 uniformBufferCount, u32 storageBufferCount, u32 maxSets);
  void createDescriptorSetLayout(const PipelineDescriptor& desc);

  void allocateDescriptorSetsInternal(std::vector<VkDescriptorSet>& descriptorSets);
};

} // namespace lve

