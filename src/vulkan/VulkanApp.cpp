#include "VulkanApp.hpp"

#include "utils/utils.hpp"

namespace lve {

namespace {

#define MAX_TEXTURES 4096
#define BIT_TEXTURE_ARRAY_BINDING 0

void GLFW_KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
  auto* app = (VulkanApp*)glfwGetWindowUserPointer(window);
  app->keyCallback(window, key, scancode, action, mods);
}

void GLFW_CursorPosCallback(GLFWwindow* window, double x, double y) {
  auto* app = (VulkanApp*)glfwGetWindowUserPointer(window);
  app->mouseMoveCallback({x, y});
}

} // namespace

void VulkanApp::keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
  bool pressed = action == GLFW_PRESS;
  VkExtent2D windowExtent = utils::GetWindowExtent(window);

  switch (key) {
    case GLFW_KEY_ESCAPE:
      if (pressed)
        glfwSetWindowShouldClose(window, GLFW_TRUE);
      break;
    case GLFW_KEY_E:
      if (pressed)
        m_showGui = !m_showGui;
      break;
    case GLFW_KEY_R:
      if (pressed) {
        m_cursorEnabled = !m_cursorEnabled;

        if (!m_cursorEnabled) {
          glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
          glfwSetCursorPos(window, windowExtent.width * 0.5, windowExtent.height * 0.5);
          glfwSetCursor(window, nullptr);
        } else {
          glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
      }
      break;
  }

  (void)scancode;
  (void)mods;
}

VulkanApp::VulkanApp(const char* appName) {
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

  int initWidth = 1600;
  int initHeight = 900;

  if (m_window)
    error("[VulkanApp::init] Window already exists");

  m_window = glfwCreateWindow(initWidth, initHeight, "MyProgram", nullptr, nullptr);
  if (!m_window)
    error("[VulkanApp::init] Didn't create window");

  glfwSetWindowUserPointer(m_window, this);
  glfwSetKeyCallback(m_window, GLFW_KeyCallback);
  glfwSetCursorPosCallback(m_window, GLFW_CursorPosCallback);
  glfwSetInputMode(m_window, GLFW_CURSOR, GLFW_CURSOR_NORMAL + !m_cursorEnabled * 2);

  m_core.init(appName, m_window);
  m_device = m_core.getDevice();
  m_numImages = m_core.getNumImages();
  m_pQueue = m_core.getQueue();

  createShaders();
  createModelsConfigs();
  createDescriptorPool();
  createBigTextureArray();
  createOfflineImages();
  createPipelines();
  createModelsContexts();
  createSkybox("res/tex/skyboxes/ect/cedar_bridge_sunset_1_4k.hdr");

  allocateDrawCommandBuffers();
  recordCommandBuffers();

  m_camera.pos.z = -2.f;
  m_camera.yaw = glm::radians(90.f);

  m_gui.init(&m_core, this);
}

VulkanApp::~VulkanApp() {
  // vkDeviceWaitIdle(m_device);

  freeComputePostProcessCommandBuffers();
  freeFallbackCommandBuffers();
  freeTransitionCommandBuffers();
  freeComputeTransitionCommandBuffers();
  freeDrawCommandBuffers();

  dprint("Freed command buffers");

  destroySkybox();
  destroyModelContexts();
  destroyPipelines();
  destroyOfflineImages();
  destroyBigTextureArray();
  destroyDescriptorPool();
  destroyShaders();

  m_gui.destroy();

  glfwDestroyWindow(m_window);
}

void VulkanApp::mouseMoveCallback(vec2 mousePos) {
  if (m_gui.isMouseControlledByImGui() || m_cursorEnabled)
    return;

  auto extent = utils::GetWindowExtent(m_window);
  m_camera.mouseMoveCallback(mousePos, {extent.width , extent.height});

  glfwSetCursorPos(m_window, extent.width * 0.5, extent.height * 0.5);
}

