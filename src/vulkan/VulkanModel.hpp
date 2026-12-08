#pragma once

#include "VulkanBufferAndMemory.hpp"
#include "VulkanGraphicsPipeline2.hpp"
#include "VulkanGraphicsPipeline3.hpp"
#include "VulkanGraphicsPipeline4.hpp"
#include "model_desc.hpp"
#include "VulkanTexture.hpp"
#include "../model/CoreModel.hpp"

namespace lve {

class VulkanCore;

class VulkanModel : public CoreModel {
public:
	VulkanModel() = default;

	void init(VulkanCore* core, bool isDescriptorIndexing);

	void createDescriptorSets(VulkanGraphicsPipeline2& pipeline);
	void createDescriptorSets(VulkanGraphicsPipeline3& pipeline);
	void createDescriptorSets(VulkanGraphicsPipeline4& pipeline);

	void recordCommandBuffer(VkCommandBuffer cmdBuf, VulkanGraphicsPipeline2& pipeline, u32 imageIndex);
	void recordCommandBuffer(VkCommandBuffer cmdBuf, VulkanGraphicsPipeline3& pipeline, u32 imageIndex);
	void recordCommandBuffer(VkCommandBuffer cmdBuf, VulkanGraphicsPipeline4& pipeline, u32 imageIndex);
	void recordCommandBufferIndirect(VkCommandBuffer cmdBuf, VkPipelineLayout pipelineLayout, u32 imageIndex);
	void recordCommandBufferIndirect(VkCommandBuffer cmdBuf);

  u32 getNumMeshes() const;
  const std::vector<mat4>& getTransformations() const;

	void updateModelDesc(ModelDesc& md);
	void update(u32 imageIndex, const mat4& transformation);

	const VulkanBufferAndMemory* getVB() const;
	const VulkanBufferAndMemory* getIB() const;

	void destroy();

private:
	VulkanCore* m_core = NULL;
  bool m_isDescriptorIndexing{};

	VulkanBufferAndMemory m_vb;
	VulkanBufferAndMemory m_ib;
	VulkanBufferAndMemory m_metaData;
	VulkanBufferAndMemory m_indirectBuffer;
	std::vector<VulkanBufferAndMemory> m_uniformBuffers;
	std::vector<std::vector<VkDescriptorSet>> m_descriptorSets;
  VkDescriptorSet m_textureDescriptorSet = VK_NULL_HANDLE;
	size_t m_vertexSize = 0;	// sizeof(Vertex) OR sizeof(SkinnedVertex)
	std::vector<VulkanTexture*> m_materialsVulkanTextures;
	std::vector<mat4> m_transformations;

	struct VulkanMeshEntry {
		size_t vertexBufferOffset = 0;
		size_t vertexBufferRange = 0;
		size_t indexBufferOffset = 0;
		size_t indexBufferRange = 0;
	};

	std::vector<VulkanMeshEntry> m_alignedMeshes;

private:
  Texture* allocateTexture2D(std::string name) override;
  void populateBuffers(std::vector<Vertex>& vertices, std::vector<u32>& indices) override;
  void afterLoad() override;

  void updateAlignedMeshesArray();
  void createBuffers(std::vector<Vertex>& vertices, std::vector<u32>& indices);
  void createMetadataBuffer();
  void createIndirectBuffer();
};

} // namespace lve

