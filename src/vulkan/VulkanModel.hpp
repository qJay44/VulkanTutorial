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
	VulkanModel(bool isDescriptorIndexing);

	void init(VulkanCore* core);

	void createDescriptorSets(VulkanGraphicsPipeline2& pipeline);
	void createDescriptorSets(VulkanGraphicsPipeline3& pipeline);
	void createDescriptorSets(VulkanGraphicsPipeline4& pipeline);

	void recordCommandBuffer(VkCommandBuffer cmdBuf, VulkanGraphicsPipeline2& pipeline, u32 imageIndex);
	void recordCommandBuffer(VkCommandBuffer cmdBuf, VulkanGraphicsPipeline3& pipeline, u32 imageIndex);
	void recordCommandBuffer(VkCommandBuffer cmdBuf, VulkanGraphicsPipeline4& pipeline, u32 imageIndex);

	void update(u32 imageIndex, const mat4& transformation);

	const VulkanBufferAndMemory* getVB() const;
	const VulkanBufferAndMemory* getIB() const;

	void destroy();

private:
	VulkanCore* m_core = NULL;

	VulkanBufferAndMemory m_vb;
	VulkanBufferAndMemory m_ib;
	VulkanBufferAndMemory m_metaData;
	VulkanBufferAndMemory m_indirectBuffer;
	std::vector<VulkanBufferAndMemory> m_uniformBuffers;
	std::vector<std::vector<VkDescriptorSet>> m_descriptorSets;
  VkDescriptorSet m_textureDescriptorSet = VK_NULL_HANDLE;
	size_t m_vertexSize = 0;	// sizeof(Vertex) OR sizeof(SkinnedVertex)
  bool m_isDescriptorIndexing;
	std::vector<VulkanTexture*> m_materialsVulkanTextures;

	struct VulkanMeshEntry {
		size_t vertexBufferOffset = 0;
		size_t vertexBufferRange = 0;
		size_t indexBufferOffset = 0;
		size_t indexBufferRange = 0;
	};

	std::vector<VulkanMeshEntry> m_alignedMeshes;

private:
  Texture* allocateTexture2D() override;
  void populateBuffers(std::vector<Vertex>& vertices, std::vector<u32>& indices) override;

  void updateAlignedMeshesArray();
  void createBuffers(std::vector<Vertex>& vertices, std::vector<u32>& indices);
  void createMetadataBuffer();
  void createIndirectBuffer();

	void updateModelDesc(ModelDesc& md);
};

} // namespace lve

