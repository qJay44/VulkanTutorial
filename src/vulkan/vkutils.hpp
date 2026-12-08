#pragma once
#include <vulkan/vk_enum_string_helper.h>

namespace lve::utils {

#define CHECK_VK_RESULT(res, msg) \
  if (res != VK_SUCCESS) \
    error("\n[CHECK_VK_RESULT] Error in [{}:{}]: \nCode: [{}]\n\nMessage: \"{}\"\n", __FILE__, __LINE__, string_VkResult(res), msg);

VkExtent2D GetWindowExtent(GLFWwindow* window);

u32 GetMemoryTypeIndex(
  const VkPhysicalDeviceMemoryProperties& physDeviceMemProps,
  u32 memTypeBitsMask,
  VkMemoryPropertyFlags reqMemPropFlags
);

bool HasStencilComponent(VkFormat format);

VkFormat FindSupportedFormat(
  VkPhysicalDevice physDevice,
  const std::vector<VkFormat>& candidates,
  VkImageTiling tiling,
  VkFormatFeatureFlags features
);

u32 GetBytesPerTexFormat(VkFormat format);

template <typename T>
struct VulkanObjectType;

#define DEFINE_VK_OBJECT_TYPE(HandleType, EnumValue) \
  template <> struct VulkanObjectType<HandleType> { \
    static constexpr VkObjectType value = EnumValue; \
  }

DEFINE_VK_OBJECT_TYPE(VkInstance,               VK_OBJECT_TYPE_INSTANCE);
DEFINE_VK_OBJECT_TYPE(VkPhysicalDevice,         VK_OBJECT_TYPE_PHYSICAL_DEVICE);
DEFINE_VK_OBJECT_TYPE(VkDevice,                 VK_OBJECT_TYPE_DEVICE);
DEFINE_VK_OBJECT_TYPE(VkQueue,                  VK_OBJECT_TYPE_QUEUE);
DEFINE_VK_OBJECT_TYPE(VkSemaphore,              VK_OBJECT_TYPE_SEMAPHORE);
DEFINE_VK_OBJECT_TYPE(VkCommandBuffer,          VK_OBJECT_TYPE_COMMAND_BUFFER);
DEFINE_VK_OBJECT_TYPE(VkFence,                  VK_OBJECT_TYPE_FENCE);
DEFINE_VK_OBJECT_TYPE(VkDeviceMemory,           VK_OBJECT_TYPE_DEVICE_MEMORY);
DEFINE_VK_OBJECT_TYPE(VkBuffer,                 VK_OBJECT_TYPE_BUFFER);
DEFINE_VK_OBJECT_TYPE(VkImage,                  VK_OBJECT_TYPE_IMAGE);
DEFINE_VK_OBJECT_TYPE(VkEvent,                  VK_OBJECT_TYPE_EVENT);
DEFINE_VK_OBJECT_TYPE(VkQueryPool,              VK_OBJECT_TYPE_QUERY_POOL);
DEFINE_VK_OBJECT_TYPE(VkBufferView,             VK_OBJECT_TYPE_BUFFER_VIEW);
DEFINE_VK_OBJECT_TYPE(VkImageView,              VK_OBJECT_TYPE_IMAGE_VIEW);
DEFINE_VK_OBJECT_TYPE(VkShaderModule,           VK_OBJECT_TYPE_SHADER_MODULE);
DEFINE_VK_OBJECT_TYPE(VkPipelineLayout,         VK_OBJECT_TYPE_PIPELINE_LAYOUT);
DEFINE_VK_OBJECT_TYPE(VkRenderPass,             VK_OBJECT_TYPE_RENDER_PASS);
DEFINE_VK_OBJECT_TYPE(VkPipeline,               VK_OBJECT_TYPE_PIPELINE);
DEFINE_VK_OBJECT_TYPE(VkDescriptorSetLayout,    VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT);
DEFINE_VK_OBJECT_TYPE(VkSampler,                VK_OBJECT_TYPE_SAMPLER);
DEFINE_VK_OBJECT_TYPE(VkDescriptorPool,         VK_OBJECT_TYPE_DESCRIPTOR_POOL);
DEFINE_VK_OBJECT_TYPE(VkDescriptorSet,          VK_OBJECT_TYPE_DESCRIPTOR_SET);
DEFINE_VK_OBJECT_TYPE(VkFramebuffer,            VK_OBJECT_TYPE_FRAMEBUFFER);
DEFINE_VK_OBJECT_TYPE(VkCommandPool,            VK_OBJECT_TYPE_COMMAND_POOL);
DEFINE_VK_OBJECT_TYPE(VkSwapchainKHR,           VK_OBJECT_TYPE_SWAPCHAIN_KHR);

#undef DEFINE_VK_OBJECT_TYPE

} // namespace lve::utils

