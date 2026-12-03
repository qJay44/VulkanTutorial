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
  createComputePipeline();
  createGraphicsPipeline(m_window);
  // createModel();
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
  destroyComputePipeline();
  destroyGraphicsPipeline();
  destroyDescriptorPool();
  // destroyModel();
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
      VkCommandBuffer cmdBufs[] = {m_cmdBufs.withGui[imageIndex], guiCmdBuf};

      m_pQueue->submitAsync(&cmdBufs[0], 2, imageIndex);
    } else {
      m_pQueue->submitAsync(m_cmdBufs.withoutGui[imageIndex], imageIndex);
    }

    m_pQueue->present(imageIndex);
  }
}

void VulkanApp::createShaders() {
  m_vs.createShaderModuleFromText(m_device, "src/shaders/test.vert");
  m_fs.createShaderModuleFromText(m_device, "src/shaders/test.frag");
}

void VulkanApp::createModel() {
  // m_model.init(&m_core);
  // m_model.loadAssimp("res/models/dragon/scene.gltf");
}
void VulkanApp::createDescriptorPool() {
  u32 textureCount = 50;
  u32 uniformBufferCount = 50;
  u32 storageBufferCount = 50;
  u32 storageImageCount  = textureCount;
  u32 maxSets = m_numImages * 2; // Compute pipeline and Fullscreen pipeline both per image

  m_sharedDescPool = m_core.createDescriptorPool(textureCount, uniformBufferCount, storageBufferCount, storageImageCount, maxSets);
}

void VulkanApp::createComputePipeline() {
  VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT;
  VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;

  m_csOutput = new VulkanTexture(&m_core);
  m_core.createTexture2D(m_csOutput, m_csOutputSize, usage, format);

  // m_texGenComputePipeline.init(m_core, m_sharedDescPool, "src/shaders/compute/spiral_galaxy.comp");
  m_texGenComputePipeline.init(m_core, m_sharedDescPool, "src/shaders/compute/flux_core.comp");
  m_core.createUniformBuffers(m_ubos, sizeof(UniformData));
  m_texGenComputePipeline.allocateDescriptorSets(m_texGenDescSets);
  m_texGenComputePipeline.updateDescriptorSets(m_texGenDescSets, *m_csOutput, m_ubos);
}

void VulkanApp::createGraphicsPipeline(GLFWwindow* window) {
  (void)window;
  // m_scenePipeline = new VulkanGraphicsPipeline4(VulkanGraphicsPipeline4::PipelineDescriptor{
  //   .device = m_device,
  //   .window = window,
  //   .vs = m_vs.shaderModule,
  //   .fs = m_fs.shaderModule,
  //   .numImages = m_numImages,
  //   .colorFormat = m_core.getSwapchainSurfaceFormat().format,
  //   .depthFormat = m_core.getDepthFormat(),
  //   .isVB = true,
  //   .isIB = true,
  //   .isUniform = true,
  //   .isTex2D = true,
  // });
  m_fsQuadPipeline.init(m_core, m_sharedDescPool, "src/shaders/fullscreen.vert", "src/shaders/fullscreen.frag");
  m_fsQuadPipeline.allocateDescriptorSets(m_numImages, m_fsQuadDescSets);
  m_fsQuadPipeline.updateDescriptorSets(m_fsQuadDescSets, *m_csOutput);
}

void VulkanApp::createSkybox(const fspath &path) {
  m_skybox.init(&m_core, path);
}

void VulkanApp::allocateCommandBuffers() {
  m_cmdBufs.withGui.resize(m_numImages);
  m_core.allocateCommandBuffers(m_numImages, m_cmdBufs.withGui.data());

  m_cmdBufs.withoutGui.resize(m_numImages);
  m_core.allocateCommandBuffers(m_numImages, m_cmdBufs.withoutGui.data());
}

void VulkanApp::recordCommandBuffersGeneral() {
  // m_model.createDescriptorSets(*m_scenePipeline);
  recordCommandBuffers(false, m_cmdBufs.withGui);
  recordCommandBuffers(true, m_cmdBufs.withoutGui);
}

