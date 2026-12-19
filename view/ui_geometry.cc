#include "view/ui_geometry.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace arena {
using namespace cocos2d;
Color3B Ink(unsigned rgb) {
  return {static_cast<unsigned char>(rgb >> 16), static_cast<unsigned char>(rgb >> 8),
          static_cast<unsigned char>(rgb)};
}
void Box(DrawNode* pen, float x, float y, float w, float h, unsigned rgb) {
  if (w > 0 && h > 0) pen->drawSolidRect({x, y}, {x + w, y + h}, Color4F(Ink(rgb)));
}
void RoundRect(DrawNode* pen, float x, float y, float w, float h, float r, Color4F color) {
  if (w <= 0 || h <= 0) return;
  r = std::min({r, w * .5f, h * .5f});
  const Vec2 centres[] = {
      {x + w - r, y + h - r}, {x + r, y + h - r}, {x + r, y + r}, {x + w - r, y + r}};
  std::array<Vec2, 24> poly;
  for (int corner = 0; corner < 4; ++corner) {
    for (int j = 0; j < 6; ++j) {
      float angle = (corner + j / 5.f) * 1.5707963268f;
      poly[corner * 6 + j] = centres[corner] + Vec2(std::cos(angle), std::sin(angle)) * r;
    }
  }
  pen->drawSolidPoly(poly.data(), static_cast<unsigned>(poly.size()), color);
}
void Medallion(DrawNode* pen, float x, float y, float r, unsigned color) {
  const Vec2 center{x, y};
  pen->drawSolidCircle(center, r, 0, 32, Color4F(Ink(color)));
  pen->drawSolidCircle(center, r * .89f, 0, 32, Color4F(Ink(0x42282c)));
  pen->drawCircle(center, r * .77f, 0, 32, false, Color4F(Ink(color), .64f));
}
}  // namespace arena
