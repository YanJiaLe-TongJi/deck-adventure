#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "cocos2d.h"

namespace arena::presentation3d {

// A cool sky fill in the exposed foreground and a softer warm horizon tie the
// different albedos together. The default camera draws this layer below the HUD.
inline cocos2d::Sprite* CreateAtmosphere(cocos2d::Size viewport) {
  constexpr int width = 128, height = 72;
  std::vector<unsigned char> pixels(width * height * 4);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const float u = (x + .5f) / width, v = (y + .5f) / height;
      const float left = std::pow(1 - u, 2.f);
      const float edge = std::clamp(std::pow((u - .54f) * 1.75f, 2.f) +
                                    std::pow((v - .43f) * 1.52f, 2.f), 0.f, 1.f);
      const float cool = std::clamp(.08f + left * .29f + edge * .21f, 0.f, .54f);
      const float dusk = std::max(0.f, u - .36f) * (1.f - v) * .22f;
      const float opacity = cool + dusk;
      const int i = (y * width + x) * 4;
      pixels[i] = static_cast<unsigned char>((cool * 47.f + dusk * 199.f) / opacity);
      pixels[i + 1] = static_cast<unsigned char>((cool * 48.f + dusk * 125.f) / opacity);
      pixels[i + 2] = static_cast<unsigned char>((cool * 83.f + dusk * 86.f) / opacity);
      pixels[i + 3] = static_cast<unsigned char>(opacity * 255.f);
    }
  }
  auto* texture = new cocos2d::Texture2D();
  const bool loaded = texture->initWithData(pixels.data(), pixels.size(),
      cocos2d::backend::PixelFormat::RGBA8888, width, height, {width, height});
  auto* grade = loaded ? cocos2d::Sprite::createWithTexture(texture) : nullptr;
  texture->release();
  if (grade) {
    grade->setAnchorPoint(cocos2d::Vec2::ZERO);
    grade->setScaleX(viewport.width / width);
    grade->setScaleY(viewport.height / height);
    grade->setBlendFunc(cocos2d::BlendFunc::ALPHA_NON_PREMULTIPLIED);
    grade->setCameraMask(static_cast<unsigned short>(cocos2d::CameraFlag::DEFAULT));
  }
  return grade;
}

}  // namespace arena::presentation3d
