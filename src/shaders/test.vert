#version 460

layout(location = 0) out vec2 v_uv;
layout(location = 1) out flat uint v_materialIndex;

struct Vertex {
  float x, y, z;
  float u, v;
  float normalX, normalY, normalZ;
  float tangentX, tangentY, tangentZ;
  float bitangentX, bitangentY, bitangentZ;
};

struct MetaData {
  uint materialIndex;
  uint baseIndex;
  uint numIndices;
  uint baseVertex;
};

layout(std430, set = 0, binding = 0) readonly buffer Vertices {
  Vertex data[];
} ssbo_vertices;

layout(set = 0, binding = 1) readonly buffer Indices {
  uint data[];
} ssbo_indices;

layout(set = 0, binding = 2) readonly uniform UniformBuffer {
  mat4 WVP;
} ubo_matrices;

layout(std430, set = 1, binding = 1) readonly buffer MetaDatas {
  MetaData metas[];
} ssbo_metas;

void main() {
  uint drawId = uint(gl_BaseInstance);
  MetaData md = ssbo_metas.metas[drawId];
  uint idx = ssbo_indices.data[gl_VertexIndex];
  Vertex vert = ssbo_vertices.data[idx];
  vec3 pos = vec3(vert.x, vert.y, vert.z);

  gl_Position = ubo_matrices.WVP * vec4(pos, 1.f);

  v_uv = vec2(vert.u, vert.v);
  v_materialIndex = md.materialIndex;
}

