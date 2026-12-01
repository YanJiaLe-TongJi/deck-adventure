#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "view/pixel_art.h"

namespace arena::ui {
using cocos2d::DrawNode;
using cocos2d::Node;
using cocos2d::Rect;
using cocos2d::Vec2;
using std::string;

inline void Panel(DrawNode* c, int x, int y, int w, int h, unsigned int fill,
                  unsigned int edge = 0x39464c) {
  Box(c, x, y, w, h, edge);
  Box(c, x + 1, y + 1, w - 2, h - 2, fill);
}

inline std::vector<string> Wrapped(const string& text, int limit, int size) {
  std::vector<string> out;
  string line;
  int width = 0;
  for (size_t i = 0; i < text.size();) {
    unsigned char ch = text[i];
    int len = ch < 128 ? 1 : ch < 224 ? 2 : ch < 240 ? 3 : 4;
    int advance = ch < 128 ? (size + 1) / 2 + 1 : size + 1;
    if (!line.empty() && (width + advance > limit || ch == '\n')) {
      out.push_back(line);
      line.clear();
      width = 0;
    }
    if (ch != '\n') {
      line.append(text, i, len);
      width += advance;
    }
    i += len;
  }
  if (!line.empty()) out.push_back(line);
  return out;
}
enum class Align { kLeft, kCenter, kRight };

// Rasterize CJK glyphs at the native pixel count of the 2x window.
inline void Text(Node* layer, const string& text, int x, int y, int size, unsigned int color,
                 Align align = Align::kLeft, const char* family = "Microsoft YaHei") {
  if (text.empty()) return;
  cocos2d::FontDefinition font;
  font._fontName = family;
  font._fontSize = size * 2;
  auto* texture = new cocos2d::Texture2D();
  if (!texture->initWithString(text.c_str(), font)) {
    texture->release();
    return;
  }
  texture->setAntiAliasTexParameters();
  auto* label = cocos2d::Sprite::createWithTexture(texture);
  texture->release();
  if (!label) return;
  float left = static_cast<float>(x);
  const auto box = label->getContentSize();
  label->setScale(0.5f);
  if (align == Align::kCenter) left -= box.width / 4;
  if (align == Align::kRight) left -= box.width / 2;
  label->setAnchorPoint(Vec2::ZERO);
  label->setPosition(std::round(left), std::round(y - box.height / 4));
  label->setColor(Ink(color));
  layer->addChild(label, 1);
}

inline void Meter(DrawNode* c, int x, int y, int w, int hp, int max_hp, unsigned int color) {
  Box(c, x, y, w, 5, 0x10181e);
  if (max_hp > 0) Box(c, x, y + 1, (w * hp) / max_hp, 3, color);
}

inline void HealthBar(Node* layer, DrawNode* pen, int cx, int y, int w, int hp, int maximum) {
  int x = cx - w / 2;
  Panel(pen, x, y, w, 13, 0x302128, 0xae8162);
  int fill = maximum > 0 ? (w - 4) * std::clamp(hp, 0, maximum) / maximum : 0;
  if (fill > 0) {
    Box(pen, x + 2, y + 2, fill, 9, 0xad383c);
    Box(pen, x + 2, y + 9, fill, 2, 0xed7261);
  }
  auto label = std::to_string(hp) + "/" + std::to_string(maximum);
  Text(layer, label, cx + 1, y + 6, 10, 0x27171a, Align::kCenter);
  Text(layer, label, cx, y + 7, 10, 0xffefdb, Align::kCenter);
}
inline void Button(Node* layer, DrawNode* c, const Rect& r, const string& name, unsigned int fill,
                   unsigned int edge, unsigned int text_color) {
  Panel(c, static_cast<int>(r.origin.x), static_cast<int>(r.origin.y),
        static_cast<int>(r.size.width), static_cast<int>(r.size.height), fill, edge);
  int x = int(r.origin.x), y = int(r.origin.y), w = int(r.size.width), h = int(r.size.height);
  if (w >= 48 && h >= 18) {
    Box(c, x + 3, y + h - 3, w - 6, 1, edge);
    Box(c, x + 3, y + 2, w - 6, 1, 0x272127);
    for (int end : {x + 2, x + w - 4}) {
      Box(c, end, y + 2, 2, 2, edge);
      Box(c, end, y + h - 4, 2, 2, edge);
    }
  }
  Text(layer, name, static_cast<int>(r.getMidX()), static_cast<int>(r.getMidY()), 11, text_color,
       Align::kCenter);
}

}  // namespace arena::ui