void VulkanApp::render() {
  VkExtent2D windowExtent = utils::GetWindowExtent(m_window);
  float aspect = (float)windowExtent.width / windowExtent.height;
  m_camera.setPerspectiveProjection(glm::radians(60.f), aspect, 0.1f, 100.f);

  float prevTime = glfwGetTime() + 1e-6f;

  while (!glfwWindowShouldClose(m_window)) {
    glfwPollEvents();

    float currTime = glfwGetTime();
    float dt = currTime - prevTime;
    prevTime = currTime;

    updateCameraInput(dt);
    m_camera.update();

    u32 imageIndex = m_pQueue->acquireNextImage();

    for (size_t i = 0; i < m_modelContexts.size(); i++)
      updateUniformBuffers(imageIndex, i);

    std::vector<VkCommandBuffer> submissionCmdBufs;
    submissionCmdBufs.reserve(m_modelContexts.size() + 1); // +1 is either post-process or fallback blit

    // 1. Geomtry pass
    for (size_t i = 0; i < m_modelContexts.size(); i++)
      submissionCmdBufs.push_back(m_cmdBufs[i][m_lightingMode].baseMeshDraw[imageIndex]);

    // 2. Resolve post-processing and presentation chains
    if (m_enablePostprocess) {
      submissionCmdBufs.push_back(m_computePostProcessCmdBufs[imageIndex]);

      if (m_showGui) {
        m_gui.update();
        // Since compute left the swapchain in GENERAL, tell ImGui to transition from GENERAL to COLOR_ATTACHMENT_OPTIMAL
        submissionCmdBufs.push_back(m_gui.prepareCommandBuffer(imageIndex));
      } else {
        // Submit your specialized compute presentation barrier
        // This links COMPUTE_SHADER_BIT directly to the presentation engine
        submissionCmdBufs.push_back(m_computeTransitionCmdBufs[imageIndex]);
      }
    } else {
      submissionCmdBufs.push_back(m_fallbackCopyCmdBufs[imageIndex]);

      if (m_showGui) {
        m_gui.update();
        submissionCmdBufs.push_back(m_gui.prepareCommandBuffer(imageIndex));
      } else {
        submissionCmdBufs.push_back(m_transitionCmdBufs[imageIndex]);
      }
    }

    m_pQueue->submitAsync(submissionCmdBufs.data(), submissionCmdBufs.size(), imageIndex);
    m_pQueue->present(imageIndex);
  }
}

void VulkanApp::ModelContext::destroy(VkDevice device) {
  for (VulkanBufferAndMemory& ubo : m_uniformBuffersVS) ubo.destroy(device);
  for (VulkanBufferAndMemory& ubo : m_uniformBuffersFS) ubo.destroy(device);
  m_model.destroy();
}

void VulkanApp::createShaders() {
  m_vs.createShaderModuleFromText(m_device, "src/shaders/test.vert");
  m_fs.createShaderModuleFromText(m_device, "src/shaders/test.frag");
}

void VulkanApp::createModelsConfigs() {
  m_modelConfigs = {
    {"res/models/dragon/scene.gltf", vec3(0.f), 0.01f},
    {"res/models/Sponza/glTF/Sponza.gltf", vec3(0.f, 0.f, 0.f), 5.f},
    // {"res/models/Duck/glTF/Duck.gltf", vec3(0.f), 1.f},
    // {"res/models/BoomBoxWithAxes/glTF/BoomBoxWithAxes.gltf", vec3(2.f, 0.f, 0.f), 50.f},
  };
}

