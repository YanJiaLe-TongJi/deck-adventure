#pragma once

#include <array>

#include "market_render.h"

namespace market {
// A fully opaque walnut tone at the cut, with a soft elliptical falloff
// around the edges. A small filtered texture keeps the fade to one UI quad.
inline Sprite* MakeMapCurtain(Node* owner, bool cold = false, bool forge = false) {
  constexpr int width = 160, height = 90;
  std::array<uint8_t, width * height * 4> pixels;
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) {
      const float u = 2.f * (x + .5f) / width - 1, v = 2.f * (y + .5f) / height - 1;
      const float r = std::clamp(.76f * u * u + .64f * v * v, 0.f, 1.f);
      const float shade = r * r * (3 - 2 * r);
      const auto i = 4 * (y * width + x);
      pixels[i] = static_cast<uint8_t>((cold ? 18 : 44) - (cold ? 10 : 29) * shade);
      pixels[i + 1] = static_cast<uint8_t>((cold ? 33 : 27) - (cold ? 16 : 18) * shade);
      pixels[i + 2] = static_cast<uint8_t>((cold ? 50 : 19) - (cold ? 22 : 12) * shade);
      if (forge) {
        pixels[i] = uint8_t(10 - 6 * shade);
        pixels[i + 1] = uint8_t(10 - 6 * shade);
        pixels[i + 2] = uint8_t(15 - 8 * shade);
      }
      pixels[i + 3] = 255;
    }
  auto* texture = new Texture2D();
  if (!texture->initWithData(pixels.data(), pixels.size(), backend::PixelFormat::RGBA8888,
                             width, height, Size(width, height))) {
    texture->release();
    throw std::runtime_error("Cannot create map transition curtain");
  }
  texture->setAntiAliasTexParameters();
  auto* curtain = Sprite::createWithTexture(texture);
  texture->release();
  curtain->setAnchorPoint(Vec2::ZERO);
  curtain->setScaleX(kWidth / width);
  curtain->setScaleY(kHeight / height);
  curtain->setCameraMask(kUI);
  curtain->setVisible(false);
  owner->addChild(curtain, 50);
  return curtain;
}
}  // namespace market
