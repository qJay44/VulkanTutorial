#include "VulkanCore.hpp"

#include "utils/clrp.hpp"
#include "../bitmap.hpp"
#include "../ect_cubemap.hpp"
#include "stb/stb_image.h"

namespace lve {

namespace {

#ifdef NDEBUG
  constexpr bool enableValidationLayers = false;
#else
  constexpr bool enableValidationLayers = true;
#endif

constexpr std::string GetDebugSeverityStr(VkDebugUtilsMessageSeverityFlagBitsEXT severity) {
  constexpr auto clrpVerbose = clrp::clrp_t{.fg = clrp::FG::WHITE};
  constexpr auto clrpInfo    = clrp::clrp_t{.fg = clrp::FG::BLUE};
  constexpr auto clrpWarning = clrp::clrp_t{.fg = clrp::FG::YELLOW};
  constexpr auto clrpError   = clrp::clrp_t{.fg = clrp::FG::RED};

  switch (severity) {
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT: return clrp::format("Verbose", clrpVerbose);
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:    return clrp::format("Info",    clrpInfo);
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT: return clrp::format("Warning", clrpWarning);
    case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:   return clrp::format("Error",   clrpError);
    default:
      error("Invalid security code: [{}]", (s32)severity);
  }

  __builtin_unreachable();
}

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData,
    void *pUserData)
{
  (void)pUserData;

  std::string separator = "\n\n---------------------------------------------------------------------------------------------------------------------------------\n\n";

  std::string message = separator;
  message += std::format(
    "[Debug callback] Severity: [{}] Type: [{:#x}]", GetDebugSeverityStr(messageSeverity), (s32)messageType
  );

  message += std::format("\n\nMessage:\n{}\n", pCallbackData->pMessage);
  message += "\nObjects:\n";
  for (u32 i = 0; i < pCallbackData->objectCount; i++) {
    message += std::format("\t[{}]\n", pCallbackData->pObjects[i].objectHandle);
  }
  message += separator;

  puts(message.c_str());

  return VK_FALSE;
}

u32 ChooseNumImages(const VkSurfaceCapabilitiesKHR& capabilities) {
  u32 requestedNumImages = capabilities.minImageCount + 1;
  u32 finalNumImages = requestedNumImages;

  if (capabilities.maxImageCount > 0 && requestedNumImages > capabilities.maxImageCount)
    finalNumImages = capabilities.maxImageCount;

  return finalNumImages;
}

VkPresentModeKHR ChoosePresentMode(const std::vector<VkPresentModeKHR>& presentModes) {
  for (const VkPresentModeKHR& pm : presentModes)
    if (pm == VK_PRESENT_MODE_MAILBOX_KHR)
      return pm;
  return VK_PRESENT_MODE_FIFO_KHR; // Always supported
}

VkSurfaceFormatKHR ChooseSurfaceFormatAndColorSpace(const std::vector<VkSurfaceFormatKHR>& surfaceFormats) {
  for (const VkSurfaceFormatKHR& sf : surfaceFormats)
    if (sf.format == VK_FORMAT_B8G8R8A8_SRGB && sf.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
      return sf;
  return surfaceFormats[0];
}

VkExtent2D ChooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities, VkExtent2D windowExtent) {
  if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
    return capabilities.currentExtent;
  } else {
    VkExtent2D actualExtent = windowExtent;
    actualExtent.width = std::max(
        capabilities.minImageExtent.width,
        std::min(capabilities.maxImageExtent.width, actualExtent.width));
    actualExtent.height = std::max(
        capabilities.minImageExtent.height,
        std::min(capabilities.maxImageExtent.height, actualExtent.height));

    return actualExtent;
  }
}

} // namespace

VulkanCore::~VulkanCore() {
  freeCommandBuffers(1, &m_copyCmdBuf);

  destroyDepthResources();
  destroyQueue();
  destroyCommandBufferPool();
  destroySwapchain();
  destroyLogicalDevice();
  destroySurface();
  destroyDebugMessageCallback();
  destroyInstance();
}

void VulkanCore::init(const std::string& appName, GLFWwindow* window) {
  m_window = window;

  createInstance(appName);
  createDebugMessageCallback();
  createSurface(window);

  // Init physical device here, the correspondng class Creates it and Destroys it,
  // so no dedicated functions here
  m_physDevices.init(m_instance, m_surface);
  m_queueFamily = m_physDevices.selectDevice(VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT, true);

  createLogicalDevice();
  createSwapchain(utils::GetWindowExtent(window), false);
  createCommandBufferPool();
  createQueue();

  allocateCommandBuffers(1, &m_copyCmdBuf);

  createDepthResources();
}

void VulkanCore::allocateCommandBuffers(u32 count, VkCommandBuffer* cmdBufs) {
  VkCommandBufferAllocateInfo cmdBufAllocInfo{
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
    .pNext = nullptr,
    .commandPool = m_cmdBufPool,
    .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
    .commandBufferCount = count,
  };

  VkResult res = vkAllocateCommandBuffers(m_device, &cmdBufAllocInfo, cmdBufs);
  CHECK_VK_RESULT(res, "vkCreateImageView");
  dprint("Command buffers created: [{}]", count);
}

void VulkanCore::allocateCommandBuffers(u32 count, std::vector<VkCommandBuffer>& cmdBufs) {
  assert(cmdBufs.empty());
  cmdBufs.resize(count);
  allocateCommandBuffers(count, cmdBufs.data());
}

VulkanBufferAndMemory VulkanCore::createSSBO(const void* data, size_t size) {
  return createBufferInternal(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, data, size);
}

