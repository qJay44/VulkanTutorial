#include "CoreModel.hpp"

#include <assimp/material.h>
#include <assimp/texture.h>
#include <assimp/scene.h>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/DefaultLogger.hpp>
#include <assimp/GltfMaterial.h>

#include "utils/clrp.hpp"

namespace {

// TODO: Actually sucks, because formats like "assimpLogger->error("Unexpected shading model [", shadingModel, ']');"
class CustomLogger : public Assimp::Logger {
public:
  bool attachStream(Assimp::LogStream* pStream, u32 severity) override { (void)pStream; (void)severity; return true; }
  bool detachStream(Assimp::LogStream* pStream, u32 severity) override { (void)pStream; (void)severity; return true; }

protected:
  clrp::clrp_t clrpDebug = { .fg = clrp::FG::CYAN };
  clrp::clrp_t clrpInfo  = { .fg = clrp::FG::DEFAULT };
  clrp::clrp_t clrpWarn  = { .fg = clrp::FG::YELLOW };
  clrp::clrp_t clrpError = { .fg = clrp::FG::RED };

protected:
  void OnVerboseDebug(const char* message) override {
    puts(clrp::format(std::format("[ASSIMP VERBOSE] {}", message), clrpInfo).c_str());
  }

  void OnDebug(const char* message) override {
    puts(clrp::format(std::format("[ASSIMP DEBUG] {}", message), clrpDebug).c_str());
  }

  void OnInfo(const char* message) override {
    puts(clrp::format(std::format("[ASSIMP INFO] {}", message), clrpInfo).c_str());
  }

  void OnWarn(const char* message) override {
    puts(clrp::format(std::format("[ASSIMP WARNING] {}", message), clrpWarn).c_str());
  }

  void OnError(const char* message) override {
    puts(clrp::format(std::format("[ASSIMP ERROR] {}", message), clrpError).c_str());
  }
};

CustomLogger* assimpLogger{};

vec4 ToGLM(const aiColor4D& aiVec) {
  return vec4{
    aiVec.r,
    aiVec.g,
    aiVec.g,
    aiVec.a,
  };
}

vec3 ToGLM(const aiVector3D& aiVec) {
  return vec3{
    aiVec.x,
    aiVec.y,
    aiVec.z,
  };
}

mat4 ToGLM(const aiMatrix4x4& aiMat) {
  mat4 m;

  m[0][0] = aiMat.a1; m[1][0] = aiMat.a2; m[2][0] = aiMat.a3; m[3][0] = aiMat.a4;
  m[0][1] = aiMat.b1; m[1][1] = aiMat.b2; m[2][1] = aiMat.b3; m[3][1] = aiMat.b4;
  m[0][2] = aiMat.c1; m[1][2] = aiMat.c2; m[2][2] = aiMat.c3; m[3][2] = aiMat.c4;
  m[0][3] = aiMat.d1; m[1][3] = aiMat.d2; m[2][3] = aiMat.d3; m[3][3] = aiMat.d4;

  return m;
}

u32 CountValidFaces(const aiMesh& mesh) {
  u32 numValidFaces = 0;

  for (u32 i = 0; i < mesh.mNumFaces; i++)
    if (mesh.mFaces[i].mNumIndices == 3)
      numValidFaces++;

  return numValidFaces;
}

void setMaterialType(CoreMaterial& myMaterial, const aiMaterial* sceneMaterial) {
  int shadingModel = 0;
  if (sceneMaterial->Get(AI_MATKEY_SHADING_MODEL, shadingModel) != AI_SUCCESS)
    assimpLogger->error("Cannot get shading model");

  using enum CoreMaterial::MaterialType;

  // ? mode model ?
  switch (shadingModel) {
    case aiShadingMode_Unlit:
      myMaterial.m_materialTypes = MaterialType_Unlit;
      assimpLogger->info("Shading model: Unlit");
      break;
    case aiShadingMode_PBR_BRDF: {
      myMaterial.m_isPBR = true;
      assimpLogger->info("Shading model: PBR BRDf");

      float factor = 0;
      if (sceneMaterial->Get(AI_MATKEY_METALLIC_FACTOR, factor) == AI_SUCCESS)
        myMaterial.m_materialTypes = MaterialType_MetallicRoughness;
      else
        assimpLogger->warn("Metallic factor get failed");
      break;
    }
    case aiShadingMode_Gouraud:
      assimpLogger->info("Shading model: Gouraud");
      break;
    case aiShadingMode_Phong:
      assimpLogger->info("Shading model: Phong");
      break;
    default:
      assimpLogger->error("Unexpected shading model [", shadingModel, ']');
  }
}

void loadColor(const aiMaterial* sceneMaterial, vec4& myColor, const char* aiMatKey, int aiMatType, int aiMatIdx, const char* name) {
  aiColor4D aiColor{};

  if (sceneMaterial->Get(aiMatKey, aiMatType, aiMatIdx, aiColor) == AI_SUCCESS) {
    myColor = ToGLM(aiColor);
    myColor.a = glm::min(aiColor.a, 1.f); // Not sure about this
    assimpLogger->debug(std::format("Loaded color [{}] as [{:.2f}, {:.2f}, {:.2f}, {:.2f}]", name, myColor.r, myColor.g, myColor.b, myColor.a));
  }
}

} // namespace