void VulkanApp::createModelsContexts() {
  m_modelContexts.resize(m_modelConfigs.size());
  std::vector<ModelDesc> modelsDescs(m_modelConfigs.size());

  for (size_t i = 0; i < m_modelConfigs.size(); i++) {
    ModelContext& modelContext = m_modelContexts[i];
    modelContext.m_model.init(&m_core, true);
    modelContext.m_model.loadAssimp(m_modelConfigs[i].path);

    createUniformBuffers(i);
    createDescriptorSets(i, modelsDescs[i]);
  }

  m_postprocessPipeline.allocateDescriptorSets(m_numImages, m_postprocesseDescSets);
  m_postprocessPipeline.updateDescriptorSets(m_postprocesseDescSets, m_core.getImageViews(), m_offlineImages);

  updateBaseTextureIndices(modelsDescs);
  m_bigTextureArray.createTextureArray(modelsDescs);
}

void VulkanApp::createDescriptorPool() {
  u32 commonCount = m_numImages * m_modelConfigs.size() * LightingProgram::LightingMode_NumLightingMode; // 4 pipelines (lightmodes) per image
  u32 maxSets = commonCount + 1; // +1 global texture array

  u32 textureCount       = commonCount * MAX_TEXTURES;
  u32 uniformBufferCount = commonCount * 2; // UBO: matrices, light
  u32 storageBufferCount = commonCount * 3; // SSBO: vertices, indices, metadatas
  u32 storageImageCount  = m_numImages * 2; // output and input images for the CS

  m_descriptorPool = m_core.createDescriptorPool(textureCount, uniformBufferCount, storageBufferCount, storageImageCount, maxSets);
}

void VulkanApp::createBigTextureArray() {
  m_bigTextureArray.init(m_core.getDevice(), m_descriptorPool, MAX_TEXTURES, BIT_TEXTURE_ARRAY_BINDING);
}

void VulkanApp::createOfflineImages() {
  m_offlineImages.resize(m_numImages);
  VkExtent2D swapchainExtent = m_core.getSwapchainExtent();

  for (u32 i = 0; i < m_offlineImages.size(); i++) {
    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                              VK_IMAGE_USAGE_SAMPLED_BIT |
                              VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                              VK_IMAGE_USAGE_STORAGE_BIT;

    m_offlineImages[i].m_color = new VulkanTexture(&m_core, "Offline Texture " + std::to_string(i));
    m_offlineImages[i].m_depth = new VulkanTexture(&m_core, "Offline Texture " + std::to_string(i));

    m_core.createTexture2D(m_offlineImages[i].m_color, swapchainExtent, usage, m_core.getSwapchainSurfaceFormat().format);
    usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    m_core.createTexture2D(m_offlineImages[i].m_depth, swapchainExtent, usage, m_core.getDepthFormat());
  }
}

void VulkanApp::createPipelines() {
  for (u32 i = 0; i < LightingProgram::LightingMode_NumLightingMode; i++) {
    m_pipelines[i].init(
      m_core,
      m_descriptorPool,
      m_bigTextureArray.getDescriptorSetLayout(),
      m_bigTextureArray.getDescriptorSets(),
      m_vs.shaderModule,
      m_fs.shaderModule,
      (LightingProgram::LightingMode)i
    );
  }

  m_postprocessPipeline.init(m_core, m_descriptorPool, "src/shaders/compute/postprocess.comp");
}

void VulkanApp::createSkybox(const fspath &path) {
  m_skybox.init(&m_core, path);
}

void VulkanApp::createUniformBuffers(u32 modelIdx) {
  size_t uniformBufferSizeVS = LightingProgram::getUniformBuffersSizeVS(m_modelContexts[modelIdx].m_model.getNumMeshes());
  size_t uniformBufferSizeFS = LightingProgram::getUniformBuffersSizeFS();
  m_core.createUniformBuffers(m_modelContexts[modelIdx].m_uniformBuffersVS, uniformBufferSizeVS);
  m_core.createUniformBuffers(m_modelContexts[modelIdx].m_uniformBuffersFS, uniformBufferSizeFS);
}

