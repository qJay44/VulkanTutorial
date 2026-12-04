#pragma once

#include "../Camera.hpp"
#include "LightingProgram.hpp"
#include "VulkanCore.hpp"
#include "VulkanModel.hpp"
#include "VulkanQueue.hpp"
#include "VulkanShader.hpp"
#include "VulkanSkybox.hpp"
#include "gui/ImGuiRenderer.hpp"
#include "pipelines/TexGenComputePipeline.hpp"
#include "pipelines/FullscreenQuadPipeline.hpp"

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

  struct UniformData {
    float time;
  };

  GLFWwindow* m_window = nullptr;
  VulkanCore m_core;
  VulkanQueue* m_pQueue = nullptr;
  VkDevice m_device = nullptr;
  u32 m_numImages = 0;
  VulkanShader m_vs;
  VulkanShader m_fs;
  VulkanSkybox m_skybox;

  struct {
    std::vector<VkCommandBuffer> withGui;
    std::vector<VkCommandBuffer> withoutGui;
  } m_cmdBufs[LightingProgram::LightingMode_NumLightingMode];

  LightingProgram m_pipelines[LightingProgram::LightingMode_NumLightingMode];
  u32 m_lightingMode = LightingProgram::LightingMode_Full;
  VulkanModel m_model{true};
  VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
  std::vector<VulkanBufferAndMemory> m_uniformBuffersVS;
  std::vector<VulkanBufferAndMemory> m_uniformBuffersFS;

  ImGuiRenderer m_gui;
  bool m_showGui = true;

  Camera m_camera{};
  bool m_cursorEnabled = false;

private:
  void createShaders();
  void createModel();
  void createDescriptorPool();
  void createPipeline();
  void createSkybox(const fspath& path);

  void allocateCommandBuffers();
  void recordCommandBuffersGeneral();
  void recordCommandBuffers(u32 lightingMode, bool withSecondBarrier, std::vector<VkCommandBuffer>& cmdBufs);
  void freeCommandBuffers();

  void updateCameraInput(float dt);
  void updateUniformBuffers(u32 imageIndex);

  void beginRendering(VkCommandBuffer cmdBuf, u32 imageIndex);
  void endRendering(VkCommandBuffer cmdBuf);

  void destroySkybox();
  void destroyPipeline();
  void destroyDescriptorPool();
  void destroyModel();
  void destroyShaders();
};

} // namespace lve