Texture* CoreModel::m_fallbackTexture{};

CoreModel::CoreModel() {
  assimpLogger = new CustomLogger();

  #ifndef NDEBUG

  Assimp::DefaultLogger::set(assimpLogger);
  assimpLogger->info("Initialized DefaultLogger");

  #endif // NDEBUG
}

CoreModel::~CoreModel() {
  Assimp::DefaultLogger::kill();

  if (m_fallbackTexture)
    delete m_fallbackTexture;
}

void CoreModel::loadAssimp(const fspath& path) {
  Assimp::Importer importer;

  u32 flags = aiProcess_JoinIdenticalVertices |
              aiProcess_Triangulate |
              aiProcess_GenSmoothNormals |
              aiProcess_SplitLargeMeshes |
              aiProcess_ImproveCacheLocality |
              aiProcess_RemoveRedundantMaterials |
              aiProcess_FindDegenerates |
              aiProcess_FindInvalidData |
              aiProcess_GenUVCoords |
              aiProcess_CalcTangentSpace;

  m_scene = importer.ReadFile(path, flags);

  if (!m_scene)
    assimpLogger->error(importer.GetErrorString());

  assimpLogger->info(std::format("\n[{}]:\n"
     "\tscene->mNumMeshes: [{}]\n"
     "\tscene->mNumMaterials: [{}]\n"
     "\tscene->mNumAnimations: [{}]\n"
     "\tscene->mNumTextures: [{}]\n"
     "\tscene->mNumLights: [{}]\n"
     "\tscene->mNumCameras: [{}]\n"
     "\tscene->mNumSkeletons: [{}]\n\n",
     path.string(),
     m_scene->mNumMeshes,
     m_scene->mNumMaterials,
     m_scene->mNumAnimations,
     m_scene->mNumTextures,
     m_scene->mNumLights,
     m_scene->mNumCameras,
     m_scene->mNumSkeletons));

  processData(path);
}

void CoreModel::processData(const fspath& path) {
  m_meshes.resize(m_scene->mNumMeshes);
  m_materials.resize(m_scene->mNumMaterials);

  u32 numVertices = 0;
  u32 numIndices = 0;

  writeMeshData(numVertices, numIndices);
  writeVerticesAndIndicesData(numVertices, numIndices);
  writeMaterialsData(path);
  writeMeshTransformations(m_scene->mRootNode, mat4{1.f});
}

