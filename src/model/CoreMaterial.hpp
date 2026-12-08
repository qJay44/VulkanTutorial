#pragma once

#include "Texture.hpp"

struct CoreMaterial {
  enum TextureType {
    TextureType_Base = 0, // base color / diffuse / albedo
    TextureType_Specular = 1,
    TextureType_Normal = 2,
    TextureType_Metalness = 3,
    TextureType_Emissive = 4,
    TextureType_Normal_camera = 5,
    TextureType_Emission_color = 6,
    TextureType_Roughness = 7,
    TextureType_Ambient_occlusion = 8,
    TextureType_Clearcoat = 9,
    TextureType_Clearcoat_roughness = 10,
    TextureType_Clearcoat_normal = 11,
    TextureType_TextureTypeCount = 12
  };

  enum MaterialType {
    MaterialType_Invalid = 0,
    MaterialType_MetallicRoughness = 0x1,
    MaterialType_SpecularGlossiness = 0x2,
    MaterialType_Sheen = 0x4,
    MaterialType_ClearCoat = 0x8,
    MaterialType_Specular = 0x10,
    MaterialType_Transmission = 0x20,
    MaterialType_Volume = 0x40,
    MaterialType_Unlit = 0x80,
  };

  std::string m_name;
  bool m_isPBR = false;
  int m_materialTypes = MaterialType_Invalid;

  vec4 ambientColor{};
  vec4 diffuseColor{};
  vec4 specularColor{};
  vec4 baseColor{};
  vec4 emissiveColor{};
  vec4 metallicRoughnessNormalOcclusion{1.f};
  vec4 clearCoatTransmissionThickness{1.f};

  std::array<Texture*, TextureType_TextureTypeCount> textures{};

  float m_transparencyFactor = 1.f;
  float m_alphaTest = 0.f;
  float m_ior = 1.5f;

  // Free textures
  ~CoreMaterial() {
    for (Texture*& tex : textures) {
      if (tex) {
        tex->destroyTexture();
        delete tex; tex = nullptr;
      }
    }
  }
};