VulkanBufferAndMemory VulkanCore::createIndirectBuffer(const void* data, size_t size) {
  return createBufferInternal(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, data, size);
}

VulkanBufferAndMemory VulkanCore::createUniformBuffer(size_t size) {
  VkBufferUsageFlags usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
  VkMemoryPropertyFlags memProps = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

  return VulkanBufferAndMemory::createBuffer(m_device, m_physDevices.selected().m_memProps, size, usage, memProps);
}

VkDescriptorSetLayout VulkanCore::createDescriptorSetLayout(std::vector<VkDescriptorSetLayoutBinding>& layoutBindings) {
  VkDescriptorSetLayoutCreateInfo layoutInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0, // Must be zero
    .bindingCount = static_cast<u32>(layoutBindings.size()),
    .pBindings = layoutBindings.data(),
  };

  VkDescriptorSetLayout ret;
  VkResult res = vkCreateDescriptorSetLayout(m_device, &layoutInfo, nullptr, &ret);
  CHECK_VK_RESULT(res, "vkCreateDescriptorSetLayout");

  return ret;
}

VkDescriptorPool VulkanCore::createDescriptorPool(
  u32 textureCount,
  u32 uniformBufferCount,
  u32 storageBufferCount,
  u32 storageImageCount,
  u32 maxSets
) {
  std::vector<VkDescriptorPoolSize> poolSizes;

  if (textureCount)
    poolSizes.push_back({
      .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .descriptorCount = textureCount,
    });

  if (uniformBufferCount)
    poolSizes.push_back({
      .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .descriptorCount = uniformBufferCount,
    });

  if (storageBufferCount)
    poolSizes.push_back({
      .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = storageBufferCount,
    });

  if (storageBufferCount)
    poolSizes.push_back({
      .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
      .descriptorCount = storageBufferCount,
    });

  if (storageImageCount)
    poolSizes.push_back({
      .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
      .descriptorCount = storageImageCount,
    });

  VkDescriptorPoolCreateInfo poolInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
    .pNext = nullptr,
    .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT, // Big texture array requirement
    .maxSets = maxSets,
    .poolSizeCount = static_cast<u32>(poolSizes.size()),
    .pPoolSizes = poolSizes.empty() ? nullptr : poolSizes.data(),
  };

  VkDescriptorPool ret;
  VkResult res = vkCreateDescriptorPool(m_device, &poolInfo, nullptr, &ret);
  CHECK_VK_RESULT(res, "vkCreateDescriptorPool");

  return ret;
}

void VulkanCore::createUniformBuffers(std::vector<VulkanBufferAndMemory>& ubos, size_t size) {
  u32 maxUniformBufferRange = getPhysicalDeviceLimits().maxUniformBufferRange;
  if (size > maxUniformBufferRange)
    error("[VulkanCore::createUniformBuffes] Requested uniform buffer size [{}] exceeds deice limit [{}]", size, maxUniformBufferRange);

  ubos.resize(m_swapchainImages.size());
  for (auto& ubo : ubos)
    ubo = createUniformBuffer(size);
}

void VulkanCore::createTexture2D(const fspath& path, VulkanTexture* tex, VkFormat format) {
  assert(tex);

  int imageWidth = 0;
  int imageHeight = 0;
  int imageChannels = 0;

  stbi_set_flip_vertically_on_load(true);

  // Step 1: load the image pixels
  stbi_uc* pixels = stbi_load(path.string().c_str(), &imageWidth, &imageHeight, &imageChannels, STBI_rgb_alpha);
  if (!pixels)
    error("[VulkanCore::createTexture] Can't load [{}]", path.string());

  VkExtent3D imageExtent = {
    .width = static_cast<u32>(imageWidth),
    .height = static_cast<u32>(imageHeight),
    .depth = 1,
  };

  // Step 2: create the image object and populate it with pixels
  u32 mipLevels = createTextureImageFromData(tex, pixels, imageExtent, format, false);

  // Step 3: release the image pixels
  stbi_image_free(pixels);

  // Step 4: create the image view
  VkImageAspectFlags aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
  tex->m_imageView = wrappers::createImageView(m_device, tex->m_image, format, aspectFlags, mipLevels, false);

  VkFilter magFilter = VK_FILTER_LINEAR;
  VkFilter minFilter = VK_FILTER_LINEAR;
  VkSamplerAddressMode addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT;

  // Step 5: create the texture sampler
  tex->m_sampler = wrappers::createTextureSampler(m_device, magFilter, minFilter, addressMode, 1.f);

  dprint("Created texture from [{}]", path.string());
}

void VulkanCore::createTexture2D(
  VulkanTexture* tex,
  VkExtent2D size,
  VkImageUsageFlags usage,
  VkFormat format
) {
  assert(tex);

  VkMemoryPropertyFlagBits propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  VkExtent3D imageExtent{.width = size.width, .height = size.height, .depth = 1};
  u32 mipLevels = 1;
  createImage(tex, imageExtent, format, usage, propertyFlags, mipLevels, false);

  VkImageAspectFlags aspectFlags = usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
  tex->m_imageView = wrappers::createImageView(m_device, tex->m_image, format, aspectFlags, mipLevels, false);

  VkFilter magFilter = VK_FILTER_LINEAR;
  VkFilter minFilter = VK_FILTER_LINEAR;
  VkSamplerAddressMode addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT;

  if (usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
    VkImageLayout oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkImageLayout newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    transitionImageLayout(tex, format, 1, mipLevels, oldLayout, newLayout);
    tex->m_layout = newLayout;
  } else {
    tex->m_sampler = wrappers::createTextureSampler(m_device, magFilter, minFilter, addressMode, 1.f);
  }

  dprint("Created [{}x{}] texture", size.width, size.height);
}