void CoreModel::writeMeshData(u32& numVertices, u32& numIndices) {
  for (size_t i = 0; i < m_meshes.size(); i++) {
    const auto& sceneMesh = m_scene->mMeshes[i];
    auto& myMesh = m_meshes[i];

    myMesh.materialIndex = sceneMesh->mMaterialIndex;
    myMesh.validFaces    = CountValidFaces(*sceneMesh);
    myMesh.numIndices    = myMesh.validFaces * 3;
    myMesh.numVertices   = sceneMesh->mNumVertices;
    myMesh.baseVertex    = numVertices;
    myMesh.baseIndex     = numIndices;

    numVertices += sceneMesh->mNumVertices;
    numIndices  += myMesh.numIndices;
  }
}

void CoreModel::writeVerticesAndIndicesData(u32 numVertices, u32 numIndices) {
  std::vector<Vertex> vertices;
  std::vector<u32> indices;
  vertices.reserve(numVertices);
  indices.reserve(numIndices);

  for (u32 meshIdx = 0; meshIdx < m_scene->mNumMeshes; meshIdx++) {
    const aiMesh* mesh = m_scene->mMeshes[meshIdx];

    if (mesh->GetNumUVChannels() > 1)
      assimpLogger->warn(std::format("Mesh has [{}] UV channels (expected 1)", mesh->GetNumUVChannels()));

    if (mesh->GetNumColorChannels() > 1)
      assimpLogger->warn(std::format("Mesh has [{}] color channels (expected 1)", mesh->GetNumColorChannels()));

    for (u32 vertexIdx = 0; vertexIdx < mesh->mNumVertices; vertexIdx++) {
      Vertex vertex{};
      vec3 pos = ToGLM(mesh->mVertices[vertexIdx]);
      vertex.position = pos;

      m_maxPos = glm::max(m_maxPos, pos);
      m_minPos = glm::min(m_minPos, pos);

      if (mesh->HasTextureCoords(0))
        vertex.texCoords = ToGLM(mesh->mTextureCoords[0][vertexIdx]); // NOTE: Discarding 3rd component

      if (mesh->mNormals)
        vertex.normal = ToGLM(mesh->mNormals[vertexIdx]);

      if (mesh->mTangents)
        vertex.tangent = ToGLM(mesh->mTangents[vertexIdx]);

      if (mesh->mBitangents)
        vertex.bitangent = ToGLM(mesh->mBitangents[vertexIdx]);

      if (mesh->mColors[0])
        vertex.color = ToGLM(mesh->mColors[0][vertexIdx]);

      vertices.push_back(std::move(vertex));
    }

    for (u32 faceIdx = 0; faceIdx < mesh->mNumFaces; faceIdx++) {
      const aiFace& face = mesh->mFaces[faceIdx];
      if (face.mNumIndices != 3) {
        assimpLogger->warn(std::format("Face [{}] has [{}] indices (expected 3)", faceIdx, face.mNumIndices));
        continue;
      }

      indices.push_back(face.mIndices[0]);
      indices.push_back(face.mIndices[1]);
      indices.push_back(face.mIndices[2]);
    }
  }

  populateBuffers(vertices, indices);
}

void CoreModel::writeMaterialsData(const fspath& path) {
  const fspath texturesDir = path.parent_path();

  for (u32 i = 0; i < m_scene->mNumMaterials; i++) {
    const aiMaterial* sceneMaterial = m_scene->mMaterials[i];
    setMaterialType(m_materials[i], sceneMaterial);
    loadTextures(texturesDir, i);
    loadColors(i);
  }
}

void CoreModel::writeMeshTransformations(const aiNode* node, mat4 parentTransformation) {
  assimpLogger->info(std::format("Traversing node [{}]", node->mName.C_Str()));
  mat4 nodeTransformation = ToGLM(node->mTransformation);
  mat4 combinedTransformation = parentTransformation * nodeTransformation;

  if (node->mNumMeshes) {
    for (u32 i = 0; i < node->mNumMeshes; i++) {
      m_meshes[i].trans = combinedTransformation;
      std::string nodeName(node->mName.C_Str());

      if (m_meshNameToMeshIndex.contains(nodeName)) {
        u32 oldIdx = m_meshNameToMeshIndex[nodeName];
        if (i != oldIdx)
          assimpLogger->warn(std::format("Node [{}] already mapped to index [{}], new index is [{}]", nodeName, oldIdx, i));
      } else {
        m_meshNameToMeshIndex[nodeName] = i;
        assimpLogger->info(std::format("Node [{}] mapped to mesh index [{}]", nodeName, i));
      }
    }
  }

  for (u32 i = 0; i < node->mNumChildren; i++)
    writeMeshTransformations(node->mChildren[i], combinedTransformation);
}

