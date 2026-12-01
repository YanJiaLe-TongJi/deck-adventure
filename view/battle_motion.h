#pragma once
#include <algorithm>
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
// The hit area stays in the resting fan while the visible face moves above it.
constexpr int kPoseAction = 7812;
inline void Pose(Node* face, Vec2 position, float angle, float scale, bool animate) {
  face->stopActionByTag(kPoseAction);
  if (!animate) {
    face->setPosition(position);
    face->setScale(scale);
    face->setRotation(angle);
    return;
  }
  auto* action = Spawn::create(EaseSineOut::create(MoveTo::create(.13f, position)),
                               EaseSineOut::create(ScaleTo::create(.13f, scale)),
                               EaseSineOut::create(RotateTo::create(.13f, angle)), nullptr);
  action->setTag(kPoseAction);
  face->runAction(action);
}
inline void Fan(Node* face, Vec2 origin, int slot, int count, int focus, bool animate) {
  float offset = (slot - (count - 1) * .5f) * (count > 5 ? 4.f / (count - 1) : 1.f);
  bool raised = slot == focus;
  float shift = focus < 0 || raised
                    ? 0.f
                    : (slot < focus ? -1.f : 1.f) * (std::abs(slot - focus) == 1 ? 15.f : 6.f);
  face->setLocalZOrder(raised ? 18 : 2 + slot);
  Pose(face, origin + Vec2(shift, raised ? 32.f : -1.7f * offset * offset),
       raised ? 0.f : offset * 4.f, raised ? 1.23f : 1.f, animate);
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
  float angle = face->getRotation();
  face->setPosition(deck);
  face->setScale(.18f);
  face->setRotation(-16);
  auto* travel = Sequence::create(DelayTime::create(delay),
                                  Spawn::create(EaseSineOut::create(MoveTo::create(.25f, finish)),
                                                EaseBackOut::create(ScaleTo::create(.25f, 1.f)),
                                                RotateTo::create(.23f, angle), nullptr),
                                  nullptr);
  travel->setTag(kPoseAction);
  face->runAction(travel);
}
inline void TargetCorners(DrawNode* pen, const Rect& box) {
  const Color4F outline(.20f, .12f, .06f, 1), gold(1.f, .79f, .27f, 1);
  for (int sx : {-1, 1}) {
    for (int sy : {-1, 1}) {
      const Vec2 corner(sx > 0 ? box.getMinX() : box.getMaxX(),
                        sy > 0 ? box.getMinY() : box.getMaxY());
      Vec2 horizontal(float(sx), 0), vertical(0, float(sy));
      auto bracket = [&](Vec2 origin, float length, float width, Color4F color) {
        Vec2 joint = origin + (horizontal + vertical) * width;
        pen->drawTriangle(origin, origin + horizontal * length, joint, color);
        pen->drawTriangle(origin, joint, origin + vertical * length, color);
      };
      bracket(corner - (horizontal + vertical), 12.f, 4.f, outline);
      bracket(corner, 10.f, 2.6f, gold);
    }
  }
}
inline void Aim(DrawNode* pen, Vec2 from, Vec2 to, float time, const Rect& target) {
  pen->clear();
  const bool locked = target.size.width > 0;
  if (locked) TargetCorners(pen, target);
  if ((to - from).lengthSquared() < 36) return;
  const Color4F shadow(.19f, .055f, .075f, .98f);
  const Color4F fill = locked ? Color4F(.98f, .29f, .19f, 1) : Color4F(.83f, .23f, .21f, 1);
  const Color4F light = locked ? Color4F(1, .68f, .39f, 1) : Color4F(.99f, .46f, .32f, 1);
  Vec2 control(from.x + (to.x - from.x) * .16f, std::max(from.y, to.y) + 24.f);
  float drift = std::fmod(time * 1.5f, 1.f);
  int count = std::clamp(int((to - from).length() / 8.f), 6, 26);
  for (int i = 0; i < count; ++i) {
    float t = (i + drift) / count, u = 1.f - t;
    Vec2 p = from * (u * u) + control * (2 * u * t) + to * (t * t);
    Vec2 d = ((control - from) * u + (to - control) * t).getNormalized(), n(-d.y, d.x);
    float w = 2.6f + 3.8f * t;
    Vec2 left = p - d * 3 + n * w, right = p - d * 3 - n * w, nose = p + d * 3;
    pen->drawTriangle(left, nose + d * 2, right, shadow);
    pen->drawTriangle(left, nose, right, fill);
    pen->drawSegment(left, nose, .6f, light);
  }
  Vec2 d = (to - control).getNormalized(), n(-d.y, d.x);
  float size = locked ? 14.f + std::sin(time * 6.f) : 12.f;
  pen->drawTriangle(to + d * 3, to - d * size + n * size * .78f, to - d * size - n * size * .78f,
                    shadow);
  pen->drawTriangle(to, to - d * size + n * size * .66f, to - d * size - n * size * .66f, fill);
  pen->drawSegment(to - d * size + n * size * .66f, to, .85f, light);
}
// Keep the preview until the card or target changes; resolving a copied fight can draw cards.
template <class Estimate>
inline void DamagePreview(DrawNode* aim, const Rect& target, int key, Estimate estimate) {
  auto* old = aim->getChildByName("damage-preview");
  if (old && old->getTag() == key && target.size.width > 0) return;
  if (old) old->removeFromParent();
  if (target.size.width <= 0) return;
  auto* badge = DrawNode::create();
  aim->addChild(badge, 1, "damage-preview");
  badge->setTag(key);
  int damage = estimate();
  if (damage < 0) return;
  badge->setPosition(target.getMidX(), target.getMaxY() - 9);
  ui::Panel(badge, -27, -6, 54, 13, 0x39242b, 0xcb9972);
  ui::Text(badge, "预计 " + std::to_string(damage), 0, 1, 10, 0xffdcad, ui::Align::kCenter);
}
inline void DamageNumber(Node* scene, Vec2 position, int damage) {
  auto* number = Node::create();
  number->setPosition(position);
  number->setCascadeOpacityEnabled(true);
  scene->addChild(number, 40);
  auto text = damage ? "-" + std::to_string(damage) : std::string("0");
  ui::Text(number, text, 1, -1, 19, 0x24171a, ui::Align::kCenter);
  ui::Text(number, text, 0, 0, 19, damage ? 0xffa08a : 0xafccd6, ui::Align::kCenter);
  number->runAction(Sequence::create(
      Spawn::create(EaseSineOut::create(MoveBy::create(.52f, {0, 20})),
                    Sequence::create(DelayTime::create(.30f), FadeOut::create(.22f), nullptr),
                    nullptr),
      RemoveSelf::create(), nullptr));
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
inline void Cast(Node* scene, int picture, Vec2 from, Vec2 to, const std::vector<Vec2>& hits = {},
                 Node* face = nullptr, Vec2 discard = {449, 120}) {
  auto* card = face;
  if (card) {
    card->retain();
    card->stopAllActions();
    card->removeFromParent();
    scene->addChild(card);
    card->release();
  } else {
    card = Face(scene, 0, 0, 52, 65);
    auto* frame = DrawNode::create();
    card->addChild(frame);
    ui::Panel(frame, 0, 0, 52, 65, 0x352b2c, 0xe7be79);
    CardPicture(frame, picture, 3, 6, 46, 54);
  }
  card->setPosition(from);
  card->setLocalZOrder(34);
  card->setCascadeOpacityEnabled(true);
  Vec2 played(245, 185);
  ccBezierConfig arc{{played.x + 76, played.y + 28}, {discard.x - 32, discard.y + 50}, discard};
  card->runAction(Sequence::create(
      Spawn::create(EaseSineOut::create(MoveTo::create(.13f, played)),
                    ScaleTo::create(.13f, face ? .84f : 1.2f), RotateTo::create(.13f, 0), nullptr),
      CallFunc::create([scene, to, hits] {
        if (hits.empty())
          Impact(scene, to);
        else
          for (auto p : hits) Impact(scene, p);
      }),
      DelayTime::create(.06f),
      Spawn::create(EaseSineIn::create(BezierTo::create(.23f, arc)), ScaleTo::create(.23f, .12f),
                    RotateTo::create(.23f, 22), FadeTo::create(.23f, 100), nullptr),
      RemoveSelf::create(), nullptr));
}
}  // namespace arena::motion
