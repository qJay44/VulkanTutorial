#version 460

#define TONE_MAP_NO_TONE_MAP 0u
#define TONE_MAP_REINHARD 1u

layout(push_constant) uniform Constants {
  uint toneMap;
} push;

layout(location = 0) out vec4 o_color;

layout(location = 0) in vec2 v_uv;

layout(binding = 0) uniform sampler2D u_textureHDR;

vec3 Reinhard(vec3 hdr) {
  return hdr / (hdr + vec3(1.f));
}

vec3 ReinhardExtended(vec3 color, float W) {
  vec3 numerator = color * (1.f + (color / (W * W)));
  vec3 mapped = numerator / (1.f + color);

  return mapped;
}

vec3 ACESFilm(vec3 x) {
  float a = 2.51f;
  float b = 0.03f;
  float c = 2.43f;
  float d = 0.59f;
  float e = 0.14f;
  vec3 mapped = clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0f, 1.0f);

  return mapped;
}

void main() {
  vec3 color = vec3(0.f, 1.f, 0.f); // error fallback

  switch (push.toneMap) {
    case TONE_MAP_NO_TONE_MAP:
      color = texture(u_textureHDR, v_uv).rgb * 2.f;
      break;
    case TONE_MAP_REINHARD:
      vec3 hdr = texture(u_textureHDR, v_uv).rgb;
      color = Reinhard(hdr);
      // color = ACESFilm(hdr);
      // color = ReinhardExtended(hdr, 1.f);
      break;
  }

  o_color = vec4(color, 1.f);
}