void CoreModel::loadTextures(const fspath &texturesDir, u32 materialIndex) {
  loadDiffuseTexture           (texturesDir, materialIndex);
  loadSpecularTexture          (texturesDir, materialIndex);
  loadNormalTexture            (texturesDir, materialIndex);
  loadMetalnessTexture         (texturesDir, materialIndex);
  loadEmissiveTexture          (texturesDir, materialIndex);
  loadEmissiveColorTexture     (texturesDir, materialIndex);
  loadNormalCameraTexture      (texturesDir, materialIndex);
  loadRoughnessTexture         (texturesDir, materialIndex);
  loadAmbientOcclusionTexture  (texturesDir, materialIndex);
  loadClearCoatTexture         (texturesDir, materialIndex);
  loadClearCoatRoughnessTexture(texturesDir, materialIndex);
  loadClearCoatNormalTexture   (texturesDir, materialIndex);
}

void CoreModel::loadDiffuseTexture(const fspath& texturesDir, u32 materialIndex) {
  if (m_scene->mMaterials[materialIndex]->GetTextureCount(aiTextureType_DIFFUSE)) {
    loadTexture(
      texturesDir,
      m_scene->mMaterials[materialIndex],
      m_materials[materialIndex],
      aiTextureType_DIFFUSE,
      0,
      CoreMaterial::TextureType_Base
    );
  } else {
    assimpLogger->warn("No diffuse texture to load");

    // NOTE: This won't work since theres no descriptor for this
    //
    // if (!m_fallbackTexture) {
    //   assimpLogger->info("Loading fallback texture");

    //   m_fallbackTexture = allocateTexture2D();
    //   loadTextureFromFile("res/tex/debug/uvChecker.jpg", m_fallbackTexture, true);
    // }

    m_materials[materialIndex].textures[CoreMaterial::TextureType_Base] = m_fallbackTexture;
  }
}

void CoreModel::loadSpecularTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_SHININESS,
    0,
    CoreMaterial::TextureType_Specular
  );
}

void CoreModel::loadNormalTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_NORMALS,
    0,
    CoreMaterial::TextureType_Normal
  );
}

void CoreModel::loadMetalnessTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_METALNESS,
    0,
    CoreMaterial::TextureType_Metalness
  );
}

void CoreModel::loadEmissiveTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_EMISSIVE,
    0,
    CoreMaterial::TextureType_Emissive
  );
}

void CoreModel::loadEmissiveColorTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_EMISSION_COLOR,
    0,
    CoreMaterial::TextureType_Emission_color
  );
}

void CoreModel::loadNormalCameraTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_NORMAL_CAMERA,
    0,
    CoreMaterial::TextureType_Normal_camera
  );
}

void CoreModel::loadRoughnessTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_DIFFUSE_ROUGHNESS,
    0,
    CoreMaterial::TextureType_Roughness
  );
}

void CoreModel::loadAmbientOcclusionTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_AMBIENT_OCCLUSION, // NOTE: OGLDEV uses aiTextureType_UNKNOWN instead
    0,
    CoreMaterial::TextureType_Ambient_occlusion
  );
}

void CoreModel::loadClearCoatTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_CLEARCOAT,
    0,
    CoreMaterial::TextureType_Clearcoat
  );
}

void CoreModel::loadClearCoatRoughnessTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_CLEARCOAT,
    0,
    CoreMaterial::TextureType_Clearcoat_roughness
  );
}