void VulkanCore::createTextureFromData(const void* pixels, VkFormat format, VkExtent3D imageExtent, VulkanTexture* tex, bool isCubemap) {
  u32 mipLevels = createTextureImageFromData(tex, pixels, imageExtent, format, isCubemap);

  VkImageAspectFlags aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
  tex->m_imageView = wrappers::createImageView(m_device, tex->m_image, format, aspectFlags, mipLevels, isCubemap);

  VkFilter magFilter = VK_FILTER_LINEAR;
  VkFilter minFilter = VK_FILTER_LINEAR;
  VkSamplerAddressMode addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT;

  tex->m_sampler = wrappers::createTextureSampler(m_device, magFilter, minFilter, addressMode, 1.f);

  dprint("Created texture from data");
}

void VulkanCore::createTextureCubemap(const fspath& path, VulkanTexture* tex) {
  int imageWidth = 0;
  int imageHeight = 0;
  int imageChannels = 0;

  stbi_set_flip_vertically_on_load(false);
  stbi_uc* pixels = stbi_load(path.string().c_str(), &imageWidth, &imageHeight, &imageChannels, STBI_rgb_alpha);
  if (!pixels)
    error("[VulkanCore::createCubemapTexture] Can't load [{}]", path.string());

  Bitmap source(imageWidth, imageHeight, 4, eBitmapFormat_UnsignedByte, pixels);
  std::vector<Bitmap> cubemap;
  int faceSize = ConvertEquirectangularImageToCubemap(source, cubemap);

  stbi_image_free(pixels);

  int numFaces = 6;
  VkFormat format = VK_FORMAT_R8G8B8A8_SRGB;
  u32 bytesPerPixel = utils::GetBytesPerTexFormat(format);
  size_t singleFaceNumBytes = faceSize * faceSize * bytesPerPixel;
  size_t totalBytes = numFaces * singleFaceNumBytes;
  auto* p = (char*)malloc(totalBytes);

  for (int i = 0; i < numFaces; i++)
    memcpy(p + i * singleFaceNumBytes, cubemap[i].data_.data(), singleFaceNumBytes);

  VkExtent3D imageExtent = {
    .width = static_cast<u32>(faceSize),
    .height = static_cast<u32>(faceSize),
    .depth = 1,
  };

  createTextureFromData(p, format, imageExtent, tex, true);

  free(p);
}

const VkSwapchainKHR& VulkanCore::getSwapchain() const {
  return m_swapchain;
}

const VkSurfaceFormatKHR& VulkanCore::getSwapchainSurfaceFormat() const {
  return m_swapchainSurfaceFormat;
}

const VkImage& VulkanCore::getImage(u32 index) const {
  if (index >= m_swapchainImages.size())
    error("[VulkanCore::getImage] Invalid image index: [{}], available images: [{}]", index, m_swapchainImages.size());
  return m_swapchainImages[index].m_image;
}

const VkImageView& VulkanCore::getImageView(u32 index) const {
  if (index >= m_swapchainImages.size())
    error("[VulkanCore::getImageView] Invalid view image index: [{}], available view images: [{}]", index, m_swapchainImages.size());
  return m_swapchainImages[index].m_imageView;
}

const VkImageView &VulkanCore::getDepthImageView(u32 index) const {
  if (index >= m_depthImages.size())
    error("[VulkanCore::getDepthImageView] Invalid view image index: [{}], available view images: [{}]", index, m_depthImages.size());
  return m_depthImages[index].m_imageView;
}

const VkPhysicalDeviceLimits& VulkanCore::getPhysicalDeviceLimits() const {
  return m_physDevices.selected().m_devProps.limits;
}

VkDevice& VulkanCore::getDevice() {
  return m_device;
}

u32 VulkanCore::getNumImages() const {
  return static_cast<u32>(m_swapchainImages.size());
}

u32 VulkanCore::getMaximumUniformBufferSize() const {
  return m_physDevices.selected().m_devProps.limits.maxUniformBufferRange;
}

GLFWwindow *VulkanCore::getWindow() const { return m_window; }

u32 VulkanCore::getQueueFamily() const { return m_queueFamily; }

VkExtent2D VulkanCore::getFramebufferSize() const {
  return utils::GetWindowExtent(m_window);
}

VkExtent2D VulkanCore::getSwapchainExtent() const {
  return ChooseSwapExtent(m_physDevices.selected().m_surfaceCaps, utils::GetWindowExtent(m_window));
}

VkFormat VulkanCore::getDepthFormat() const {
  return m_physDevices.selected().m_depthFormat;
}

VulkanQueue* VulkanCore::getQueue() {
  return &m_queue;
}

VulkanBaseImage& VulkanCore::getSwapchainImage(u32 index) {
  if (index >= m_swapchainImages.size())
    error("[VulkanCore::getSwapchainImage] Invalid image index: [{}], available images: [{}]", index, m_swapchainImages.size());
  return m_swapchainImages[index];
}

void VulkanCore::beginDynamicRenderingSwapchain(
  VkCommandBuffer cmdBuf,
  u32 imageIndex,
  VkClearValue* clearColor,
  VkClearValue* clearDepth
) {
  VkImageView colorView = m_swapchainImages[imageIndex].m_imageView;
  VkImageView depthView = m_depthImages[imageIndex].m_imageView;
  beginDynamicRendering(cmdBuf, colorView, depthView, clearColor, clearDepth);
}

