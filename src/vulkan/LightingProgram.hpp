#pragma once

#include "VulkanGraphicsPipeline.hpp"
#include "model_desc.hpp"

namespace lve {

class LightingProgram : public VulkanGraphicsPipeline {
public:
  enum Binding {
    Binding_VB,
    Binding_IB,
    Binding_Texture2D,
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

  struct UniformDataFS {
    vec4 ambientLight; // .rgb = color, .a = intensity
    vec4 lightDir;     // .xyz = direction
    vec4 lightColor;   // .rgb = color, .a = intensity
  };

  struct UniformDataVS {
    mat4 WVP;
    mat4 normalMatrix;
  };

  static constexpr u32 MAX_TEXTURES = 4096; // NOTE: Choose according to litmits and memory

  LightingProgram() = default;

  virtual void init(
    VulkanCore& core,
    VkDescriptorPool descPool,
    VkShaderModule vs,
    VkShaderModule fs,
    LightingMode lightingMode
  );

  virtual void destroy();

  void bind(u32 imageIndex, VkCommandBuffer cmdBuf);

  void updateDescriptorSets(
    const ModelDesc& modelDesc,
    std::vector<VulkanBufferAndMemory>& ubosVS,
    std::vector<VulkanBufferAndMemory>& ubosFS
  );

  void updateUniformBuffers(
    u32 imageIndex,
    const mat4& WVP,
    const mat4& world,
    const std::vector<mat4>& submeshTransformations,
    const vec4& ambientLight,
    const vec3& lightDir,
    const vec4& lightColor,
    std::vector<VulkanBufferAndMemory>& ubosVS,
    std::vector<VulkanBufferAndMemory>& ubosFS
  );

protected:
  VkDescriptorSetLayout createDescriptorSetLayout(VulkanCore& core); // override?

  std::vector<VkDescriptorSet> m_descSets;
};

} // namespace lve

