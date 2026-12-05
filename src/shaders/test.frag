#version 460

#extension GL_EXT_nonuniform_qualifier : require

#define LIGHTING_MODE_UNLIT 0
#define LIGHTING_MODE_NORMALS 1
#define LIGHTING_MODE_AMBIENT 2
#define LIGHTING_MODE_FULL 3

layout(push_constant) uniform Constants {
  uint baseTextureIndex;
} push;

layout(constant_id = 0) const uint LIGHTING_MODE = LIGHTING_MODE_FULL;

layout(location = 0) out vec4 o_color;

layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec3 v_normal;
layout(location = 2) in vec3 v_tangent;
layout(location = 3) in vec3 v_bitangent;
layout(location = 4) in vec4 v_color;
layout(location = 5) in flat int v_materialIndex;

layout(set = 0, binding = 0) uniform sampler2D u_textures[];

layout(set = 1, binding = 3) readonly uniform LightBuffer {
  vec4 ambientLight; // .rgb = color, .a = intensity
  vec4 lightDir;     // .xyz = direction
  vec4 lightColor;   // .rgb = color, .a = intensity
} ubo_light;

vec4 textureBindless2D(uint materialIdx, vec2 uv) {
  uint idx = push.baseTextureIndex + materialIdx;
  return texture(u_textures[nonuniformEXT(idx)], uv);
}

void main() {
  vec3 N = normalize(v_normal);
  vec3 L = normalize(ubo_light.lightDir.rgb);
  vec3 baseColor = textureBindless2D(v_materialIndex, v_uv).rgb;
  vec3 finalColor = vec3(0.f, 1.f, 0.f);

  switch (LIGHTING_MODE) {
    case LIGHTING_MODE_UNLIT:
      finalColor = baseColor;
      break;
    case LIGHTING_MODE_NORMALS:
      finalColor = N;
      break;
    case LIGHTING_MODE_AMBIENT:
      finalColor = ubo_light.ambientLight.rgb;
      break;
    case LIGHTING_MODE_FULL: {
      float NdotL = max(dot(N, L), 0.f);
      vec3 ambient = baseColor * ubo_light.ambientLight.rgb * ubo_light.ambientLight.a;
      vec3 diffuse = baseColor * ubo_light.lightColor.rgb * ubo_light.lightColor.a * NdotL;
      finalColor = ambient + diffuse;
      break;
    }
  }

  o_color = vec4(finalColor, 1.f);
}