void VulkanCore::beginDynamicRendering(VkCommandBuffer cmdBuf, VkImageView imageView, VkImageView depthView, VkClearValue* clearColor, VkClearValue* clearDepth) {
  bool useColor = imageView != VK_NULL_HANDLE;
  bool useDepth = depthView != VK_NULL_HANDLE;

  VkRenderingAttachmentInfoKHR colorAttachment{};
  VkRenderingAttachmentInfoKHR depthAttachment{};

  if (useColor)
    colorAttachment = {
      .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO_KHR,
      .pNext = nullptr,
      .imageView = imageView,
      .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      .resolveMode = VK_RESOLVE_MODE_NONE,
      .resolveImageView = VK_NULL_HANDLE,
      .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .loadOp = clearColor ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
      .clearValue = clearColor ? *clearColor : VkClearValue{},
    };

  if (useDepth)
    depthAttachment = {
      .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO_KHR,
      .pNext = nullptr,
      .imageView = depthView,
      .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
      .resolveMode = VK_RESOLVE_MODE_NONE,
      .resolveImageView = VK_NULL_HANDLE,
      .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .loadOp = clearDepth ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
      .clearValue = clearDepth ? *clearDepth : VkClearValue{},
    };

  VkRenderingInfoKHR renderingInfo{
    .sType = VK_STRUCTURE_TYPE_RENDERING_INFO_KHR,
    .pNext = nullptr,
    .flags = 0,
    .renderArea = {{0, 0}, utils::GetWindowExtent(m_window)},
    .layerCount = 1,
    .viewMask = 0,
    .colorAttachmentCount = 1,
    .pColorAttachments = useColor ? &colorAttachment : nullptr,
    .pDepthAttachment = useDepth ? &depthAttachment : nullptr,
    .pStencilAttachment = nullptr,
  };

  vkCmdBeginRendering(cmdBuf, &renderingInfo);
}

void VulkanCore::endDynamicRendering(VkCommandBuffer cmdBuf) {
  vkCmdEndRendering(cmdBuf);
}

void VulkanCore::freeCommandBuffers(u32 count, const VkCommandBuffer *cmdBufs) {
  m_queue.waitIdle();
  vkFreeCommandBuffers(m_device, m_cmdBufPool, count, cmdBufs);
}

void VulkanCore::freeCommandBuffers(const std::vector<VkCommandBuffer>& cmdBufs) {
  assert(!cmdBufs.empty());
  freeCommandBuffers(cmdBufs.size(), cmdBufs.data());
}

VulkanBufferAndMemory VulkanCore::createBufferInternal(VkBufferUsageFlagBits requestedUsage, const void* data, size_t size) {
	VkBufferUsageFlags usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	VkMemoryPropertyFlags memProps = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
									                 VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

  const auto& physDeviceMemProps = m_physDevices.selected().m_memProps;
  VulkanBufferAndMemory stagingBuf;

  if (data) {
    stagingBuf = VulkanBufferAndMemory::createBuffer(m_device, physDeviceMemProps, size, usage, memProps);

    void* mem = NULL;
    VkDeviceSize offset = 0;
    VkMemoryMapFlags flags = 0;
    VkResult res = vkMapMemory(m_device, stagingBuf.m_mem, offset, stagingBuf.m_allocationSize, flags, &mem);
    CHECK_VK_RESULT(res, "vkMapMemory");

    memcpy(mem, data, size);

    vkUnmapMemory(m_device, stagingBuf.m_mem);
  }

	usage = requestedUsage | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
	memProps = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

  if (!data)
    memProps |= VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

	auto resultBuffer = VulkanBufferAndMemory::createBuffer(m_device, physDeviceMemProps, size, usage, memProps);

  if (data) {
    copyBufferToBuffer(stagingBuf.m_buffer, resultBuffer.m_buffer, size);
    stagingBuf.destroy(m_device);
  }

	return resultBuffer;
}

void VulkanCore::populateInstanceVersion() {
  VkResult res = vkEnumerateInstanceVersion(&m_instanceVersion.bits);
  CHECK_VK_RESULT(res, "vkEnumerateInstanceVersion");

  m_instanceVersion.major = VK_API_VERSION_MAJOR(m_instanceVersion.bits);
  m_instanceVersion.minor = VK_API_VERSION_MINOR(m_instanceVersion.bits);
  m_instanceVersion.patch = VK_API_VERSION_PATCH(m_instanceVersion.bits);

  dprint("Vulkan loader supports version: {}.{}.{}", m_instanceVersion.major, m_instanceVersion.minor, m_instanceVersion.patch);
}

void VulkanCore::createInstance(const std::string& appName) {
  populateInstanceVersion();

  std::vector<const char*> layers = {
    "VK_LAYER_KHRONOS_validation",
  };

  u32 glfwExtensionsCount = 0;
  const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionsCount);

  std::vector<const char*> extensions(glfwExtensions, glfwExtensions + glfwExtensionsCount);
  extensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
  if constexpr (enableValidationLayers)
    extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

  puts("Using extensions:");
  for (const char* ext : extensions)
    std::println("\t[{}]", ext);
  puts("");

  VkApplicationInfo appInfo = {
    .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
    .pNext = nullptr,
    .pApplicationName = appName.c_str(),
    .applicationVersion = VK_MAKE_API_VERSION(0, 1, 0, 0),
    .pEngineName = "ogldev vulkan tutorial",
    .engineVersion = VK_MAKE_API_VERSION(0, 1, 0, 0),
    .apiVersion = VK_MAKE_API_VERSION(0, m_instanceVersion.major, m_instanceVersion.minor, 0),
  };

  VkInstanceCreateInfo createInfo = {
    .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0,
    .pApplicationInfo = &appInfo,
#ifdef NDEBUG
    .enabledLayerCount = 0,
    .ppEnabledLayerNames = nullptr,
#else
    .enabledLayerCount = static_cast<u32>(layers.size()),
    .ppEnabledLayerNames = layers.data(),
#endif
    .enabledExtensionCount = static_cast<u32>(extensions.size()),
    .ppEnabledExtensionNames = extensions.data()
  };

  VkResult res = vkCreateInstance(&createInfo, nullptr, &m_instance);
  CHECK_VK_RESULT(res, "vkCreateInstance");
  dprint("Created instance");
}

