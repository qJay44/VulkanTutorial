#pragma once

#include "../Camera.hpp"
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
  // VulkanGraphicsPipeline4* m_scenePipeline = nullptr;
  VulkanSkybox m_skybox;
  struct {
    std::vector<VkCommandBuffer> withGui;
    std::vector<VkCommandBuffer> withoutGui;
  } m_cmdBufs;
  VulkanModel m_model{true};
  std::vector<VulkanBufferAndMemory> m_uniformBuffers;

  VkDescriptorPool m_sharedDescPool = VK_NULL_HANDLE;
  TexGenComputePipeline m_texGenComputePipeline;
  std::vector<VkDescriptorSet> m_texGenDescSets;
  std::vector<VulkanBufferAndMemory> m_ubos;
  VkExtent2D m_csOutputSize{1280, 720};
  VulkanTexture* m_csOutput;

  FullscreenQuadPipeline m_fsQuadPipeline;
  std::vector<VkDescriptorSet> m_fsQuadDescSets;

  ImGuiRenderer m_gui;
  bool m_showGui = true;

  Camera m_camera{};
  bool m_cursorEnabled = false;

private:
  void createShaders();
  void createModel();
  void createDescriptorPool();
  void createComputePipeline();
  void createGraphicsPipeline(GLFWwindow* window);
  void createSkybox(const fspath& path);

  void allocateCommandBuffers();
  void recordCommandBuffersGeneral();
  void recordCommandBuffers(bool withSecondBarrier, std::vector<VkCommandBuffer>& cmdBufs);
  void freeCommandBuffers();

  void updateCameraInput(float dt);
  void updateUniformBuffers(u32 imageIndex);

  void beginRendering(VkCommandBuffer cmdBuf, u32 imageIndex);
  void endRendering(VkCommandBuffer cmdBuf);

  void destroySkybox();
  void destroyGraphicsPipeline();
  void destroyComputePipeline();
  void destroyDescriptorPool();
  void destroyModel();
  void destroyShaders();
};

} // namespace lve