void VulkanApp::recordCommandBuffers(bool withSecondBarrier, std::vector<VkCommandBuffer>& cmdBufs) {
  // for (size_t i = 0; i < cmdBufs.size(); i++) {
  //   auto& cmdBuf = cmdBufs[i];

  //   wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

  //   wrappers::imageMemBarrier(
  //     cmdBuf,
  //     m_core.getImage(i),
  //     m_core.getSwapchainSurfaceFormat().format,
  //     1,
  //     VK_IMAGE_LAYOUT_UNDEFINED,
  //     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
  //   );

  //   beginRendering(cmdBuf, i);

  //   m_scenePipeline->bind(cmdBuf);
  //   m_model.recordCommandBuffer(cmdBuf, *m_scenePipeline, i);
  //   m_skybox.recordCommandBuffer(cmdBuf, i);

  //   endRendering(cmdBuf);

  //   if (withSecondBarrier) {
  //     wrappers::imageMemBarrier(
  //       cmdBuf,
  //       m_core.getImage(i),
  //       m_core.getSwapchainSurfaceFormat().format,
  //       1,
  //       VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
  //       VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
  //     );
  //   }

  //   wrappers::endCommandBuffer(cmdBuf);
  // }

  u32 groupX = (m_csOutputSize.width  + 15) / 16;
  u32 groupY = (m_csOutputSize.height + 15) / 16;

  for (size_t i = 0; i < cmdBufs.size(); i++) {
    auto& cmdBuf = cmdBufs[i];

    wrappers::beginCommandBuffer(cmdBuf, VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT);

    m_csOutput->imageMemoryBarrier(cmdBuf,
        VK_IMAGE_LAYOUT_GENERAL,               // new layout
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, // srcStage: last use was sampling
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT); // dstStage: next use is compute write

    m_texGenComputePipeline.recordCommandBuffer(
      m_texGenDescSets[i],
      cmdBuf,
      groupX,
      groupY,
      1
    );

    m_csOutput->imageMemoryBarrier(cmdBuf,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, // new layout
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,     // srcStage: last use was compute write
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);   // dstStage: next use is sampling

    wrappers::imageMemBarrier(
      cmdBuf,
      m_core.getImage(i),
      m_core.getSwapchainSurfaceFormat().format,
      1,
      VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
    );

    beginRendering(cmdBuf, i);

    m_fsQuadPipeline.bind(cmdBuf, m_fsQuadDescSets[i]);
    m_fsQuadPipeline.recordCommandBuffer(cmdBuf);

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
  m_core.freeCommandBuffers(static_cast<u32>(m_cmdBufs.withGui.size()), m_cmdBufs.withGui.data());
  m_core.freeCommandBuffers(static_cast<u32>(m_cmdBufs.withoutGui.size()), m_cmdBufs.withoutGui.data());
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
  // static float foo = 0.f;
  // mat4 translate{1.f};
  // mat4 rotate = glm::rotate(mat4(1.f), glm::radians(foo), glm::normalize(vec3(0.f, 1.f, 0.f)));
  // mat4 scale  = glm::scale(mat4(1.f), vec3(0.01f));
  // mat4 world{1.f};
  // world = translate * rotate * scale;

  // mat4 vp = m_camera.proj * m_camera.view;
  // mat4 vp_NoTranslate = m_camera.proj * mat4(mat3(m_camera.view));
  // mat4 wvp = vp * world;

  // m_model.update(imageIndex, wvp);
  // m_skybox.update(imageIndex, vp_NoTranslate);

  // foo += 0.001f;
  UniformData ud = {
    .time = (float)glfwGetTime(),
  };

  m_ubos[imageIndex].update(m_device, &ud, sizeof(UniformData));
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

void VulkanApp::destroyGraphicsPipeline() {
  // delete m_scenePipeline;
  m_fsQuadPipeline.destroy();
  dprint("Destroyed graphics pipeline");
}

void VulkanApp::destroyComputePipeline() {
  m_texGenComputePipeline.destroy();
  m_csOutput->destroy();

  for (VulkanBufferAndMemory& ubo : m_ubos)
    ubo.destroy(m_device);

  dprint("Destroyed compute pipeline");
}

void VulkanApp::destroyDescriptorPool() {
  vkDestroyDescriptorPool(m_device, m_sharedDescPool, nullptr);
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