void VulkanApp::createDescriptorSets(u32 modelIdx, ModelDesc& md) {
  ModelContext& modelContext = m_modelContexts[modelIdx];
  modelContext.m_model.updateModelDesc(md);

  m_pipelines[0].allocateDescriptorSets(modelContext.m_descSets);
  m_pipelines[0].updateDescriptorSets(md, modelContext.m_descSets, modelContext.m_uniformBuffersVS, modelContext.m_uniformBuffersFS);
}

void VulkanApp::updateBaseTextureIndices(std::vector<ModelDesc>& modelDescs) {
  u32 totalTextureCount = 0;

  for (size_t i = 0; i < m_modelContexts.size(); i++) {
    m_modelContexts[i].m_baseTextureIndex = totalTextureCount;
    totalTextureCount += modelDescs[i].m_materials.size();
  }
}

void VulkanApp::allocateDrawCommandBuffers() {
  m_cmdBufs.resize(m_modelContexts.size());

  for (u32 i = 0; i < m_modelContexts.size(); i++) {
    m_cmdBufs[i].resize(LightingProgram::LightingMode_NumLightingMode);

    for (auto& lightingCmdBuf : m_cmdBufs[i]) {
      lightingCmdBuf.baseMeshDraw.resize(m_numImages);
      m_core.allocateCommandBuffers(m_numImages, lightingCmdBuf.baseMeshDraw.data());
    }
  }
}

void VulkanApp::recordCommandBuffers() {
  // 1. Bake the baseline mesh draw calls (No conditional post-process paths inside here anymore)
  for (u32 modelIdx = 0; modelIdx < m_modelContexts.size(); modelIdx++)
    for (u32 lightMode = 0; lightMode < LightingProgram::LightingMode_NumLightingMode; lightMode++)
      recordCommandBuffersInternal(modelIdx, lightMode, m_cmdBufs[modelIdx][lightMode].baseMeshDraw);

  // 2. Bake your standalone post-process pipeline dispatches
  initComputePostProcessCommandBuffers();

  // 3. Bake your standalone fallback image-copy transfers
  initFallbackCommandBuffers();

  // 4. Bake your standalone layout transition handoffs
  initTransitionCommandBuffers();
  initComputeTransitionCommandBuffers();
}

void VulkanApp::recordCommandBuffersInternal(u32 modelIdx, u32 lightingMode, std::vector<VkCommandBuffer>& cmdBufs) {
  bool isFirstModel = modelIdx == 0;

  VkFormat swapchainFormat = m_core.getSwapchainSurfaceFormat().format;
  VkFormat depthFormat = m_core.getDepthFormat();
  VkExtent2D swapchainExtent = m_core.getSwapchainExtent();
  VkImageLayout srcColorLayout = isFirstModel ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  VkImageLayout srcDepthLayout = isFirstModel ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

  VkViewport viewport{
    .x = 0.f,
    .y = static_cast<float>(swapchainExtent.height),
    .width = static_cast<float>(swapchainExtent.width),
    .height = -static_cast<float>(swapchainExtent.height),
    .minDepth = 0.f,
    .maxDepth = 1.f,
  };

  VkRect2D scissor{
    .offset = {0, 0},
    .extent = swapchainExtent,
  };

  for (size_t i = 0; i < cmdBufs.size(); i++) {
    auto& cmdBuf = cmdBufs[i];
    auto& modelContext = m_modelContexts[modelIdx];

    wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

    wrappers::imageMemBarrier2(
      cmdBuf,
      m_offlineImages[i].m_color->m_image,
      swapchainFormat,
      1,
      1,
      0,
      srcColorLayout,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
    );

    wrappers::imageMemBarrier2(
      cmdBuf,
      m_offlineImages[i].m_depth->m_image,
      depthFormat,
      1,
      1,
      0,
      srcDepthLayout,
      VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
    );

    // std::println("BeginRendering: cmdBuf={}, colorAttachmentImage={}\n", (void*)cmdBuf, (void*)m_offlineImages[i].m_color->m_image);
    beginRendering(cmdBuf, m_offlineImages[i].m_color->m_imageView, m_offlineImages[i].m_depth->m_imageView, isFirstModel);

    vkCmdSetViewport(cmdBuf, 0, 1, &viewport);
    vkCmdSetScissor(cmdBuf, 0, 1, &scissor);

    m_pipelines[lightingMode].bind(i, cmdBuf, modelContext.m_descSets[i], modelContext.m_baseTextureIndex);
    modelContext.m_model.recordCommandBufferIndirect(cmdBuf);
    m_skybox.recordCommandBuffer(cmdBuf, i);

    endRendering(cmdBuf);

    wrappers::endCommandBuffer(cmdBuf);
  }

  dprint("Recorded command buffers, modelIdx: [{}], lightingMode: [{}]", modelIdx, lightingMode);
}

