#version 460

layout(location = 0) out vec2 v_uv;

const vec2 positions[3] = vec2[](
  vec2(-1.f, -1.f),
  vec2(-1.f,  3.f),
  vec2( 3.f, -1.f)
);

const vec2 uvs[3] = vec2[](
  vec2( 0.f,  1.f),
  vec2( 0.f, -1.f),
  vec2( 2.f,  1.f)
);

void main() {
  gl_Position = vec4(positions[gl_VertexIndex], 0.f, 1.f);
  v_uv = uvs[gl_VertexIndex];
}

