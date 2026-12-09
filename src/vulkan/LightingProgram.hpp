#pragma once

#include "VulkanGraphicsPipeline.hpp"
#include "model_desc.hpp"

namespace lve {

class LightingProgram : public VulkanGraphicsPipeline {
public:
  enum Binding {
    Binding_VB,
    Binding_IB,
    Binding_UniformVS,
    Binding_UniformFS,
    Binding_MetaData,
    Binding_NumBindings,
  };

  enum LightingMode : u32 {
    LightingMode_Unlit,
    LightingMode_Normals,
    LightingMode_Ambient,
    LightingMode_Full,
    LightingMode_NumLightingMode,
  };

  static constexpr u32 MAX_TEXTURES = 4096; // NOTE: Choose according to litmits and memory

  static size_t getUniformBuffersSizeVS(size_t numSubmeshes);
  static size_t getUniformBuffersSizeFS();

  static void updateUniformBuffers(
    VkDevice device,
    const mat4& WVP,
    const mat4& world,
    const std::vector<mat4>& submeshTransformations,
    const vec4& ambientLight,
    const vec3& lightDir,
    const vec4& lightColor,
    VulkanBufferAndMemory& ubosVS,
    VulkanBufferAndMemory& ubosFS
  );

  LightingProgram() = default;

  virtual void init(
    VulkanCore& core,
    VkFormat colorFormat,
    VkDescriptorPool descPool,
    VkDescriptorSetLayout textureDescSetLayout,
    VkDescriptorSet textureDescSet,
    VkShaderModule vs,
    VkShaderModule fs,
    LightingMode lightingMode
  );

  virtual void destroy();

  void bind(u32 imageIndex, VkCommandBuffer cmdBuf, VkDescriptorSet& descSet, u32 baseTextureIndex);

  void allocateDescriptorSets(std::vector<VkDescriptorSet>& descriptorSets);

  void updateDescriptorSets(
    const ModelDesc& modelDesc,
    std::vector<VkDescriptorSet>& descriptorSets,
    std::vector<VulkanBufferAndMemory>& ubosVS,
    std::vector<VulkanBufferAndMemory>& ubosFS
  );

protected:
  virtual std::vector<VkDescriptorSetLayout> createDescriptorSetLayouts(VulkanCore& core) override;
  virtual std::vector<VkPushConstantRange> getPushConstantRange() const override;

private:
  struct UniformDataFS {
    vec4 ambientLight; // .rgb = color, .a = intensity
    vec4 lightDir;     // .xyz = direction
    vec4 lightColor;   // .rgb = color, .a = intensity
  };

  struct UniformDataVS {
    mat4 WVP;
    mat4 normalMatrix;
  };

  u32 m_numImages = 0;
  VkDescriptorSet m_textureDescSet = VK_NULL_HANDLE;
  VkDescriptorSetLayout m_textureDescSetLayout = VK_NULL_HANDLE;
};

} // namespace lve

