#version 460

layout(location = 0) out vec2 v_uv;

void main() {
  vec2 uv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
  gl_Position = vec4(uv * 2.f - 1.f, 0.f, 1.f);
  v_uv = uv;
}

