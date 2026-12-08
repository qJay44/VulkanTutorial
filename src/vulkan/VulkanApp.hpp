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
#include "pipelines/PostprocessComputePipeline.hpp"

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
    std::vector<VulkanBufferAndMemory> m_uniformBuffersVS;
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
  std::vector<VkCommandBuffer> m_transitionCmdBufs;
  std::vector<VkCommandBuffer> m_computeTransitionCmdBufs;
  std::vector<VkCommandBuffer> m_computePostProcessCmdBufs;
  std::vector<VkCommandBuffer> m_fallbackCopyCmdBufs;

  BigTextureArray m_bigTextureArray;
  LightingProgram m_pipelines[LightingProgram::LightingMode_NumLightingMode];

  PostprocessComputePipeline m_postprocessPipeline;
  std::vector<VkDescriptorSet> m_postprocesseDescSets;
  std::vector<PostprocessComputePipeline::OfflineImage> m_offlineImages;

  u32 m_lightingMode = LightingProgram::LightingMode_Full;
  std::vector<ModelConfig> m_modelConfigs;
  std::vector<ModelContext> m_modelContexts;
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;

  ImGuiRenderer m_gui;
  bool m_showGui = false;

  Camera m_camera{};
  bool m_cursorEnabled = false;
  bool m_enablePostprocess = false;

private:
  void createShaders();
  void createModelsConfigs();
  void createDescriptorPool();
  void createBigTextureArray();
  void createOfflineImages();
  void createPipelines();
  void createModelsContexts();
  void createSkybox(const fspath& path);

  // createModelsContexts() chain
  void createUniformBuffers(u32 modelIdx);
  void createDescriptorSets(u32 modelIdx, ModelDesc& md);
  void updateBaseTextureIndices(std::vector<ModelDesc>& modelDescs);

  void allocateDrawCommandBuffers();
  void recordCommandBuffers();
  void recordCommandBuffersInternal(u32 modelIdx, u32 lightingMode, std::vector<VkCommandBuffer>& cmdBufs);
  void initComputePostProcessCommandBuffers();
  void initFallbackCommandBuffers(); // Fallback buffer used ONLY when post-processing is disabled to copy the frame over
  void initTransitionCommandBuffers();
  void initComputeTransitionCommandBuffers();

  void updateCameraInput(float dt);
  void updateUniformBuffers(u32 imageIndex, u32 modelIndex);

  void beginRendering(VkCommandBuffer cmdBuf, VkImageView imageView, VkImageView depthView, bool isFirstCommandBuffer);
  void endRendering(VkCommandBuffer cmdBuf);

  void freeComputePostProcessCommandBuffers();
  void freeFallbackCommandBuffers(); // Fallback buffer used ONLY when post-processing is disabled to copy the frame over
  void freeTransitionCommandBuffers();
  void freeComputeTransitionCommandBuffers();
  void freeDrawCommandBuffers();

  void destroySkybox();
  void destroyModelContexts();
  void destroyPipelines();
  void destroyOfflineImages();
  void destroyBigTextureArray();
  void destroyDescriptorPool();
  void destroyShaders();
};

} // namespace lve

