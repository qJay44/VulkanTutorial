#include "vulkan/VulkanApp.hpp"

#include <assimp/DefaultLogger.hpp>


int main() {
  glfwSetErrorCallback([](int code, const char* desc) {
      fprintf(stderr, "GLFW Error (%d): %s\n", code, desc);
  });

  printf("GLFW config: %s\n", glfwGetVersionString());

  if (std::getenv("ENABLE_VULKAN_RENDERDOC_CAPTURE") && glfwPlatformSupported(GLFW_PLATFORM_X11)) {
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
    puts("Using X11 platform");
  }

  if (!glfwInit())
    error("[main.cpp] Can't initialize GLFW");

  if (!glfwVulkanSupported())
    error("[main.cpp] Current GLFW doesn't support Vulkan");

  {
    lve::VulkanApp app("VulkanApp");
    app.render();
  }

  glfwTerminate();

  return EXIT_SUCCESS;
}

