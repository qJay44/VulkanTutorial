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
  createPipeline();
  createModelsContexts();
  createSkybox("res/tex/skyboxes/ect/cedar_bridge_sunset_1_4k.hdr");

  allocateCommandBuffers();
  recordCommandBuffersGeneral();

  m_camera.pos.z = -2.f;
  m_camera.yaw = glm::radians(90.f);

  m_gui.init(&m_core, this);
}

VulkanApp::~VulkanApp() {
  // vkDeviceWaitIdle(m_device);

  freeCommandBuffers();

  destroySkybox();
  destroyModelContexts();
  destroyPipeline();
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
    std::vector<VkCommandBuffer> cmdBufs;
    cmdBufs.reserve(m_modelContexts.size() + m_showGui);

    for (size_t i = 0; i < m_modelContexts.size(); i++)
      updateUniformBuffers(imageIndex, i);

    if (m_showGui) {
      for (size_t i = 0; i < m_modelContexts.size(); i++)
        cmdBufs.push_back(m_cmdBufs[i][m_lightingMode].withGui[imageIndex]);

      m_gui.update();
      cmdBufs.push_back(m_gui.prepareCommandBuffer(imageIndex));
    } else {
      for (size_t i = 0; i < m_modelContexts.size(); i++)
        cmdBufs.push_back(m_cmdBufs[i][m_lightingMode].withoutGui[imageIndex]);
    }

    m_pQueue->submitAsync(cmdBufs.data(), cmdBufs.size(), imageIndex);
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
    {"res/models/BoomBoxWithAxes/glTF/BoomBoxWithAxes.gltf", vec3(2.f, 0.f, 0.f), 50.f},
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

  updateBaseTextureIndices(modelsDescs);
  m_bigTextureArray.createTextureArray(modelsDescs);
}

void VulkanApp::createDescriptorPool() {
  u32 commonCount = m_numImages * m_modelConfigs.size() * LightingProgram::LightingMode_NumLightingMode; // 4 pipelines (lightmodes) per image
  u32 maxSets = commonCount + 1; // +1 global texture array

  u32 textureCount       = commonCount * MAX_TEXTURES;
  u32 uniformBufferCount = commonCount * 2; // UBO: matrices, light
  u32 storageBufferCount = commonCount * 3; // SSBO: vertices, indices, metadatas
  u32 storageImageCount  = commonCount * 0;

  m_descriptorPool = m_core.createDescriptorPool(textureCount, uniformBufferCount, storageBufferCount, storageImageCount, maxSets);
}

void VulkanApp::createBigTextureArray() {
  m_bigTextureArray.init(m_core.getDevice(), m_descriptorPool, MAX_TEXTURES, BIT_TEXTURE_ARRAY_BINDING);
}

void VulkanApp::createPipeline() {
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

void VulkanApp::allocateCommandBuffers() {
  m_cmdBufs.resize(m_modelContexts.size());

  for (u32 i = 0; i < m_modelContexts.size(); i++) {
    for (auto& cmdBuf : m_cmdBufs[i]) {
      cmdBuf.withGui.resize(m_numImages);
      m_core.allocateCommandBuffers(m_numImages, cmdBuf.withGui.data());

      cmdBuf.withoutGui.resize(m_numImages);
      m_core.allocateCommandBuffers(m_numImages, cmdBuf.withoutGui.data());
    }
  }
}

void VulkanApp::recordCommandBuffersGeneral() {
  for (u32 modelIdx = 0; modelIdx < m_modelContexts.size(); modelIdx++) {
    for (u32 lightMode = 0; lightMode < LightingProgram::LightingMode_NumLightingMode; lightMode++) {
      recordCommandBuffers(modelIdx, lightMode, false, m_cmdBufs[modelIdx][lightMode].withGui);
      recordCommandBuffers(modelIdx, lightMode, true, m_cmdBufs[modelIdx][lightMode].withoutGui);
    }
  }
}

void VulkanApp::recordCommandBuffers(u32 modelIdx, u32 lightingMode, bool withSecondBarrier, std::vector<VkCommandBuffer>& cmdBufs) {
  bool firstCommandBuffer = modelIdx == 0;

  for (size_t i = 0; i < cmdBufs.size(); i++) {
    auto& cmdBuf = cmdBufs[i];
    auto& modelContext = m_modelContexts[modelIdx];

    wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

    wrappers::imageMemBarrier(
      cmdBuf,
      m_core.getImage(i),
      m_core.getSwapchainSurfaceFormat().format,
      1,
      1,
      0,
      VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
    );

    beginRendering(cmdBuf, i, firstCommandBuffer);

    m_pipelines[lightingMode].bind(i, cmdBuf, modelContext.m_descSets[i], modelContext.m_baseTextureIndex);
    modelContext.m_model.recordCommandBufferIndirect(cmdBuf);
    m_skybox.recordCommandBuffer(cmdBuf, i);

    endRendering(cmdBuf);

    if (withSecondBarrier) {
      wrappers::imageMemBarrier(
        cmdBuf,
        m_core.getImage(i),
        m_core.getSwapchainSurfaceFormat().format,
        1,
        1,
        0,
        VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
      );
    }

    wrappers::endCommandBuffer(cmdBuf);
  }

  dprint("Recorded command buffers, with second barrier: [{}]", withSecondBarrier ? "Yes" : "No");
}

void VulkanApp::freeCommandBuffers() {
  for (u32 i = 0; i < m_modelContexts.size(); i++) {
    for (auto& cmdBuf : m_cmdBufs[i]) {
      m_core.freeCommandBuffers(static_cast<u32>(cmdBuf.withGui.size()), cmdBuf.withGui.data());
      m_core.freeCommandBuffers(static_cast<u32>(cmdBuf.withoutGui.size()), cmdBuf.withoutGui.data());
    }
  }

  dprint("Freed command buffers");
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

void VulkanApp::beginRendering(VkCommandBuffer cmdBuf, u32 imageIndex, bool firstCommandBuffer) {
  if (firstCommandBuffer) {
    VkClearValue clearColor{
      .color = {{0.01f, 0.01f, 0.01f, 1.f}},
    };

    VkClearValue clearDepth{
      .depthStencil = {.depth = 1.f, .stencil = 0},
    };

    m_core.beginDynamicRendering(cmdBuf, imageIndex, &clearColor, &clearDepth);
  } else {
    m_core.beginDynamicRendering(cmdBuf, imageIndex, nullptr, nullptr);
  }
}

void VulkanApp::endRendering(VkCommandBuffer cmdBuf) {
  m_core.endDynamicRendering(cmdBuf);
}

void VulkanApp::destroySkybox() {
  m_skybox.destroy();
}

void VulkanApp::destroyModelContexts() {
  for (ModelContext& model : m_modelContexts)
    model.destroy(m_device);
  dprint("Destroyed model");
}

void VulkanApp::destroyPipeline() {
  for (LightingProgram& p : m_pipelines)
    p.destroy();

  dprint("Destroyed graphics pipeline");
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