void CoreModel::loadClearCoatNormalTexture(const fspath& texturesDir, u32 materialIndex) {
  loadTexture(
    texturesDir,
    m_scene->mMaterials[materialIndex],
    m_materials[materialIndex],
    aiTextureType_SHININESS,
    0,
    CoreMaterial::TextureType_Clearcoat_normal
  );
}

void CoreModel::loadTexture(
  const fspath& texturesDir,
  const aiMaterial* sceneMaterial,
  CoreMaterial& myMaterial,
  int assimpTypeDecayed,
  int assimpTexIdx,
  CoreMaterial::TextureType myTexType
) {
  auto assimpType = (aiTextureType)assimpTypeDecayed;

  if (sceneMaterial->GetTextureCount(assimpType)) {
    aiString assimpPath;

    if (sceneMaterial->GetTexture(assimpType, assimpTexIdx, &assimpPath) == AI_SUCCESS) {
      assert(!myMaterial.textures[myTexType]);
      Texture* myTex = myMaterial.textures[myTexType] = allocateTexture2D();

      const aiTexture* assimpTex = m_scene->GetEmbeddedTexture(assimpPath.C_Str());
      bool isSRGB = myTexType == CoreMaterial::TextureType_Base;

      assimpLogger->debug(std::format("Textyre (my) type: [{}], isSRGB: [{}]", (int)myTexType, isSRGB ? "Yes" : "No"));

      if (assimpTex) {
        loadTextureEmbedded(assimpTex, myTex, isSRGB);
      } else {
        fspath path = texturesDir / assimpPath.C_Str();
        loadTextureFromFile(path, myTex, isSRGB);
      }
    }
  }
}

void CoreModel::loadTextureEmbedded(const aiTexture* assimpTex, Texture* myTex, bool isSRGB) {
  size_t bufferSize = assimpTex->mWidth; // JPEG only case, check mWidth docs

  // WARNING: Not sure about this
  if (assimpTex->mHeight)
    bufferSize = assimpTex->mWidth * assimpTex->mHeight * sizeof(aiTexel);

  assimpLogger->info(std::format("Loading texture embedded, type: [{}], buffer size: [{}]", assimpTex->achFormatHint, bufferSize));
  myTex->load(assimpTex->pcData, bufferSize, isSRGB);
}

void CoreModel::loadTextureFromFile(const fspath& path, Texture* myTex, bool isSRGB) {
  assimpLogger->info(std::format("Loading texture from file [{}]", path.string()));
  myTex->load(path, isSRGB);
}