void VulkanApp::initComputePostProcessCommandBuffers() {
  m_computePostProcessCmdBufs.resize(m_numImages);
  m_core.allocateCommandBuffers(m_numImages, m_computePostProcessCmdBufs.data());

  for (u32 i = 0; i < m_numImages; i++) {
    VkCommandBuffer cmdBuf = m_computePostProcessCmdBufs[i];
    VkImage swapchainImage = m_core.getImage(i);
    VkImage offlineImage = m_offlineImages[i].m_color->m_image;
    VkFormat format = m_core.getSwapchainSurfaceFormat().format;

    wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

    wrappers::imageMemBarrier2(
      cmdBuf,
      offlineImage,
      format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_GENERAL
    );

    // Transition swapchain to GENERAL for compute writes
    wrappers::imageMemBarrier2(
      cmdBuf,
      swapchainImage,
      format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_GENERAL
    );

    VkExtent2D swapchainExtent = m_core.getSwapchainExtent();
    u32 groupCountX = (swapchainExtent.width + 15) / 16;
    u32 groupCountY = (swapchainExtent.height + 15) / 16;

    m_postprocessPipeline.recordCommandBuffer(m_postprocesseDescSets[i], cmdBuf, groupCountX, groupCountY, 1);

    // Transition swapchain back to color attachment for ImGui
    wrappers::imageMemBarrier2(
      cmdBuf,
      swapchainImage,
      format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_GENERAL,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
    );

    wrappers::endCommandBuffer(cmdBuf, "Failed to record compute post-process command buffer");
  }
}

void VulkanApp::initFallbackCommandBuffers() {
  m_fallbackCopyCmdBufs.resize(m_numImages);
  m_core.allocateCommandBuffers(m_numImages, m_fallbackCopyCmdBufs.data());

  VkExtent2D swapchainExtent = m_core.getSwapchainExtent();

  for (u32 i = 0; i < m_numImages; i++) {
    VkCommandBuffer cmdBuf = m_fallbackCopyCmdBufs[i];
    VkImage swapchainImage = m_core.getImage(i);
    VkImage offlineImage = m_offlineImages[i].m_color->m_image;
    VkFormat format = m_core.getSwapchainSurfaceFormat().format;

    wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

    // 1. Transition Offline to Source, Swapchain to Destination
    wrappers::imageMemBarrier2(
      cmdBuf,
      offlineImage,
      format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
    );

    wrappers::imageMemBarrier2(
      cmdBuf,
      swapchainImage,
      format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
    );

    // NOTE: ???
    // 2. Use BLIT instead of COPY to automatically scale 1440 down to 1415 gracefully
    VkImageBlit blitRegion{};
    blitRegion.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
    blitRegion.srcOffsets[0] = {0, 0, 0};
    blitRegion.srcOffsets[1] = {
      static_cast<s32>(swapchainExtent.width),
      static_cast<s32>(swapchainExtent.height),
      1
    };

    blitRegion.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
    blitRegion.dstOffsets[0] = {0, 0, 0};
    blitRegion.dstOffsets[1] = {
      static_cast<s32>(swapchainExtent.width),
      static_cast<s32>(swapchainExtent.height),
      1
    };

    vkCmdBlitImage(cmdBuf,
      offlineImage  , VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
      swapchainImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      1, &blitRegion, VK_FILTER_LINEAR);

    // 3. Transition Swapchain back to COLOR_ATTACHMENT_OPTIMAL for ImGui
    wrappers::imageMemBarrier2(
      cmdBuf,
      swapchainImage,
      format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
    );

    wrappers::endCommandBuffer(cmdBuf);
  }
}

