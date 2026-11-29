#pragma once

#include "model_desc.hpp"

namespace lve {

class VulkanGraphicsPipeline3 {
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
    Binding_VB = 0,
    Binding_IB = 1,
    Binding_Uniform = 2,
    Binding_Texture2D = 0,
    Binding_MetaData = 1,
  };

  VulkanGraphicsPipeline3(const PipelineDescriptor& desc);

  ~VulkanGraphicsPipeline3();

  void bind(VkCommandBuffer cmdBuf);

  void allocateDescriptorSets(
    u32 numSubmeshes,
    std::vector<std::vector<VkDescriptorSet>>& descriptorSets,
    VkDescriptorSet& texturesDescriptorSet
  );

  void updateDescriptorSets(
    const ModelDesc& modelDesc,
    std::vector<std::vector<VkDescriptorSet>>& descriptorSets,
    VkDescriptorSet& texturesDescriptorSet
  );

  VkPipelineLayout getPipelineLayout() const;

private:
  VkDevice m_device = VK_NULL_HANDLE;
  u32 m_numImages = 0;

  VkPipeline m_pipeline = VK_NULL_HANDLE;
  VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
  VkDescriptorSetLayout m_descriptorSetLayoutCommon = VK_NULL_HANDLE;
  VkDescriptorSetLayout m_descriptorSetLayoutTextures = VK_NULL_HANDLE;

private:
  void initCommon(const PipelineDescriptor& desc);

  void createDescriptorPool(u32 textureCount, u32 uniformBufferCount, u32 storageBufferCount, u32 maxSets);
  void createDescriptorSetLayoutCommon(const PipelineDescriptor& desc);
  void createDescriptorSetLayoutTextures();

  void allocateDescriptorSetsCommon(u32 numSubmeshes, std::vector<std::vector<VkDescriptorSet>>& descriptorSets);
  void allocateDescriptorSetsTextures(VkDescriptorSet& descriptorSet);

  void updateDescriptorSetsCommon(const ModelDesc& modelDesc, std::vector<std::vector<VkDescriptorSet>>& descriptorSets);
  void updateDescriptorSetsTextures(const ModelDesc& modelDesc, VkDescriptorSet& texturesDescriptorSet);
};

} // namespace lve