void CoreModel::loadColors(u32 materialIndex) {
  const auto& sceneMaterial = m_scene->mMaterials[materialIndex];
  auto& myMaterial = m_materials[materialIndex];

  myMaterial.m_name = sceneMaterial->GetName().C_Str();

  aiColor4D emissiveColor{};

  // WARNING: Why AI_MATKEY_COLOR_EMISSIVE? Theres AI_MATKEY_COLOR_AMBIENT
  if (sceneMaterial->Get(AI_MATKEY_COLOR_EMISSIVE, emissiveColor) == AI_SUCCESS) {
    myMaterial.ambientColor.r += emissiveColor.r;
    myMaterial.ambientColor.g += emissiveColor.g;
    myMaterial.ambientColor.b += emissiveColor.b;
    myMaterial.ambientColor.a += emissiveColor.a;
    myMaterial.ambientColor.a = std::min(myMaterial.ambientColor.a, 1.f);
  }

  loadColor(sceneMaterial, myMaterial.diffuseColor,  AI_MATKEY_COLOR_DIFFUSE,  "diffuse color");
  loadColor(sceneMaterial, myMaterial.specularColor, AI_MATKEY_COLOR_SPECULAR, "specular color");
  loadColor(sceneMaterial, myMaterial.baseColor,     AI_MATKEY_BASE_COLOR,     "base color");
  loadColor(sceneMaterial, myMaterial.emissiveColor, AI_MATKEY_COLOR_EMISSIVE, "emissive color");

  float emissiveStrength = 1.f;
  if (sceneMaterial->Get(AI_MATKEY_EMISSIVE_INTENSITY, emissiveStrength) == AI_SUCCESS)
    myMaterial.emissiveColor *= vec4(vec3(emissiveStrength), 1.f);

  // Originally OGLDEV used && but that just seems wrong
  if (myMaterial.m_materialTypes == CoreMaterial::MaterialType_MetallicRoughness) {
    float metallicFactor;
    float roughnessFactor;

    if (sceneMaterial->Get(AI_MATKEY_METALLIC_FACTOR, metallicFactor) == AI_SUCCESS)
      myMaterial.metallicRoughnessNormalOcclusion.x = metallicFactor;

    if (sceneMaterial->Get(AI_MATKEY_ROUGHNESS_FACTOR, roughnessFactor) == AI_SUCCESS)
      myMaterial.metallicRoughnessNormalOcclusion.y = roughnessFactor;
  }

  float normalScale;
  if (sceneMaterial->Get(AI_MATKEY_GLTF_TEXTURE_SCALE(aiTextureType_NORMALS, 0), normalScale) == AI_SUCCESS)
    myMaterial.metallicRoughnessNormalOcclusion.z = normalScale;

  float occlusionStrength;
  if (sceneMaterial->Get(AI_MATKEY_GLTF_TEXTURE_SCALE(aiTextureType_LIGHTMAP, 0), occlusionStrength) == AI_SUCCESS)
    myMaterial.metallicRoughnessNormalOcclusion.w = occlusionStrength;

  float alphaCutoff = 0.f;
  if (sceneMaterial->Get(AI_MATKEY_GLTF_ALPHACUTOFF, alphaCutoff) == AI_SUCCESS)
    myMaterial.emissiveColor.a = alphaCutoff;
  else
    myMaterial.emissiveColor.a = 0.5f; // OGLDEV NOTE - Based on the "3D Rendering Cookbook"

  float opaquenessThreshold = 0.05f;
  float opacity = 0.f;
  if (sceneMaterial->Get(AI_MATKEY_OPACITY, opacity) == AI_SUCCESS) {
    myMaterial.m_transparencyFactor = glm::clamp(1.f - opacity, 0.f, 1.f);
    if (myMaterial.m_transparencyFactor >= 1.f - opaquenessThreshold)
      myMaterial.m_transparencyFactor = 0.f;
  }

  aiColor4D transparentColor;
  if (sceneMaterial->Get(AI_MATKEY_COLOR_TRANSPARENT, transparentColor) == AI_SUCCESS) {
    float opacityT = std::max({transparentColor.r, transparentColor.g, transparentColor.b});
    myMaterial.m_transparencyFactor = glm::clamp(opacityT, 0.f, 1.f);
    if (myMaterial.m_transparencyFactor >= 1.f - opaquenessThreshold)
      myMaterial.m_transparencyFactor = 0.f;

    myMaterial.m_alphaTest = 0.5f;
  }

  bool useClearCoat = myMaterial.textures[CoreMaterial::TextureType_Clearcoat] ||
                      myMaterial.textures[CoreMaterial::TextureType_Clearcoat_normal] ||
                      myMaterial.textures[CoreMaterial::TextureType_Clearcoat_roughness];

  float clearCoatFactor = 0.f;
  if (sceneMaterial->Get(AI_MATKEY_CLEARCOAT_FACTOR, clearCoatFactor) == AI_SUCCESS) {
    myMaterial.clearCoatTransmissionThickness.x = clearCoatFactor;
    useClearCoat = true;
  }

  float clearCoatRoughnessFactor = 0.f;
  if (sceneMaterial->Get(AI_MATKEY_CLEARCOAT_ROUGHNESS_FACTOR, clearCoatRoughnessFactor) == AI_SUCCESS) {
    myMaterial.clearCoatTransmissionThickness.y = clearCoatRoughnessFactor;
    useClearCoat = true;
  }

  if (useClearCoat)
    myMaterial.m_materialTypes |= CoreMaterial::TextureType_Clearcoat;
}

