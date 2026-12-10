#include "view/hd2d/render_support.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "renderer/backend/Device.h"

namespace arena::hd2d {
namespace backend = cocos2d::backend;
using cocos2d::BlendFunc;
using cocos2d::FileUtils;
using cocos2d::Mat4;
using cocos2d::Renderer;
using cocos2d::Size;
using cocos2d::Sprite;
using cocos2d::Texture2D;

backend::Program* LoadProgram(const std::string& stem) {
  auto* files = FileUtils::getInstance();
  const auto prefix = "hd2d/shaders/" + stem;
  const auto vertex = files->getStringFromFile(prefix + ".vert");
  const auto fragment = files->getStringFromFile(prefix + ".frag");
  if (vertex.empty() || fragment.empty()) return nullptr;
  auto* program = backend::Device::getInstance()->newProgram(vertex, fragment);
  if (!program) return nullptr;
  program->autorelease();
  if (program->getAttributeLocation("a_position") < 0 ||
      !program->getUniformLocation("u_texture")) {
    CCLOGERROR("HD-2D shader failed to link: %s", stem.c_str());
    return nullptr;
  }
  return program;
}

void SetPixelSampler(Texture2D* texture, bool repeat) {
  texture->setAliasTexParameters();
  const auto address =
      repeat ? backend::SamplerAddressMode::REPEAT : backend::SamplerAddressMode::CLAMP_TO_EDGE;
  texture->setTexParameters(
      {backend::SamplerFilter::NEAREST, backend::SamplerFilter::NEAREST, address, address});
}

Texture2D* MakeRadialTexture() {
  constexpr int kSide = 64;
  std::array<uint8_t, kSide * kSide * 4> rgba;
  for (int y = 0; y < kSide; ++y) {
    for (int x = 0; x < kSide; ++x) {
      const float dx = (x + .5f) * 2 / kSide - 1, dy = (y + .5f) * 2 / kSide - 1;
      const float falloff = std::max(0.f, 1.f - dx * dx - dy * dy);
      const int i = 4 * (y * kSide + x);
      rgba[i] = rgba[i + 1] = rgba[i + 2] = 255;
      rgba[i + 3] = static_cast<uint8_t>(255 * falloff * falloff);
    }
  }
  auto* texture = new Texture2D();
  if (!texture->initWithData(rgba.data(), rgba.size(), backend::PixelFormat::RGBA8888, kSide, kSide,
                             Size(kSide, kSide), false)) {
    texture->release();
    return nullptr;
  }
  texture->autorelease();
  SetPixelSampler(texture);
  return texture;
}

WorldSprite* WorldSprite::Create(Texture2D* texture, bool cutout) {
  auto* sprite = new WorldSprite();
  if (!texture || !sprite->initWithTexture(texture)) {
    sprite->release();
    return nullptr;
  }
  sprite->autorelease();
  sprite->setCameraMask(kWorldMask);
  sprite->_trianglesCommand.setTransparent(!cutout);
  if (cutout) sprite->setBlendFunc(BlendFunc::DISABLE);
  return sprite;
}

void WorldSprite::draw(Renderer* renderer, const Mat4& transform, uint32_t flags) {
  Sprite::draw(renderer, transform, flags | FLAGS_RENDER_AS_3D);
}
}  // namespace arena::hd2d
