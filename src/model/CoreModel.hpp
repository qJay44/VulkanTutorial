#pragma once

#include "CoreMaterial.hpp"

class CoreModel {
public:
  struct Vertex {
    vec3 position;
    vec2 texCoords;
    vec3 normal;
    vec3 tangent;
    vec3 bitangent;
    vec4 color;
  };

  struct BasicMeshEntry {
    u32 numIndices = 0;
    u32 numVertices = 0;
    u32 baseVertex = 0;
    u32 baseIndex = 0;
    u32 validFaces = 0;
    int materialIndex = -1;
    mat4 trans{1.f};
  };

  CoreModel();
  ~CoreModel();

  void loadAssimp(const fspath& path);

protected:
  std::vector<BasicMeshEntry> m_meshes;
  std::vector<CoreMaterial> m_materials;
  vec3 m_maxPos{-FLT_MAX};
  vec3 m_minPos{FLT_MAX};

protected:
  [[nodiscard]] virtual Texture* allocateTexture2D(std::string name) = 0;
  virtual void populateBuffers(std::vector<Vertex>& vertices, std::vector<u32>& indices) = 0;
  virtual void afterLoad() = 0;

private:
  static Texture* m_fallbackTexture;

  const struct aiScene* m_scene;
  std::unordered_map<std::string, u32> m_meshNameToMeshIndex;

private:
  void processData(const fspath& path);
  void writeMeshData(u32& numVertices, u32& numIndices);
  void writeVerticesAndIndicesData(u32 numVertices, u32 numIndices);
  void writeMaterialsData(const fspath& path);
  void writeMeshTransformations(const struct aiNode* node, mat4 parentTransformation);

  void loadTextures                 (const fspath& texturesDir, u32 materialIndex);
  void loadDiffuseTexture           (const fspath& texturesDir, u32 materialIndex);
  void loadSpecularTexture          (const fspath& texturesDir, u32 materialIndex);
  void loadNormalTexture            (const fspath& texturesDir, u32 materialIndex);
  void loadMetalnessTexture         (const fspath& texturesDir, u32 materialIndex);
  void loadEmissiveTexture          (const fspath& texturesDir, u32 materialIndex);
  void loadEmissiveColorTexture     (const fspath& texturesDir, u32 materialIndex);
  void loadNormalCameraTexture      (const fspath& texturesDir, u32 materialIndex);
  void loadRoughnessTexture         (const fspath& texturesDir, u32 materialIndex);
  void loadAmbientOcclusionTexture  (const fspath& texturesDir, u32 materialIndex);
  void loadClearCoatTexture         (const fspath& texturesDir, u32 materialIndex);
  void loadClearCoatRoughnessTexture(const fspath& texturesDir, u32 materialIndex);
  void loadClearCoatNormalTexture   (const fspath& texturesDir, u32 materialIndex);


  void loadTexture(
    const fspath& texturesDir,
    const struct aiMaterial* sceneMaterial,
    CoreMaterial& myMaterial,
    int assimpTypeDacayed,
    int assimpTexIdx,
    CoreMaterial::TextureType myTexType
  );
  void loadTextureEmbedded(const struct aiTexture* assimpTex, Texture* myTex, bool isSRGB);
  void loadTextureFromFile(const fspath& path, Texture* myTex, bool isSRGB);

  void loadColors(u32 materialIndex);
};

