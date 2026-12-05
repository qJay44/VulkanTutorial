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

  GLFWwindow* m_window = nullptr;
  VulkanCore m_core;
  VulkanQueue* m_pQueue = nullptr;
  VkDevice m_device = nullptr;
  u32 m_numImages = 0;
  VulkanShader m_vs;
  VulkanShader m_fs;
  VulkanSkybox m_skybox;

  struct CommandBufferContext{
    std::vector<VkCommandBuffer> withGui;
    std::vector<VkCommandBuffer> withoutGui;
  };
  std::vector<std::array<CommandBufferContext, LightingProgram::LightingMode_NumLightingMode>> m_cmdBufs;

  BigTextureArray m_bigTextureArray;
  LightingProgram m_pipelines[LightingProgram::LightingMode_NumLightingMode];
  u32 m_lightingMode = LightingProgram::LightingMode_Full;
  std::vector<ModelConfig> m_modelConfigs;
  std::vector<ModelContext> m_modelContexts;
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;

  ImGuiRenderer m_gui;
  bool m_showGui = true;

  Camera m_camera{};
  bool m_cursorEnabled = false;

private:
  void createShaders();
  void createModelsConfigs();
  void createDescriptorPool();
  void createBigTextureArray();
  void createPipeline();
  void createModelsContexts();
  void createSkybox(const fspath& path);

  // createModelsContexts() chain
  void createUniformBuffers(u32 modelIdx);
  void createDescriptorSets(u32 modelIdx, ModelDesc& md);
  void updateBaseTextureIndices(std::vector<ModelDesc>& modelDescs);

  void allocateCommandBuffers();
  void recordCommandBuffersGeneral();
  void recordCommandBuffers(u32 modelIdx, u32 lightingMode, bool withSecondBarrier, std::vector<VkCommandBuffer>& cmdBufs);
  void freeCommandBuffers();

  void updateCameraInput(float dt);
  void updateUniformBuffers(u32 imageIndex, u32 modelIndex);

  void beginRendering(VkCommandBuffer cmdBuf, u32 imageIndex, bool firstCommandBuffer);
  void endRendering(VkCommandBuffer cmdBuf);

  void destroyUniformBuffers(u32 modelIdx);
  void destroyDescriptorSets(u32 modelIdx, ModelDesc& md);

  void destroySkybox();
  void destroyModelContexts();
  void destroyPipeline();
  void destroyBigTextureArray();
  void destroyDescriptorPool();
  void destroyShaders();
};

} // namespace lve

