#include "VulkanApp.hpp"

#include "utils/utils.hpp"

namespace lve {

namespace {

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
  createDescriptorPool();
  createModel();
  createPipeline();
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
  destroyPipeline();
  destroyDescriptorPool();
  destroyModel();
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

    updateUniformBuffers(imageIndex);

    if (m_showGui) {
      m_gui.update();
      auto guiCmdBuf = m_gui.prepareCommandBuffer(imageIndex);
      VkCommandBuffer cmdBufs[] = {m_cmdBufs[m_lightingMode].withGui[imageIndex], guiCmdBuf};

      m_pQueue->submitAsync(&cmdBufs[0], 2, imageIndex);
    } else {
      m_pQueue->submitAsync(m_cmdBufs[m_lightingMode].withoutGui[imageIndex], imageIndex);
    }

    m_pQueue->present(imageIndex);
  }
}

void VulkanApp::createShaders() {
  m_vs.createShaderModuleFromText(m_device, "src/shaders/test.vert");
  m_fs.createShaderModuleFromText(m_device, "src/shaders/test.frag");
}

void VulkanApp::createModel() {
  m_model.init(&m_core);
  m_model.loadAssimp("res/models/dragon/scene.gltf");
}

void VulkanApp::createDescriptorPool() {
  u32 maxSets = m_numImages * LightingProgram::LightingMode_NumLightingMode; // 4 pipelines (lightmodes) per image

  u32 textureCount       = maxSets * LightingProgram::MAX_TEXTURES;
  u32 uniformBufferCount = maxSets * 2; // UBO: matrices, light
  u32 storageBufferCount = maxSets * 3; // SSBO: vertices, indices, metadatas
  u32 storageImageCount  = maxSets * 0;

  m_descriptorPool = m_core.createDescriptorPool(textureCount, uniformBufferCount, storageBufferCount, storageImageCount, maxSets);
}

void VulkanApp::createPipeline() {
  u32 maxUniformBufferSize = m_core.getMaximumUniformBufferSize();
  [[maybe_unused]] u32 maxNumMeshes = maxUniformBufferSize / sizeof(LightingProgram::UniformDataVS);
  assert(m_model.getNumMeshes() <= maxNumMeshes);

  size_t uniformBufferSizeVS = m_model.getNumMeshes() * sizeof(LightingProgram::UniformDataVS);
  size_t uniformBufferSizeFS = sizeof(LightingProgram::UniformDataFS);
  m_core.createUniformBuffers(m_uniformBuffersVS, uniformBufferSizeVS);
  m_core.createUniformBuffers(m_uniformBuffersFS, uniformBufferSizeFS);

  ModelDesc md;
  m_model.updateModelDesc(md);

  for (u32 i = 0; i < LightingProgram::LightingMode_NumLightingMode; i++) {
    m_pipelines[i].init(m_core, m_descriptorPool, m_vs.shaderModule, m_fs.shaderModule, (LightingProgram::LightingMode)i);
    m_pipelines[i].updateDescriptorSets(md, m_uniformBuffersVS, m_uniformBuffersFS);
  }
}

void VulkanApp::createSkybox(const fspath &path) {
  m_skybox.init(&m_core, path);
}

void VulkanApp::allocateCommandBuffers() {
  for (auto& cmdBuf : m_cmdBufs) {
    cmdBuf.withGui.resize(m_numImages);
    m_core.allocateCommandBuffers(m_numImages, cmdBuf.withGui.data());

    cmdBuf.withoutGui.resize(m_numImages);
    m_core.allocateCommandBuffers(m_numImages, cmdBuf.withoutGui.data());
  }
}

void VulkanApp::recordCommandBuffersGeneral() {
  for (u32 i = 0; i < LightingProgram::LightingMode_NumLightingMode; i++) {
    recordCommandBuffers(i, false, m_cmdBufs[i].withGui);
    recordCommandBuffers(i, true, m_cmdBufs[i].withoutGui);
  }
}

