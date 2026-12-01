#pragma once
#include <cmath>

#include "view/adventure_art.h"
#include "view/ui.h"

namespace arena::motion {
using namespace cocos2d;
inline Node* Face(Node* parent, int x, int y, int w, int h) {
  auto* node = Node::create();
  node->setContentSize({float(w), float(h)});
  node->setAnchorPoint({.5f, .5f});
  node->setPosition(x + w * .5f, y + h * .5f);
  parent->addChild(node, 2);
  return node;
}
inline void Back(DrawNode* c, int x, int y, int w, int h) {
  ui::Panel(c, x, y, w, h, 0x374955, 0xc6a06b);
  Vec2 mid(x + w * .5f, y + h * .5f), a(w * .23f, 0), b(0, h * .28f);
  Color4F gold(.93f, .76f, .48f, 1);
  c->drawLine(mid + a, mid + b, gold);
  c->drawLine(mid + b, mid - a, gold);
  c->drawLine(mid - a, mid - b, gold);
  c->drawLine(mid - b, mid + a, gold);
}
inline void Deal(Node* face, Vec2 deck, int order, float pause = 0) {
  const auto size = face->getContentSize();
  auto* back = DrawNode::create();
  face->addChild(back, 10);
  Back(back, 0, 0, int(size.width), int(size.height));
  float delay = pause + .045f * order;
  back->runAction(Sequence::create(DelayTime::create(delay + .08f), ScaleTo::create(.10f, 0, 1),
                                   RemoveSelf::create(), nullptr));
  Vec2 finish = face->getPosition();
  face->setPosition(deck);
  face->setScale(.18f);
  face->setRotation(-16);
  face->runAction(Sequence::create(DelayTime::create(delay),
                                   Spawn::create(EaseSineOut::create(MoveTo::create(.25f, finish)),
                                                 EaseBackOut::create(ScaleTo::create(.25f, 1.f)),
                                                 RotateTo::create(.23f, 0), nullptr),
                                   nullptr));
}
inline void Lift(Node* face) {
  face->setLocalZOrder(4);
  face->runAction(Spawn::create(EaseSineOut::create(MoveBy::create(.13f, {0, 9})),
                                ScaleTo::create(.13f, 1.05f), nullptr));
}
inline void Aim(DrawNode* pen, Vec2 from, Vec2 to, float time, bool locked) {
  pen->clear();
  Color4F tint = locked ? Color4F(1.f, .51f, .28f, 1) : Color4F(1.f, .87f, .58f, 1);
  const Color4F shadow(.13f, .08f, .10f, .95f);
  Vec2 control = (from + to) * .5f + Vec2(0, 48);
  float drift = std::fmod(time * 1.4f, 1.f);
  for (int i = 0; i < 15; ++i) {
    float t = (i + drift) / 15, u = 1 - t;
    Vec2 p = from * (u * u) + control * (2 * u * t) + to * (t * t);
    pen->drawSolidCircle(p, 2.8f, 0, 7, shadow);
    pen->drawSolidCircle(p, 1.9f, 0, 7, tint);
  }
  Vec2 d = (to - control).getNormalized(), n(-d.y, d.x);
  pen->drawTriangle(to + d * 2, to - d * 13 + n * 6, to - d * 13 - n * 6, shadow);
  pen->drawTriangle(to, to - d * 11 + n * 4, to - d * 11 - n * 4, tint);
  if (locked) {
    float r = 16 + 2 * std::sin(time * 6);
    for (int i = 0; i < 4; ++i) {
      float angle = i * 1.5707963f;
      Vec2 v(std::cos(angle), std::sin(angle));
      pen->drawSegment(to + v * r, to + v * (r + 6), 1.3f, tint);
    }
    for (int sx : {-1, 1})
      for (int sy : {-1, 1}) {
        Vec2 corner = to + Vec2(sx * (r + 11), sy * (r + 8));
        Vec2 h = corner - Vec2(8 * sx, 0), v = corner - Vec2(0, 8 * sy);
        pen->drawSegment(corner, h, 2.25f, shadow);
        pen->drawSegment(corner, v, 2.25f, shadow);
        pen->drawSegment(corner, h, 1.15f, tint);
        pen->drawSegment(corner, v, 1.15f, tint);
      }
  }
}
inline void Impact(Node* scene, Vec2 pos) {
  auto* flash = DrawNode::create();
  flash->drawCircle({0, 0}, 13, 0, 18, false, {1, .79f, .43f, 1});
  for (int j = 0; j < 8; ++j) {
    float a = j * .785398f;
    Vec2 d(std::cos(a), std::sin(a));
    flash->drawSegment(d * 14, d * 19, 1.2f, {1, .83f, .52f, 1});
  }
  flash->setPosition(pos);
  flash->setScale(.4f);
  scene->addChild(flash, 35);
  flash->runAction(
      Sequence::create(Spawn::create(ScaleTo::create(.22f, 1.6f), FadeOut::create(.22f), nullptr),
                       RemoveSelf::create(), nullptr));
}
inline void Cast(Node* scene, int picture, Vec2 from, Vec2 to, const std::vector<Vec2>& hits = {}) {
  auto* card = Face(scene, 0, 0, 52, 65);
  card->setLocalZOrder(34);
  card->setPosition(from);
  card->setCascadeOpacityEnabled(true);
  auto* frame = DrawNode::create();
  card->addChild(frame);
  ui::Panel(frame, 0, 0, 52, 65, 0x352b2c, 0xe7be79);
  CardPicture(frame, picture, 3, 6, 46, 54);
  card->runAction(Sequence::create(
      Spawn::create(MoveBy::create(.085f, {0, 13}), ScaleTo::create(.085f, 1.12f), nullptr),
      Spawn::create(EaseSineIn::create(MoveTo::create(.18f, to)), ScaleTo::create(.18f, .32f),
                    RotateTo::create(.18f, 12), FadeTo::create(.18f, 150), nullptr),
      CallFunc::create([scene, to, hits] {
        if (hits.empty())
          Impact(scene, to);
        else
          for (auto p : hits) Impact(scene, p);
      }),
      RemoveSelf::create(), nullptr));
}
}  // namespace arena::motion