void VulkanApp::initTransitionCommandBuffers() {
  m_transitionCmdBufs.resize(m_numImages);
  m_core.allocateCommandBuffers(m_numImages, m_transitionCmdBufs.data());

  for (u32 i = 0; i < m_numImages; i++) {
    VkCommandBuffer cmdBuf = m_transitionCmdBufs[i];
    VkImage currImage = m_core.getImage(i);
    VkFormat format = m_core.getSwapchainSurfaceFormat().format;

    wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

    // NOTE: ???
    // Accept GENERAL as the incoming layout, mapping it smoothly to PRESENT_SRC_KHR
    wrappers::imageMemBarrier2(
      cmdBuf,
      currImage,
      format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
    );

    wrappers::endCommandBuffer(cmdBuf, "Failed to record transition command buffer");
  }
}

void VulkanApp::initComputeTransitionCommandBuffers() {
  m_computeTransitionCmdBufs.resize(m_numImages);
  m_core.allocateCommandBuffers(m_numImages, m_computeTransitionCmdBufs.data());

  for (u32 i = 0; i < m_numImages; i++) {
    VkCommandBuffer cmdBuf = m_computeTransitionCmdBufs[i];
    VkImage currImage = m_core.getImage(i);
    VkFormat format = m_core.getSwapchainSurfaceFormat().format;

    wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

    // NOTE: ???
    // Transition directly from GENERAL (Compute Output) back into presentation source
    wrappers::imageMemBarrier2(
      cmdBuf,
      currImage,
      format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
    );

    wrappers::endCommandBuffer(cmdBuf, "Failed to record compute transition command buffer");
  }
}