void VulkanCore::createDebugMessageCallback() {
  if constexpr (!enableValidationLayers)
    return;

  VkDebugUtilsMessengerCreateInfoEXT createInfo{
    .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
    .pNext = nullptr,
    .flags = 0,
    .messageSeverity =
      // VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
      // VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
      VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
      VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,

    .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                   VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                   VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,

    .pfnUserCallback = debugCallback,
    .pUserData = nullptr,
  };

  auto func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(m_instance, "vkCreateDebugUtilsMessengerEXT");
  VkResult res = func ? func(m_instance, &createInfo, nullptr, &m_debugMessenger) : VK_ERROR_EXTENSION_NOT_PRESENT;
  CHECK_VK_RESULT(res, "Failed to set up debug messenger");
  dprint("Created debug utils");
}

void VulkanCore::createSurface(GLFWwindow* window) {
  VkResult res = glfwCreateWindowSurface(m_instance, window, nullptr, &m_surface);
  CHECK_VK_RESULT(res, "createSurface] Can't create GLFW window surface");
  dprint("Created GLFW window surface");
}

void VulkanCore::createLogicalDevice() {
  float qPriorities[] = {1.f};
  const auto& physDevice = m_physDevices.selected();

  VkDeviceQueueCreateInfo qCreateInfo{
    .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
    .pNext = nullptr,
    .flags = 0,
    .queueFamilyIndex = m_queueFamily,
    .queueCount = 1,
    .pQueuePriorities = &qPriorities[0],
  };

  std::vector<const char*> deviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME,
    VK_KHR_SHADER_DRAW_PARAMETERS_EXTENSION_NAME,
  };

  bool deviceSupportsDynamicRendering = m_physDevices.selected().isExtensionSupported(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
  bool instance_is_1_3_or_more = (m_instanceVersion.major >= 1 && m_instanceVersion.minor >= 3) || m_instanceVersion.major > 1;

  VkPhysicalDeviceVulkan12Features features12{};
  features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

  VkPhysicalDeviceVulkan13Features features13{};
  features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

  VkPhysicalDeviceDynamicRenderingFeaturesKHR dynamicRenderingFeaturesKHR{};
  dynamicRenderingFeaturesKHR.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES_KHR;

  VkPhysicalDeviceSynchronization2FeaturesKHR sync2FeaturesKHR{};
  sync2FeaturesKHR.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES_KHR;

  if (instance_is_1_3_or_more && deviceSupportsDynamicRendering) {
    dprint("The Vulkan instance and device support dynamic rendering as a core feature");

    features13.synchronization2 = VK_TRUE;
    features13.dynamicRendering = VK_TRUE;
    features13.pNext = nullptr;

    features12.pNext = &features13;
    features12.runtimeDescriptorArray = VK_TRUE;
    features12.descriptorIndexing = VK_TRUE;
    features12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
    features12.bufferDeviceAddress = VK_TRUE;
    features12.descriptorBindingPartiallyBound = VK_TRUE;
    features12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
    features12.descriptorBindingVariableDescriptorCount = VK_TRUE;
  } else if (m_instanceVersion.minor == 2 && deviceSupportsDynamicRendering) {
    dprint("The Vulkan instance and device support dynamic rendering as an extension feature");

    deviceExtensions.push_back(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
    deviceExtensions.push_back(VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME);

    dynamicRenderingFeaturesKHR.dynamicRendering = VK_TRUE;

    sync2FeaturesKHR.synchronization2 = VK_TRUE;
    sync2FeaturesKHR.pNext = &dynamicRenderingFeaturesKHR;

    features12.pNext = &sync2FeaturesKHR;
    features12.runtimeDescriptorArray = VK_TRUE;
    features12.descriptorIndexing = VK_TRUE;
    features12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
    features12.bufferDeviceAddress = VK_TRUE;
    features12.descriptorBindingPartiallyBound = VK_TRUE;
    features12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
    features12.descriptorBindingVariableDescriptorCount = VK_TRUE;
  } else {
    error("The system doesn't support dynamic rendering");
  }

  if (physDevice.m_features.geometryShader == VK_FALSE)
    error("[VulkanCore::createLogicalDevice] The Geometry Shader is not supported");

  if (physDevice.m_features.tessellationShader == VK_FALSE)
    error("[VulkanCore::createLogicalDevice] The Tessellation Shader is not supported");

  VkPhysicalDeviceFeatures deviceFeatures{};
  deviceFeatures.geometryShader = VK_TRUE;
  deviceFeatures.tessellationShader = VK_TRUE;
  deviceFeatures.multiDrawIndirect = VK_TRUE;
  // deviceFeatures.samplerAnisotropy = VK_TRUE; // NOTE: OGLDEV Uses this in tutorials but never said anything about it

  VkDeviceCreateInfo deviceCreateInfo{
    .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
    .pNext = &features12,
    .flags = 0,
    .queueCreateInfoCount = 1,
    .pQueueCreateInfos = &qCreateInfo,
    .enabledLayerCount = 0,         // DEPRECATED
    .ppEnabledLayerNames = nullptr, // DEPRECATED
    .enabledExtensionCount = static_cast<u32>(deviceExtensions.size()),
    .ppEnabledExtensionNames = deviceExtensions.data(),
    .pEnabledFeatures = &deviceFeatures,
  };

  VkResult res = vkCreateDevice(physDevice.m_physDevice, &deviceCreateInfo, nullptr, &m_device);
  CHECK_VK_RESULT(res, "vkCreateDevice");
  dprint("Created logical device");
}

void VulkanCore::createSwapchain(VkExtent2D windowExtent, bool disableSRGB) {
  const auto& physDevice = m_physDevices.selected();
  const auto& surfaceCaps = physDevice.m_surfaceCaps;
  const auto& presentModes = physDevice.m_presentModes;

  u32 numImages = ChooseNumImages(surfaceCaps);
  VkPresentModeKHR presentMode = ChoosePresentMode(presentModes);
  VkExtent2D swapchainExtent = ChooseSwapExtent(surfaceCaps, windowExtent);

  VkImageUsageFlags imageUsage =
    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
    VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
    VK_IMAGE_USAGE_TRANSFER_DST_BIT;

  // NOTE: OGLDEV note:
  // Temporary workaround to allow a compute shader to render directly into the swapchain image.
  // This is not a good idea in general, but it works for this tutorial.
  if (disableSRGB) {
    m_swapchainSurfaceFormat.format = VK_FORMAT_R8G8B8A8_UNORM; // Supposed to be BGRA (compute shader layout requires it to be rgba)
    m_swapchainSurfaceFormat.colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    imageUsage |= VK_IMAGE_USAGE_STORAGE_BIT;
  } else {
    m_swapchainSurfaceFormat = ChooseSurfaceFormatAndColorSpace(physDevice.m_surfaceFormats);
  }

  VkSwapchainCreateInfoKHR swapchainCreateInfo{
    .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
    .pNext = nullptr,
    .flags = 0,
    .surface = m_surface,
    .minImageCount = numImages,
    .imageFormat = m_swapchainSurfaceFormat.format,
    .imageColorSpace = m_swapchainSurfaceFormat.colorSpace,
    .imageExtent = swapchainExtent,
    .imageArrayLayers = 1,
    .imageUsage = imageUsage,
    .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
    .queueFamilyIndexCount = 1,
    .pQueueFamilyIndices = &m_queueFamily,
    .preTransform = surfaceCaps.currentTransform,
    .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
    .presentMode = presentMode,
    .clipped = VK_TRUE,
    .oldSwapchain = VK_NULL_HANDLE,
  };

  VkResult res = vkCreateSwapchainKHR(m_device, &swapchainCreateInfo, nullptr, &m_swapchain);
  CHECK_VK_RESULT(res, "vkCreateSwapchainKHR");
  dprint("Created swapchain");

  u32 numSwapchainImaages = 0;
  res = vkGetSwapchainImagesKHR(m_device, m_swapchain, &numSwapchainImaages, nullptr);
  CHECK_VK_RESULT(res, "vkGetSwapchainImagesKHR (1)");
  assert(numImages == numSwapchainImaages);
  dprint("Num images: [{}]", numSwapchainImaages);

  m_swapchainImages.resize(numSwapchainImaages);
  std::vector<VkImage> images(numSwapchainImaages);

  res = vkGetSwapchainImagesKHR(m_device, m_swapchain, &numSwapchainImaages, images.data());
  CHECK_VK_RESULT(res, "vkGetSwapchainImagesKHR (2)");

  for (u32 i = 0; i < numSwapchainImaages; i++) {
    m_swapchainImages[i].initBaseImage(VK_IMAGE_LAYOUT_UNDEFINED, m_swapchainSurfaceFormat.format, true);
    m_swapchainImages[i].m_image = images[i];
    m_swapchainImages[i].m_imageView = wrappers::createImageView(m_device, images[i], m_swapchainSurfaceFormat.format, VK_IMAGE_ASPECT_COLOR_BIT, 1, false);
    dbgSetObjectName(m_swapchainImages[i].m_image, std::format("Swapchain image {}", i).c_str());
  }
}

void VulkanCore::createCommandBufferPool() {
  VkCommandPoolCreateInfo cmdPoolCreateInfo{
    .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
    .pNext = nullptr,
    .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
    .queueFamilyIndex = m_queueFamily
  };

  VkResult res = vkCreateCommandPool(m_device, &cmdPoolCreateInfo, nullptr, &m_cmdBufPool);
  CHECK_VK_RESULT(res, "vkCreateCommandPool");
  dprint("Created command buffer pool");
}

void VulkanCore::createQueue() {
  m_queue.init(m_device, m_swapchain, m_queueFamily, 0, getNumImages());
}

void VulkanCore::createDepthResources() {
  m_depthImages.resize(getNumImages(), this);

  VkExtent2D windowExtent = utils::GetWindowExtent(m_window);
  VkExtent3D depthExtent{.width = windowExtent.width, .height = windowExtent.height, .depth = 1};

  VkFormat depthFormat = m_physDevices.selected().m_depthFormat;
  VkImageUsageFlagBits usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
  VkMemoryPropertyFlagBits propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  VkImageLayout oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  VkImageLayout newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
  u32 mipLevels = 1;

  for (VulkanTexture& tex : m_depthImages) {
    createImage(&tex, depthExtent, depthFormat, usage, propertyFlags, mipLevels, false);
    transitionImageLayout(&tex, depthFormat, 1, mipLevels, oldLayout, newLayout);
    tex.m_imageView = wrappers::createImageView(m_device, tex.m_image, depthFormat, VK_IMAGE_ASPECT_DEPTH_BIT, mipLevels, false);
  }
}

void VulkanCore::destroyDepthResources() {
  for (VulkanTexture& img : m_depthImages)
    img.destroy();
  dprint("Destroyed depth resources");
}

void VulkanCore::destroyQueue() {
  m_queue.destroy();
  dprint("Destroyed queue");
}

void VulkanCore::destroyCommandBufferPool() {
  vkDestroyCommandPool(m_device, m_cmdBufPool, nullptr);
  dprint("Destroyed command buffer pool");
}

void VulkanCore::destroySwapchain() {
  for (auto& image : m_swapchainImages)
    image.destroy(m_device);
  vkDestroySwapchainKHR(m_device, m_swapchain, nullptr);
  dprint("Destroyed image views and swapchain");
}

void VulkanCore::destroyLogicalDevice() {
  vkDestroyDevice(m_device, nullptr);
  dprint("Destroyed Logical device");
}

void VulkanCore::destroySurface() {
  auto func = (PFN_vkDestroySurfaceKHR)vkGetInstanceProcAddr(m_instance, "vkDestroySurfaceKHR");
  if (!func)
    error("[VulkanCore::destroySurface] Can't find address of the function");

  func(m_instance, m_surface, nullptr); // Or vkDestroySurfaceKHR(instance, surface, nullptr);
  dprint("Destroyed GLFW window surface");
}

void VulkanCore::destroyDebugMessageCallback() {
  if constexpr (!enableValidationLayers)
    return;

  auto func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(m_instance, "vkDestroyDebugUtilsMessengerEXT");
  if (!func)
    error("[VulkanCore::destroyDebugMessageCallback] Can't find address of the function");

  func(m_instance, m_debugMessenger, nullptr);
  dprint("Destroyed message callback");
}

void VulkanCore::destroyInstance() {
  vkDestroyInstance(m_instance, nullptr);
  dprint("Destroyed Vulkan instance");
}

void VulkanCore::submitCopyCommand() {
  m_queue.submitSync(m_copyCmdBuf);
  m_queue.waitIdle();
}

void VulkanCore::copyBufferToBuffer(VkBuffer src, VkBuffer dst, VkDeviceSize size) {
  wrappers::beginCommandBuffer(m_copyCmdBuf, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

  VkBufferCopy bufferCopy{
    .srcOffset = 0,
    .dstOffset = 0,
    .size = size,
  };

  vkCmdCopyBuffer(m_copyCmdBuf, src, dst, 1, &bufferCopy);

  wrappers::endCommandBuffer(m_copyCmdBuf);
  submitCopyCommand();
}

void VulkanCore::copyBufferToImage(VkBuffer src, VkImage dst, VkExtent3D imgExtent, VkDeviceSize layerSize, u32 layerCount) {
  wrappers::beginCommandBuffer(m_copyCmdBuf, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

  std::vector<VkBufferImageCopy> bufferImageCopys(layerCount);

  for (u32 i = 0; i < layerCount; i++) {
    bufferImageCopys[i] = {
      .bufferOffset = i * layerSize,
      .bufferRowLength = 0,
      .bufferImageHeight = 0,
      .imageSubresource = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .mipLevel = 0,
        .baseArrayLayer = i,
        .layerCount = 1,
      },
      .imageOffset = {},
      .imageExtent = imgExtent,
    };
  }

  vkCmdCopyBufferToImage(m_copyCmdBuf, src, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<u32>(bufferImageCopys.size()), bufferImageCopys.data());

  wrappers::endCommandBuffer(m_copyCmdBuf);
  submitCopyCommand();
}

void VulkanCore::transitionImageLayout(
  VulkanTexture* tex,
  VkFormat format,
  u32 layerCount,
  u32 mipLevels,
  VkImageLayout oldLayout,
  VkImageLayout newLayout
) {
  wrappers::beginCommandBuffer(m_copyCmdBuf, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
  wrappers::imageMemBarrier(m_copyCmdBuf, tex->m_image, format, layerCount, mipLevels, 0, oldLayout, newLayout);
  wrappers::endCommandBuffer(m_copyCmdBuf);
  submitCopyCommand();
}

void VulkanCore::generateMipmaps(
  VkImage image,
  VkExtent3D extent,
  VkFormat format,
  u32 layerCount,
  u32 mipLevels
) {
  wrappers::beginCommandBuffer(m_copyCmdBuf, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

  s32 srcMipWidth = extent.width;
  s32 srcMipHeight = extent.height;
  VkImageLayout oldLayout, newLayout;

  for (u32 i = 1; i < mipLevels; i++) {
    oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    wrappers::imageMemBarrier(m_copyCmdBuf, image, format, layerCount, 1, i - 1, oldLayout, newLayout);

    s32 dstMipWidth  = srcMipWidth  > 1 ? srcMipWidth  >> 1 : 1;
    s32 dstMipHeight = srcMipHeight > 1 ? srcMipHeight >> 1 : 1;

    VkImageBlit blit{
      .srcSubresource = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .mipLevel = i - 1,
        .baseArrayLayer = 0,
        .layerCount = 1,
      },
      .srcOffsets = {
        {0, 0, 0},                     // Minimum offset (0, 0, 0)
        {srcMipWidth, srcMipHeight, 1} // Maximum offset
      },
      .dstSubresource = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .mipLevel = i,
        .baseArrayLayer = 0,
        .layerCount = 1,
      },
      .dstOffsets = {
        {0, 0, 0},                     // Minimum offset (0, 0, 0)
        {dstMipWidth, dstMipHeight, 1} // Maximum offset
      },
    };

    vkCmdBlitImage(
      m_copyCmdBuf,
      image,
      VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, // just use [oldLayout] ?
      image,
      VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, // just use [newLayout] ?
      1,
      &blit,
      VK_FILTER_LINEAR
    );

    oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    wrappers::imageMemBarrier(m_copyCmdBuf, image, format, layerCount, 1, i - 1, oldLayout, newLayout);

    srcMipWidth = dstMipWidth;
    srcMipHeight = dstMipHeight;
  }

  oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  wrappers::imageMemBarrier(m_copyCmdBuf, image, format, layerCount, 1, mipLevels - 1, oldLayout, newLayout);

  wrappers::endCommandBuffer(m_copyCmdBuf);
  submitCopyCommand();
}

u32 VulkanCore::calcNumMipLevels(VkFormat format, VkExtent3D extent) {
  VkFormatProperties formatProps = m_physDevices.selected().getFormatProperties(format);
  u32 mipLevels = 1;

  if (formatProps.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)
    mipLevels = static_cast<u32>(std::floor(std::log2(std::max(extent.width, extent.height))) + 1);
  else
    warning("[VulkanCore::calcNumMipLevels] Format [{}] doesn't support linear filtering, so no mipmaps will be generated", (s32)format);

  return mipLevels;
}

u32 VulkanCore::createTextureImageFromData(
  VulkanTexture* tex,
  const void* pixels,
  VkExtent3D extent,
  VkFormat format,
  bool isCubemap
) {
  auto usage = (VkImageUsageFlagBits)(VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                                      VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                      VK_IMAGE_USAGE_SAMPLED_BIT);

  VkMemoryPropertyFlagBits propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  u32 mipLevels = calcNumMipLevels(format, extent);

  createImage(tex, extent, format, usage, propertyFlags, mipLevels, isCubemap);
  updateTextureImage(tex, extent, format, pixels, mipLevels, isCubemap);

  return mipLevels;
}

void VulkanCore::createImage(
  VulkanTexture* tex,
  VkExtent3D extent,
  VkFormat format,
  VkImageUsageFlags usage,
  VkMemoryPropertyFlagBits propertyFlags,
  u32 mipLevels,
  bool isCubemap
) {
  VkImageCreateInfo imgInfo{
    .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
    .pNext = nullptr,
    .flags = isCubemap ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : (VkImageCreateFlagBits)0,
    .imageType = VK_IMAGE_TYPE_2D,
    .format = format,
    .extent = extent,
    .mipLevels = mipLevels,
    .arrayLayers = isCubemap ? 6u : 1u,
    .samples = VK_SAMPLE_COUNT_1_BIT,
    .tiling = VK_IMAGE_TILING_OPTIMAL,
    .usage = usage,
    .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    .queueFamilyIndexCount = 0,
    .pQueueFamilyIndices = nullptr,
    .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
  };

  // Step 1: create the image object
  VkResult res = vkCreateImage(m_device, &imgInfo, nullptr, &tex->m_image);
  CHECK_VK_RESULT(res, "vkCreateImage");

  // Step 2: get the buffer memory requirements
  VkMemoryRequirements memReqs{};
  vkGetImageMemoryRequirements(m_device, tex->m_image, &memReqs);

  // Step 3: get the memory type index
  u32 memTypeIndex = utils::GetMemoryTypeIndex(m_physDevices.selected().m_memProps, memReqs.memoryTypeBits, propertyFlags);

  // Step 4: allocate memory
  VkMemoryAllocateInfo memAllocInfo{
    .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
    .pNext = nullptr,
    .allocationSize = memReqs.size,
    .memoryTypeIndex = memTypeIndex,
  };
  res = vkAllocateMemory(m_device, &memAllocInfo, nullptr, &tex->m_mem);
  CHECK_VK_RESULT(res, "vkAllocateMemory");

  // Step 5: bind memory
  res = vkBindImageMemory(m_device, tex->m_image, tex->m_mem, 0);
  CHECK_VK_RESULT(res, "vkBindImageMemory");

  dbgSetObjectName(tex->m_image, tex->m_dbgName.c_str());
}

void VulkanCore::updateTextureImage(
  VulkanTexture* tex,
  VkExtent3D extent,
  VkFormat format,
  const void* pixels,
  u32 mipLevels,
  bool isCubemap
) {
  u32 bytesPerPixel = utils::GetBytesPerTexFormat(format);
  u32 layerCount = isCubemap ? 6u : 1u;
  VkDeviceSize layerSize = extent.width * extent.height * bytesPerPixel;
  VkDeviceSize imageSize = layerSize * layerCount;

  VkBufferUsageFlags usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  VkMemoryPropertyFlags properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

  auto stagingTex = VulkanBufferAndMemory::createBuffer(m_device, m_physDevices.selected().m_memProps, imageSize, usage, properties);
  stagingTex.update(m_device, pixels, imageSize);

  // 1. Transition the ENTIRE image (all layers, all mip levels) to TRANSFER_DST_OPTIMAL.
  // This prepares Mip 0 to recieve the copy and higher mip to be written to during vkCmdBlitImage.
  transitionImageLayout(tex, format, layerCount, mipLevels, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

  // 2. Copy the stagin buffer into Mip Level 0 ONLY.
  // Inside [copyBufferToImage], ensure the VkBufferImageCopy subresource has mipLevel = 0.
  copyBufferToImage(stagingTex.m_buffer, tex->m_image, extent, layerSize, layerCount);

  // 3. Generate mips. This will sequentially move mips to TRANSFER_SRC_OPTIMAL and finally to SHADER_READ_ONLY_OPTIMAL.
  if (mipLevels > 1)
    generateMipmaps(tex->m_image, extent, format, layerCount, mipLevels);
  else
    transitionImageLayout(tex, format, layerCount, mipLevels, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

  stagingTex.destroy(m_device);
}

} // namespace lve

