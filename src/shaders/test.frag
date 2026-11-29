#version 460

#extension GL_EXT_nonuniform_qualifier : require

layout(location = 0) out vec4 o_color;

layout(location = 0) in vec2 v_uv;
layout(location = 1) in flat uint v_materialIndex;

layout(set = 1, binding = 0) uniform sampler2D u_textures[];

vec4 textureBindless2D(uint idx, vec2 uv) {
  return texture(u_textures[nonuniformEXT(idx)], uv);
}

void main() {
  vec3 color = textureBindless2D(v_materialIndex, v_uv).rgb;
  o_color = vec4(color, 1.f);
}

