#include "VulkanModel.hpp"

#include "VulkanCore.hpp"

namespace lve {

namespace {

size_t AlignUpToMultiple(size_t size, size_t alignment) {
  return ((size + alignment - 1) / alignment) * alignment;
}

} // namespace

#define UNIFORM_BUFFER_SIZE sizeof(glm::mat4)

VulkanModel::VulkanModel(bool isDescriptorIndexing) : m_isDescriptorIndexing(isDescriptorIndexing) {}

void VulkanModel::init(VulkanCore* core) { m_core = core; }

void VulkanModel::createDescriptorSets(VulkanGraphicsPipeline2& pipeline) {
	u32 numSubmeshes = m_meshes.size();
	pipeline.allocateDescriptorSets(numSubmeshes, m_descriptorSets);

	ModelDesc md;

	updateModelDesc(md);

	pipeline.updateDescriptorSets(md, m_descriptorSets);
}

void VulkanModel::createDescriptorSets(VulkanGraphicsPipeline3& pipeline) {
	u32 numSubmeshes = m_meshes.size();
	pipeline.allocateDescriptorSets(numSubmeshes, m_descriptorSets, m_textureDescriptorSet);

	ModelDesc md;

	updateModelDesc(md);

	pipeline.updateDescriptorSets(md, m_descriptorSets, m_textureDescriptorSet);
}

void VulkanModel::recordCommandBuffer(VkCommandBuffer cmdBuf, VulkanGraphicsPipeline2& pipeline, u32 imageIndex) {
	u32 instanceCount = 1;
	u32 firstInstance = 0;
	u32 baseVertex = 0;

	for (u32 submeshIndex = 0; submeshIndex < m_meshes.size(); submeshIndex++) {
		vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS,
								pipeline.getPipelineLayout(),
								0,  // firstSet
								1,  // descriptorSetCount
								&m_descriptorSets[imageIndex][submeshIndex],
								0,	// dynamicOffsetCount
								NULL);	// pDynamicOffsets

		vkCmdDraw(cmdBuf, m_meshes[submeshIndex].numIndices, instanceCount, baseVertex, firstInstance);
	}
}

void VulkanModel::recordCommandBuffer(VkCommandBuffer cmdBuf, VulkanGraphicsPipeline3& pipeline, u32 imageIndex) {
	u32 instanceCount = 1;
	u32 baseVertex = 0;

  vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS,
              pipeline.getPipelineLayout(),
              1,     // firstSet
              1,     // descriptorSetCount
              &m_textureDescriptorSet,
              0,	   // dynamicOffsetCount
              NULL); // pDynamicOffsets

	for (u32 submeshIndex = 0; submeshIndex < m_meshes.size(); submeshIndex++) {
		vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS,
								pipeline.getPipelineLayout(),
								0,     // firstSet
								1,     // descriptorSetCount
								&m_descriptorSets[imageIndex][submeshIndex],
								0,	   // dynamicOffsetCount
								NULL); // pDynamicOffsets

		vkCmdDraw(cmdBuf, m_meshes[submeshIndex].numIndices, instanceCount, baseVertex, submeshIndex);
	}
}

void VulkanModel::createBuffers(std::vector<Vertex>& vertices, std::vector<u32>& indices) {
  size_t numSubmeshes = m_alignedMeshes.size();
  size_t vertexBufferSize = m_alignedMeshes.back().vertexBufferOffset + m_alignedMeshes.back().vertexBufferRange;
  size_t indexBufferSize = m_alignedMeshes.back().indexBufferOffset + m_alignedMeshes.back().indexBufferRange;

  auto* alignedVertices = (char*)malloc(vertexBufferSize);
  auto* alignedIndices = (char*)malloc(indexBufferSize);
  auto* srcVertices = (char*)vertices.data();
  auto* srcIndices = (char*)indices.data();

	for (u32 submeshIndex = 0; submeshIndex < numSubmeshes; submeshIndex++) {
    size_t srcOffset = m_meshes[submeshIndex].baseVertex * m_vertexSize;
    char* src = srcVertices + srcOffset;
    char* dst = alignedVertices + m_alignedMeshes[submeshIndex].vertexBufferOffset;
    size_t size = m_alignedMeshes[submeshIndex].vertexBufferRange;
    memcpy(dst, src, size);

    srcOffset = m_meshes[submeshIndex].baseIndex * sizeof(u32);
    src = srcIndices + srcOffset;
    dst = alignedIndices + m_alignedMeshes[submeshIndex].indexBufferOffset;
    size = m_alignedMeshes[submeshIndex].indexBufferRange;
    memcpy(dst, src, size);
  }

	m_vb = m_core->createVertexBuffer(alignedVertices, vertexBufferSize);
	m_ib = m_core->createVertexBuffer(alignedIndices, indexBufferSize);

	m_core->createUniformBuffers(m_uniformBuffers, UNIFORM_BUFFER_SIZE * m_meshes.size());

  free(alignedVertices);
  free(alignedIndices);
}

void VulkanModel::createMetadata() {
  if (!m_isDescriptorIndexing)
    return;

  struct MetaData {
    int materialIndex = 0;
    u32 baseIndex = 0;
    u32 numIndices = 0;
    u32 baseVertex = 0;
  };
  static_assert(sizeof(MetaData) % 16 == 0);

  u32 numSubmeshes = m_alignedMeshes.size();
  std::vector<MetaData> metaDatas(numSubmeshes);

  for (u32 i = 0; i < numSubmeshes; i++) {
    metaDatas[i].materialIndex = m_meshes[i].materialIndex;
    metaDatas[i].baseIndex = m_meshes[i].baseIndex;
    metaDatas[i].numIndices = m_meshes[i].numIndices;
    metaDatas[i].baseVertex = m_meshes[i].baseVertex;
  }

  m_metaData = m_core->createSSBO(metaDatas.data(), metaDatas.size() * sizeof(MetaData));
}

