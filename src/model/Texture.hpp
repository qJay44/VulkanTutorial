#pragma once

struct Texture {
  virtual ~Texture() = default;

  virtual void load(const void* data, size_t dataSize, bool isSRGB) = 0;
  virtual void load(const fspath& path, bool isSRGB) = 0;
  virtual void destroyTexture() = 0;
};
