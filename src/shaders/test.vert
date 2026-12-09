#version 460

layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec3 v_normal;
layout(location = 2) out vec3 v_tangent;
layout(location = 3) out vec3 v_bitangent;
layout(location = 4) out vec4 v_color;
layout(location = 5) out flat int v_materialIndex;

struct Vertex {
  float x, y, z;
  float u, v;
  float normalX, normalY, normalZ;
  float tangentX, tangentY, tangentZ;
  float bitangentX, bitangentY, bitangentZ;
  float colorR, colorG, colorB, colorA;
};

// UBO (SSBO)...
struct UniformData {
  mat4 WVP;
  mat4 normalMatrix;
};

const uint NUM_FLOATS_IN_VERTEX_DATA = 3 + 2 + 3 + 3 + 3 + 4;
const uint FLOAT_SIZE_IN_BYTES = 4;
const uint INDEX_SIZE_IN_BYTES = 4;

struct MetaData {
  int materialIndex;
  uint indexOffset;
  uint numIndices;
  uint vertexOffset;
};

layout(std430, set = 1, binding = 0) readonly buffer VerticesBuffer {
  Vertex data[];
} ssbo_vertices;

layout(set = 1, binding = 1) readonly buffer IndicesBuffer {
  uint data[];
} ssbo_indices;

layout(set = 1, binding = 2) readonly buffer MatricesBuffer {
  UniformData data[];
} ssbo_matrices;

layout(std430, set = 1, binding = 4) readonly buffer MetaDatasBuffer {
  MetaData metas[];
} ssbo_metas;

void main() {
  uint drawId = uint(gl_BaseInstance);
  MetaData md = ssbo_metas.metas[drawId];

  uint baseIndex = md.indexOffset / INDEX_SIZE_IN_BYTES;
  uint idx = ssbo_indices.data[baseIndex + gl_VertexIndex];

  uint baseVertex = md.vertexOffset / (NUM_FLOATS_IN_VERTEX_DATA * FLOAT_SIZE_IN_BYTES);
  Vertex vert = ssbo_vertices.data[baseVertex + idx];

  // Don't forget: this is local pos, without applied world matrix (trans * rot * scale), which is a part of WVP right now
  vec3 pos = vec3(vert.x, vert.y, vert.z);
  vec3 normal = vec3(vert.normalX, vert.normalY, vert.normalZ);

  gl_Position = ssbo_matrices.data[drawId].WVP * vec4(pos, 1.f);

  v_uv = vec2(vert.u, vert.v);
  v_normal = mat3(ssbo_matrices.data[drawId].normalMatrix) * normal;
  v_tangent = vec3(vert.tangentX, vert.tangentY, vert.tangentZ);
  v_bitangent = vec3(vert.bitangentX, vert.bitangentY, vert.bitangentZ);
  v_color = vec4(vert.colorR, vert.colorG, vert.colorB, vert.colorA);
  v_materialIndex = md.materialIndex;
}