void VulkanApp::recordCommandBuffers(u32 lightingMode, bool withSecondBarrier, std::vector<VkCommandBuffer>& cmdBufs) {
  for (size_t i = 0; i < cmdBufs.size(); i++) {
    auto& cmdBuf = cmdBufs[i];

    wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

    wrappers::imageMemBarrier(
      cmdBuf,
      m_core.getImage(i),
      m_core.getSwapchainSurfaceFormat().format,
      1,
      VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
    );

    beginRendering(cmdBuf, i);

    m_pipelines[lightingMode].bind(i, cmdBuf);
    m_model.recordCommandBufferIndirect(cmdBuf);
    m_skybox.recordCommandBuffer(cmdBuf, i);

    endRendering(cmdBuf);

    if (withSecondBarrier) {
      wrappers::imageMemBarrier(
        cmdBuf,
        m_core.getImage(i),
        m_core.getSwapchainSurfaceFormat().format,
        1,
        VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
      );
    }

    wrappers::endCommandBuffer(cmdBuf);
  }

  dprint("Recorded command buffers, with second barrier: [{}]", withSecondBarrier ? "Yes" : "No");
}

void VulkanApp::freeCommandBuffers() {
  for (auto& cmdBuf : m_cmdBufs) {
    m_core.freeCommandBuffers(static_cast<u32>(cmdBuf.withGui.size()), cmdBuf.withGui.data());
    m_core.freeCommandBuffers(static_cast<u32>(cmdBuf.withoutGui.size()), cmdBuf.withoutGui.data());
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

void VulkanApp::updateUniformBuffers(u32 imageIndex) {
  static float foo = 0.f;

  mat4 translate{1.f};
  mat4 rotate = glm::rotate(mat4(1.f), glm::radians(foo), glm::normalize(vec3(0.f, 1.f, 0.f)));
  mat4 scale  = glm::scale(mat4(1.f), vec3(0.01f));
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

  m_model.update(imageIndex, wvp);
  m_skybox.update(imageIndex, vp_NoTranslate);

  // Pipeline independent update, maybe make a static method
  m_pipelines[0].updateUniformBuffers(
    imageIndex,
    wvp,
    world,
    m_model.getTransformations(),
    ambientLight,
    lightDir,
    lightColor,
    m_uniformBuffersVS,
    m_uniformBuffersFS
  );

  foo += 0.001f;
}

void VulkanApp::beginRendering(VkCommandBuffer cmdBuf, u32 imageIndex) {
  VkClearValue clearColor{
    .color = {{0.01f, 0.01f, 0.01f, 1.f}},
  };

  VkClearValue clearDepth{
    .depthStencil = {.depth = 1.f, .stencil = 0},
  };

  m_core.beginDynamicRendering(cmdBuf, imageIndex, &clearColor, &clearDepth);
}

void VulkanApp::endRendering(VkCommandBuffer cmdBuf) {
  m_core.endDynamicRendering(cmdBuf);
}

void VulkanApp::destroySkybox() {
  m_skybox.destroy();
}

void VulkanApp::destroyPipeline() {
  for (LightingProgram& p : m_pipelines)
    p.destroy();

  for (VulkanBufferAndMemory& ubo : m_uniformBuffersVS) ubo.destroy(m_device);
  for (VulkanBufferAndMemory& ubo : m_uniformBuffersFS) ubo.destroy(m_device);

  dprint("Destroyed graphics pipeline");
}

void VulkanApp::destroyDescriptorPool() {
  vkDestroyDescriptorPool(m_device, m_descriptorPool, nullptr);
  dprint("Destroyed shared descriptor pool");
}

void VulkanApp::destroyModel() {
  m_model.destroy();
  dprint("Destroyed model");
}

void VulkanApp::destroyShaders() {
  m_vs.destroy(m_device);
  m_fs.destroy(m_device);
  dprint("Destroyed shaders");
}

} // namespace lve

