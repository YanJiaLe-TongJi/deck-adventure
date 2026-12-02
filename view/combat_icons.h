#pragma once
#include <cmath>

#include "view/ui_geometry.h"
namespace arena {
inline void Heart(cocos2d::DrawNode* pen, float x, float y, float size, unsigned rgb) {
  // Parametric continuous lobe contour, triangulated around an interior point.
  cocos2d::Vec2 prev;
  for (int i = 0; i <= 40; ++i) {
    float a = i * .15707963268f, s = std::sin(a);
    cocos2d::Vec2 p{x + size * s * s * s, y + size *
                                                  (13 * std::cos(a) - 5 * std::cos(2 * a) -
                                                   2 * std::cos(3 * a) - std::cos(4 * a)) /
                                                  16};
    if (i) pen->drawTriangle({x, y}, prev, p, cocos2d::Color4F(Ink(rgb)));
    prev = p;
  }
}
inline void Coin(cocos2d::DrawNode* pen, float x, float y, float size, unsigned rgb) {
  pen->drawSolidCircle({x, y}, size, 0, 32, cocos2d::Color4F(Ink(rgb)));
  pen->drawCircle({x, y}, size * .72f, 0, 28, false, cocos2d::Color4F(Ink(0x74543d)));
  pen->drawSegment({x, y + size * .41f}, {x, y - size * .41f}, size * .10f,
                   cocos2d::Color4F(Ink(0x74543d)));
}
}  // namespace arena
