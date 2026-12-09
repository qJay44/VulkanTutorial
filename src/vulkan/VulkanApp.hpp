#pragma once

#include "../Camera.hpp"
#include "BigTextureArray.hpp"
#include "LightingProgram.hpp"
#include "VulkanCore.hpp"
#include "VulkanModel.hpp"
#include "VulkanQueue.hpp"
#include "VulkanShader.hpp"
#include "VulkanSkybox.hpp"
#include "gui/ImGuiRenderer.hpp"
#include "pipelines/ToneMappingPipeline.hpp"

namespace lve {

class VulkanApp {
public:
  VulkanApp(const char* appName);
  ~VulkanApp();

  void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
  void mouseMoveCallback(vec2 mousePos);

  void render();

private:
  friend class ImGuiRenderer;

  struct ModelConfig {
    fspath path;
    vec3 pos{};
    float scale = 1.f;
  };

  struct ModelContext {
    VulkanModel m_model;
    std::vector<VkDescriptorSet> m_descSets;
    std::vector<VulkanBufferAndMemory> m_uniformBuffersVS; // NOTE: Actually is SSBO now
    std::vector<VulkanBufferAndMemory> m_uniformBuffersFS;
    u32 m_baseTextureIndex = 0;

    void destroy(VkDevice device);
  };

  struct MeshCommandBuffers{
    std::vector<VkCommandBuffer> baseMeshDraw; // Size: m_numImages
  };

  GLFWwindow* m_window = nullptr;
  VulkanCore m_core;
  VulkanQueue* m_pQueue = nullptr;
  VkDevice m_device = nullptr;
  u32 m_numImages = 0;
  VulkanShader m_vs;
  VulkanShader m_fs;
  VulkanSkybox m_skybox;

  std::vector<std::vector<MeshCommandBuffers>> m_cmdBufs; // outer dim: meshes, inner dim: lighting modes
  std::vector<VkCommandBuffer> m_swapchainColorToPresentCmdBufs;
  std::vector<VkCommandBuffer> m_toneMappingCmdBufs;
  std::vector<VkCommandBuffer> m_fallbackCopyCmdBufs;

  BigTextureArray m_bigTextureArray;
  LightingProgram m_pipelines[LightingProgram::LightingMode_NumLightingMode];

  ToneMappingPipeline m_toneMappingPipeline;
  std::vector<VkDescriptorSet> m_toneMappingDescSets;
  std::vector<OffscreenImage> m_offscreenImages;

  u32 m_lightingMode = LightingProgram::LightingMode_Full;
  std::vector<ModelConfig> m_modelConfigs;
  std::vector<ModelContext> m_modelContexts;
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;

  ImGuiRenderer m_gui;
  bool m_showGui = false;

  Camera m_camera{};
  bool m_cursorEnabled = false;
  bool m_enableToneMapping = false;

private:
  void createShaders();
  void createModelsConfigs();
  void createDescriptorPool();
  void createBigTextureArray();
  void createOffscreenImages();
  void createPipelines();
  void createModelsContexts();
  void createSkybox(const fspath& path);

  // [createModelsContexts] chain
  void createUniformBuffers(u32 modelIdx);
  void createDescriptorSets(u32 modelIdx, ModelDesc& md);
  void updateBaseTextureIndices(std::vector<ModelDesc>& modelDescs);

  void allocateCommandBuffers();
  void recordCommandBuffers();
  void recordRenderingCommandBuffers(u32 modelIdx, u32 lightingMode, std::vector<VkCommandBuffer>& cmdBufs);
  void recordToneMappingCommandBuffers();
  void recordFallbackCopyCommandBuffers();
  void recordSwapchainColorToPresentCommandBuffers();

  void updateCameraInput(float dt);
  void updateUniformBuffers(u32 imageIndex, u32 modelIndex);

  void beginRendering(VkCommandBuffer cmdBuf, VkImageView imageView, VkImageView depthView, bool isFirstCommandBuffer);
  void endRendering(VkCommandBuffer cmdBuf);

  void freeCommandBuffers();

  void destroySkybox();
  void destroyModelContexts();
  void destroyPipelines();
  void destroyOffscreenImages();
  void destroyBigTextureArray();
  void destroyDescriptorPool();
  void destroyShaders();
};

} // namespace lve

