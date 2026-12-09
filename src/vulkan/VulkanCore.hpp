#pragma once

#include "VulkanBufferAndMemory.hpp"
#include "VulkanPhysicalDevices.hpp"
#include "VulkanQueue.hpp"
#include "texture.hpp"

namespace lve {

class VulkanCore {
public:
  VulkanCore() = default;
  ~VulkanCore();

  void init(const std::string& appName, GLFWwindow* window);

  template <typename T>
  constexpr void dbgSetObjectName(T handle, const char* name) {
    static auto pfnSetName = reinterpret_cast<PFN_vkSetDebugUtilsObjectNameEXT>(
      vkGetInstanceProcAddr(m_instance, "vkSetDebugUtilsObjectNameEXT")
    );

    if (!pfnSetName) return;

    VkDebugUtilsObjectNameInfoEXT nameInfo{};
    nameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
    nameInfo.objectType = utils::VulkanObjectType<T>::value;
    nameInfo.objectHandle = reinterpret_cast<uint64_t>(handle);
    nameInfo.pObjectName = name;

    pfnSetName(m_device, &nameInfo);
  }

  void allocateCommandBuffers(u32 count, VkCommandBuffer* cmdBufs);
  void allocateCommandBuffers(u32 count, std::vector<VkCommandBuffer>& cmdBufs);
  [[nodiscard]] VulkanBufferAndMemory createSSBO(const void* data, size_t size);
  [[nodiscard]] VulkanBufferAndMemory createIndirectBuffer(const void* data, size_t size);
  [[nodiscard]] VulkanBufferAndMemory createUniformBuffer(size_t size);
  [[nodiscard]] VkDescriptorSetLayout createDescriptorSetLayout(std::vector<VkDescriptorSetLayoutBinding>& layoutBindings); // Questionable shortcut usability
  [[nodiscard]] VkDescriptorPool createDescriptorPool(u32 textureCount, u32 uniformBufferCount, u32 storageBufferCount, u32 storageImageCount, u32 maxSets); // Questionable shortcut usability
  void createUniformBuffers(std::vector<VulkanBufferAndMemory>& ubos, size_t size);
  void createTexture2D(const fspath& path, VulkanTexture* tex, VkFormat format);
  void createTexture2D(VulkanTexture* tex, VkExtent2D size, VkImageUsageFlags usage, VkFormat format);
  void createTextureFromData(const void* pixels, VkFormat format, VkExtent3D imageExtent, VulkanTexture* tex, bool isCubemap);
  void createTextureCubemap(const fspath& path, VulkanTexture* tex);

  [[nodiscard]] const VkSwapchainKHR& getSwapchain() const;
  [[nodiscard]] const VkSurfaceFormatKHR& getSwapchainSurfaceFormat() const;
  [[nodiscard]] const VkImage& getImage(u32 index) const;
  [[nodiscard]] const VkImageView& getImageView(u32 index) const;
  [[nodiscard]] const VkImageView& getDepthImageView(u32 index) const;
  [[nodiscard]] const VkPhysicalDeviceLimits& getPhysicalDeviceLimits() const;
  [[nodiscard]] VkDevice& getDevice();
  [[nodiscard]] u32 getNumImages() const;
  [[nodiscard]] u32 getMaximumUniformBufferSize() const;
  [[nodiscard]] GLFWwindow* getWindow() const;
  [[nodiscard]] u32 getQueueFamily() const;
  [[nodiscard]] VkExtent2D getFramebufferSize() const;
  [[nodiscard]] VkExtent2D getSwapchainExtent() const;
  [[nodiscard]] VkFormat getDepthFormat() const;
  [[nodiscard]] VulkanQueue* getQueue();
  [[nodiscard]] VulkanBaseImage& getSwapchainImage(u32 index);

  void beginDynamicRenderingSwapchain(
    VkCommandBuffer cmdBuf,
    u32 imageIndex,
    VkClearValue* clearColor,
    VkClearValue* clearDepth
  );

  void beginDynamicRendering(
    VkCommandBuffer cmdBuf,
    VkImageView imageView,
    VkImageView depthView,
    VkClearValue* clearColor,
    VkClearValue* clearDepth
  );

  void endDynamicRendering(VkCommandBuffer cmdBuf);

  void freeCommandBuffers(u32 count, const VkCommandBuffer* cmdBufs);
  void freeCommandBuffers(const std::vector<VkCommandBuffer>& cmdBufs);

private:
  struct {
    u32 bits{};
    u8 major{};
    u8 minor{};
    u8 patch{};
  } m_instanceVersion;

  VkInstance m_instance = VK_NULL_HANDLE;
  VkDebugUtilsMessengerEXT m_debugMessenger = VK_NULL_HANDLE;
  GLFWwindow* m_window = nullptr;
  VkSurfaceKHR m_surface = VK_NULL_HANDLE;
  VulkanPhysicalDevices m_physDevices;
  u32 m_queueFamily = 0;
  VkDevice m_device;
  VkSurfaceFormatKHR m_swapchainSurfaceFormat;
  VkSwapchainKHR m_swapchain;
  std::vector<VulkanBaseImage> m_swapchainImages;
  std::vector<VulkanTexture> m_depthImages;
  VkCommandPool m_cmdBufPool;
  VulkanQueue m_queue;
  VkCommandBuffer m_copyCmdBuf;

  friend class ImGuiRenderer;

private:
  VulkanBufferAndMemory createBufferInternal(VkBufferUsageFlagBits requestedUsage, const void* data, size_t size);
  void populateInstanceVersion();

  void createInstance(const std::string& appName);
  void createDebugMessageCallback();
  void createSurface(GLFWwindow* window);
  void createLogicalDevice();
  void createSwapchain(VkExtent2D windowExtent, bool disableSRGB);
  void createCommandBufferPool();
  void createQueue();
  void createDepthResources();

  void destroyDepthResources();
  void destroyQueue();
  void destroyCommandBufferPool();
  void destroySwapchain();
  void destroyLogicalDevice();
  void destroySurface();
  void destroyDebugMessageCallback();
  void destroyInstance();

  void submitCopyCommand();
  void copyBufferToBuffer(VkBuffer src, VkBuffer dst, VkDeviceSize size);
  void copyBufferToImage(VkBuffer src, VkImage dst, VkExtent3D imgExtent, VkDeviceSize layerSize, u32 layerCount);

  void transitionImageLayout(
    VulkanTexture* tex,
    VkFormat format,
    u32 layerCount,
    u32 mipLevels,
    VkImageLayout oldLayout,
    VkImageLayout newLayout
  );

  void generateMipmaps(
    VkImage image,
    VkExtent3D extent,
    VkFormat format,
    u32 layerCount,
    u32 mipLevels
  );

  u32 calcNumMipLevels(VkFormat format, VkExtent3D extent);

  u32 createTextureImageFromData(
    VulkanTexture* tex,
    const void* pixels,
    VkExtent3D extent,
    VkFormat format,
    bool isCubemap
  );

  void createImage(
    VulkanTexture* tex,
    VkExtent3D extent,
    VkFormat format,
    VkImageUsageFlags usage,
    VkMemoryPropertyFlagBits propertyFlags,
    u32 mipLevels,
    bool isCubemap
  );

  void updateTextureImage(
    VulkanTexture* tex,
    VkExtent3D extent,
    VkFormat format,
    const void* pixels,
    u32 mipLevels,
    bool isCubemap
  );
};

} // namespace lve