void VulkanApp::updateCameraInput(float dt) {
  vec3 forward = m_camera.orientation;
  vec3 up = m_camera.up;
  vec3 right = glm::normalize(glm::cross(up, forward));

  vec3 totalMove{};
  float mult = 1.f;

  if (glfwGetKey(m_window, GLFW_KEY_W) == GLFW_PRESS) totalMove += forward;
  if (glfwGetKey(m_window, GLFW_KEY_A) == GLFW_PRESS) totalMove += -right;
  if (glfwGetKey(m_window, GLFW_KEY_S) == GLFW_PRESS) totalMove += -forward;
  if (glfwGetKey(m_window, GLFW_KEY_D) == GLFW_PRESS) totalMove += right;
  if (glfwGetKey(m_window, GLFW_KEY_SPACE)        == GLFW_PRESS) totalMove += up;
  if (glfwGetKey(m_window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) totalMove += -up;
  if (glfwGetKey(m_window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) mult = m_camera.speedMult;

  m_camera.pos += totalMove * m_camera.speed * mult * dt;
}

void VulkanApp::updateUniformBuffers(u32 imageIndex, u32 modelIndex) {
  mat4 translate = glm::translate(mat4(1.f), m_modelConfigs[modelIndex].pos);
  mat4 rotate = {1.f};
  mat4 scale = glm::scale(mat4(1.f), vec3(m_modelConfigs[modelIndex].scale));
  mat4 world{1.f};
  world = translate * rotate * scale;

  mat4 vp = m_camera.proj * m_camera.view;
  mat4 vp_NoTranslate = m_camera.proj * mat4(mat3(m_camera.view));
  mat4 wvp = vp * world;

  vec4 lightColor{1.f};
  vec4 ambientLight{0.1f};
  float lightYaw = glm::radians(-45.f);
  float lightPitch = glm::radians(15.f);
  vec3 lightDir = normalize(vec3{
      cos(lightYaw) * cos(lightPitch),
      sin(lightPitch),
      sin(lightYaw) * cos(lightPitch)
    });

  m_skybox.update(imageIndex, vp_NoTranslate);

  // Pipeline independent update, maybe make a static method
  m_pipelines[0].updateUniformBuffers(
    imageIndex,
    wvp,
    world,
    m_modelContexts[modelIndex].m_model.getTransformations(),
    ambientLight,
    lightDir,
    lightColor,
    m_modelContexts[modelIndex].m_uniformBuffersVS,
    m_modelContexts[modelIndex].m_uniformBuffersFS
  );
}

void VulkanApp::beginRendering(
  VkCommandBuffer cmdBuf,
  VkImageView imageView,
  VkImageView depthView,
  bool isFirstCommandBuffer
) {
  if (isFirstCommandBuffer) {
    VkClearValue clearColor{
      .color = {{0.01f, 0.01f, 0.01f, 1.f}},
    };

    VkClearValue clearDepth{
      .depthStencil = {.depth = 1.f, .stencil = 0},
    };

    m_core.beginDynamicRendering(cmdBuf, imageView, depthView, &clearColor, &clearDepth);
  } else {
    m_core.beginDynamicRendering(cmdBuf, imageView, depthView, nullptr, nullptr);
  }
}

void VulkanApp::endRendering(VkCommandBuffer cmdBuf) {
  m_core.endDynamicRendering(cmdBuf);
}

void VulkanApp::freeComputePostProcessCommandBuffers() {
  m_core.freeCommandBuffers(m_computePostProcessCmdBufs.size(), m_computePostProcessCmdBufs.data());
}

void VulkanApp::freeFallbackCommandBuffers() {
  m_core.freeCommandBuffers(m_fallbackCopyCmdBufs.size(), m_fallbackCopyCmdBufs.data());
}

void VulkanApp::freeTransitionCommandBuffers() {
  m_core.freeCommandBuffers(m_transitionCmdBufs.size(), m_transitionCmdBufs.data());
}

void VulkanApp::freeComputeTransitionCommandBuffers() {
  m_core.freeCommandBuffers(m_computeTransitionCmdBufs.size(), m_computeTransitionCmdBufs.data());
}

void VulkanApp::freeDrawCommandBuffers() {
  for (u32 i = 0; i < m_modelContexts.size(); i++)
    for (auto& cmdBuf : m_cmdBufs[i])
      m_core.freeCommandBuffers(cmdBuf.baseMeshDraw.size(), cmdBuf.baseMeshDraw.data());
}

void VulkanApp::destroySkybox() {
  m_skybox.destroy();
}

void VulkanApp::destroyModelContexts() {
  for (ModelContext& model : m_modelContexts)
    model.destroy(m_device);
  dprint("Destroyed model");
}

void VulkanApp::destroyPipelines() {
  for (LightingProgram& p : m_pipelines)
    p.destroy();

  m_postprocessPipeline.destroy();

  dprint("Destroyed graphics pipelines");
}

void VulkanApp::destroyOfflineImages() {
  for (auto& img : m_offlineImages) {
    img.m_color->destroy();
    img.m_depth->destroy();
    delete img.m_color;
    delete img.m_depth;
  }

  dprint("Destroyed offline images");
}

void VulkanApp::destroyBigTextureArray() {
  m_bigTextureArray.destroy();
}

void VulkanApp::destroyDescriptorPool() {
  vkDestroyDescriptorPool(m_device, m_descriptorPool, nullptr);
  dprint("Destroyed shared descriptor pool");
}

void VulkanApp::destroyShaders() {
  m_vs.destroy(m_device);
  m_fs.destroy(m_device);
  dprint("Destroyed shaders");
}

} // namespace lve