void VulkanModel::update(u32 imageIndex, const mat4& transformation) {
	std::vector<mat4> transformations(m_meshes.size());

	for (u32 submeshIndex = 0; submeshIndex < transformations.size(); submeshIndex++) {
		mat4 meshTransform = m_meshes[submeshIndex].trans;
		meshTransform = transpose(meshTransform);
		transformations[submeshIndex] = transformation * meshTransform;
	}

	m_uniformBuffers[imageIndex].update(m_core->getDevice(), transformations.data(), sizeof(mat4));
}

const VulkanBufferAndMemory* VulkanModel::getVB() const { return &m_vb; }
const VulkanBufferAndMemory* VulkanModel::getIB() const { return &m_ib; }

void VulkanModel::destroy() {
	m_vb.destroy(m_core->getDevice());
	m_ib.destroy(m_core->getDevice());
	m_metaData.destroy(m_core->getDevice());

	for (VulkanBufferAndMemory& ubo : m_uniformBuffers)
		ubo.destroy(m_core->getDevice());
}

Texture* VulkanModel::allocateTexture2D() {
  return new VulkanTexture(m_core);
}

void VulkanModel::populateBuffers(std::vector<Vertex>& vertices, std::vector<u32>& indices) {
  dprint("Populating buffers with [{}] vertices and [{}] indices", vertices.size(), indices.size());

  m_vertexSize = sizeof(Vertex);
  updateAlignedMeshesArray();
  createBuffers(vertices, indices);
  createMetadata();
}

void VulkanModel::updateAlignedMeshesArray() {
	VkDeviceSize alignment = m_core->getPhysicalDeviceLimits().minStorageBufferOffsetAlignment;

	size_t numSubmeshes = m_meshes.size();

	m_alignedMeshes.resize(numSubmeshes);

	size_t baseVertexOffset = 0;
	size_t baseIndexOffset = 0;

	for (u32 submeshIndex = 0; submeshIndex < numSubmeshes; submeshIndex++) {
		m_alignedMeshes[submeshIndex].vertexBufferOffset = baseVertexOffset;
		m_alignedMeshes[submeshIndex].vertexBufferRange = m_meshes[submeshIndex].numVertices * m_vertexSize;

		baseVertexOffset += m_alignedMeshes[submeshIndex].vertexBufferRange;
		baseVertexOffset = AlignUpToMultiple(baseVertexOffset, alignment);

		m_alignedMeshes[submeshIndex].indexBufferOffset = baseIndexOffset;
		m_alignedMeshes[submeshIndex].indexBufferRange = m_meshes[submeshIndex].numIndices * sizeof(u32);

		baseIndexOffset += m_alignedMeshes[submeshIndex].indexBufferRange;
		baseIndexOffset = AlignUpToMultiple(baseIndexOffset, alignment);
	}
}

void VulkanModel::updateModelDesc(ModelDesc& md) {
  using enum CoreMaterial::TextureType;

  md.m_vb = m_vb.m_buffer;
  md.m_ib = m_ib.m_buffer;
  md.m_metaData = m_metaData.m_buffer;
	md.m_uniforms.resize(m_core->getNumImages());

	for (u32 imageIndex = 0; imageIndex < m_core->getNumImages(); imageIndex++)
    md.m_uniforms[imageIndex] = m_uniformBuffers[imageIndex].m_buffer;

  if (m_isDescriptorIndexing) {
    md.m_materials.resize(m_materials.size());

    for (size_t i = 0; i < m_materials.size(); i++) {
      if (m_materials[i].textures[TextureType_Base]) {
        auto* diffuseTex = static_cast<VulkanTexture*>(m_materials[i].textures[TextureType_Base]);
        assert(diffuseTex->m_core);

        md.m_materials[i].m_sampler = diffuseTex->m_sampler;
        md.m_materials[i].m_imageView = diffuseTex->m_imageView;
      } else {
        error("No diffuse texture in material [{}]", i);
      }
    }
  } else {
    md.m_materials.resize(m_meshes.size());
  }

	md.m_ranges.resize(m_meshes.size());

	u32 numSubmeshes = m_meshes.size();

	for (u32 submeshIndex = 0; submeshIndex < numSubmeshes; submeshIndex++) {
    if (!m_isDescriptorIndexing) {
      int materialIndex = m_meshes[submeshIndex].materialIndex;

      if (materialIndex >= 0 && m_materials[materialIndex].textures[TextureType_Base]) {
        auto* diffuseTex = (VulkanTexture*)m_materials[materialIndex].textures[TextureType_Base];
        md.m_materials[submeshIndex].m_sampler = diffuseTex->m_sampler;
        md.m_materials[submeshIndex].m_imageView = diffuseTex->m_imageView;
      } else {
        error("No diffuse texture in material [{}]", materialIndex);
      }
    }

		md.m_ranges[submeshIndex].m_vbRange = {
      .m_offset = m_alignedMeshes[submeshIndex].vertexBufferOffset,
      .m_range = m_alignedMeshes[submeshIndex].vertexBufferRange,
    };

		md.m_ranges[submeshIndex].m_ibRange = {
      .m_offset = m_alignedMeshes[submeshIndex].indexBufferOffset,
      .m_range = m_alignedMeshes[submeshIndex].indexBufferRange,
    };

		md.m_ranges[submeshIndex].m_uniformRange = {
      .m_offset = submeshIndex * UNIFORM_BUFFER_SIZE,
      .m_range = UNIFORM_BUFFER_SIZE,
    };
	}
}

} // namespace lve

