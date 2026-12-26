#pragma once

#include "hand_motion.h"
#include "town_hud.h"

namespace market::hand {
// Use the same embedded illustrations even when the working directory is a
// standalone chapter package. Cocos owns the shared texture, sprites retain it.
inline Texture2D* Art() {
  auto* cache = Director::getInstance()->getTextureCache();
  const char* key = "battle/card-atlas";
  if (auto* atlas = cache->getTextureForKey(key)) return atlas;
  auto id = FindResourceW(nullptr, L"BATTLE_CARD_ATLAS", MAKEINTRESOURCEW(10));
  auto bytes = id ? LockResource(LoadResource(nullptr, id)) : nullptr;
  auto* image = new Image();
  image->autorelease();
  if (!bytes || !image->initWithImageData(static_cast<const unsigned char*>(bytes),
                                          SizeofResource(nullptr, id)))
    throw std::runtime_error("Missing battle card illustrations");
  return cache->addImage(image, key);
}

inline const Color4F gold(.88f, .68f, .38f, 1), brass(.43f, .27f, .14f, 1),
    ink(.079f, .086f, .099f, 1), pine(.08f, .22f, .23f, 1), light(1, .87f, .58f, 1);
inline const Color3B cream(255, 239, 201), ochre(246, 199, 124);

inline DrawNode* Brush(Node* node, int z = 0) {
  auto* b = DrawNode::create();
  node->addChild(b, z);
  return b;
}
inline void Cut(DrawNode* b, float x, float y, float w, float h, float cut, Color4F color) {
  Vec2 v[] = {{x + cut, y},         {x + w - cut, y}, {x + w, y + cut}, {x + w, y + h - cut},
              {x + w - cut, y + h}, {x + cut, y + h}, {x, y + h - cut}, {x, y + cut}};
  b->drawSolidPoly(v, 8, color);
}
inline void Gem(DrawNode* b, float x, float y, float r, Color4F color) {
  Vec2 v[] = {{x - r, y}, {x, y - r}, {x + r, y}, {x, y + r}};
  b->drawSolidPoly(v, 4, color);
}
inline void Disk(DrawNode* b, Vec2 p, float radius, Color4F color) {
  b->drawSolidCircle(p, radius, 0, 36, color);
}
inline Label* Print(Node* parent, const std::string& text, float size, Vec2 at, float w,
                    Color3B color = cream, float align = .5f, float height = 0) {
  auto* label = Label::createWithSystemFont(text, "Microsoft YaHei", size * 2);
  label->setScale(.5f);
  label->setColor(color);
  label->setAnchorPoint({align, .5f});
  label->setPosition(at);
  label->setAlignment(align == 0   ? TextHAlignment::LEFT
                      : align == 1 ? TextHAlignment::RIGHT
                                   : TextHAlignment::CENTER,
                      TextVAlignment::CENTER);
  label->setDimensions(w * 2, (height > 0 ? height : size * 1.55f) * 2);
  label->enableWrap(height > 0);
  label->setOverflow(Label::Overflow::SHRINK);
  parent->addChild(label, 5);
  return label;
}
inline void Place(Node* node, Pose p, float flip = 1) {
  node->setPosition(p.x, p.y);
  node->setScale(p.scale * flip, p.scale);
  node->setRotation(p.angle);
}

inline DrawNode* Back(Node* owner) {
  auto* b = Brush(owner, 3);
  Cut(b, -80, -108, 160, 216, 11, ink);
  Cut(b, -77, -105, 154, 210, 10, gold);
  Cut(b, -74, -102, 148, 204, 10, pine);
  Cut(b, -65, -93, 130, 186, 13, brass);
  Cut(b, -63, -91, 126, 182, 13, {.065f, .15f, .18f, 1});
  for (float x : {-53.f, 53.f})
    for (float y : {-78.f, 78.f}) Gem(b, x, y, 6, gold);
  for (float r : {39.f, 46.f}) b->drawCircle({0, 0}, r, 0, 48, false, gold);
  for (int i = 0; i < 8; ++i) {
    const auto v = Vec2::forAngle(i * .78539816f);
    const auto u = v.getPerp();
    const auto point = v * (i % 2 ? 32.f : i % 4 ? 75.f : 55.f);
    b->drawTriangle(point, v * 7 + u * 9, Vec2::ZERO, light);
    b->drawTriangle(point, Vec2::ZERO, v * 7 - u * 9, brass);
  }
  Gem(b, 0, 0, 13, ink);
  Gem(b, 0, 0, 8, gold);
  return b;
}

inline void Illustration(Node* face, act::Card kind, float width, float height, float y) {
  auto* atlas = Art();
  const auto size = atlas->getContentSize();
  const float w = size.width / 8, h = size.height / 5;
  const int id = static_cast<int>(kind);
  auto* art = Sprite::createWithTexture(atlas, {id % 8 * w + 1, id / 8 * h + 1, w - 2, h - 2});
  art->setScale(std::min(width / (w - 2), height / (h - 2)));
  art->setPosition(0, y);
  face->addChild(art, 1);
}

// Break effect clauses together instead of splitting a number from its unit.
inline std::string CardText(act::Copy copy) {
  auto text = act::Description(copy);
  const std::string separator = "，";
  for (size_t pos = 0; (pos = text.find(separator, pos)) != std::string::npos; ++pos)
    text.replace(pos, separator.size(), "\n");
  return text;
}

inline Node* Front(Node* parent, act::Copy copy, int slot, int cost, bool playable,
                   bool selectable) {
  auto* face = Node::create();
  parent->addChild(face, 1);
  auto* b = Brush(face);
  const auto& def = act::Def(copy.kind);
  const auto accent = def.aim != act::Aim::None ? Color4F(.45f, .15f, .095f, 1)
                      : def.cost == 99          ? Color4F(.25f, .17f, .30f, 1)
                                                : pine;
  Cut(b, -78, -112, 162, 217, 11, {.022f, .015f, .012f, .55f});
  Cut(b, -80, -108, 160, 216, 11, ink);
  Cut(b, -77, -105, 154, 210, 10, playable ? gold : brass);
  Cut(b, -74, -102, 148, 204, 9, {.18f, .119f, .095f, 1});
  Cut(b, -70, -98, 140, 196, 8, {.905f, .81f, .615f, 1});
  Cut(b, -67, -94, 134, 85, 7, {.964f, .887f, .716f, 1});
  Cut(b, -72, 70, 144, 31, 6, accent);
  b->drawSolidRect({-70, -10}, {70, 70}, ink);
  b->drawSolidRect({-68, -8}, {68, 68}, {.125f, .188f, .224f, 1});
  Illustration(face, copy.kind, 136, 76, 30);
  auto* trim = Brush(face, 2);
  trim->drawSegment({-69, -10}, {69, -10}, 1, brass);
  Gem(trim, 0, -10, 6, brass);
  Gem(trim, 0, -10, 4, light);
  Disk(trim, {-63, 86}, 21, ink);
  Disk(trim, {-63, 86}, 18.5f, gold);
  Disk(trim, {-63, 86}, 16,
       playable     ? Color4F(.075f, .275f, .30f, 1)
       : selectable ? Color4F(.55f, .115f, .09f, 1)
                    : Color4F(.27f, .21f, .21f, 1));
  Print(face, def.cost == 99 ? "–" : cost < 0 ? "X" : std::to_string(cost), 23, {-63, 87}, 33);
  Print(face, act::Name(copy), 20, {12, 86}, 107, copy.plus ? Color3B(178, 255, 191) : cream);
  Print(face, CardText(copy), 16, {0, -51}, 129, {56, 37, 27}, .5f, 67);
  Cut(trim, -15, -105, 30, 20, 5, ink);
  Print(face, std::to_string((slot + 1) % 10), 14, {0, -95}, 25, ochre);
  if (!selectable) Cut(Brush(face, 6), -78, -106, 156, 212, 10, {.035f, .035f, .065f, .31f});
  return face;
}

struct PileView {
  Node* back = nullptr;
  Label* counter = nullptr;
  void SetCount(int count, float pulse) const {
    back->setScale(1.f + .12f * pulse);
    const auto text = std::to_string(std::max(0, count));
    if (counter->getString() != text) counter->setString(text);
    back->setOpacity(count > 0 ? 255 : 95);
  }
};

inline PileView Pile(Node* owner, Pose at, bool discard) {
  auto* deck = Node::create();
  owner->addChild(deck);
  Place(deck, at);
  auto* b = Brush(deck);
  for (int i = 2; i >= 0; --i) {
    Cut(b, -80 + i * 4.f, -108 - i * 8.f, 160, 216, 11, ink);
    Cut(b, -76 + i * 4.f, -104 - i * 8.f, 152, 208, 10, i ? brass : pine);
  }
  auto* back = Back(deck);
  if (discard) back->setColor({242, 177, 129});
  auto* badge = Brush(owner, 3);
  const Vec2 p(at.x + (discard ? -19 : 19), at.y - 23);
  Disk(badge, p, 12, ink);
  Disk(badge, p, 10.8f, gold);
  Disk(badge, p, 9.8f, ink);
  auto* count = Print(owner, "0", 11, p, 20);
  auto* label = Print(owner, discard ? "弃牌堆" : "抽牌堆", 11, {at.x, 17}, 65);
  label->enableOutline({25, 17, 13, 245}, 2);
  return {back, count};
}
}  // namespace market::hand
