#version 460

#extension GL_EXT_nonuniform_qualifier : require

layout(location = 0) out vec4 o_color;

layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec3 v_normal;
layout(location = 2) in vec3 v_tangent;
layout(location = 3) in vec3 v_bitangent;
layout(location = 4) in vec4 v_color;
layout(location = 5) in flat int v_materialIndex;

layout(set = 0, binding = 2) uniform sampler2D u_textures[];

vec4 textureBindless2D(uint idx, vec2 uv) {
  return texture(u_textures[nonuniformEXT(idx)], uv);
}

void main() {
  vec3 N = normalize(v_normal);
  vec3 color = textureBindless2D(v_materialIndex, v_uv).rgb;

  o_color = vec4(color, 1.f);
}

