#pragma once
#include <functional>

#include "view/pixel_art.h"

namespace arena::ui {
inline bool PageTurning(cocos2d::Node* scene) {
  return scene->getChildByName("page-curtain") != nullptr;
}

// Two stepped stone leaves meet at a brass seam. Both scenes share the same
// opaque midpoint, including push/pop where the two pages have different owners.
inline void Shutter(cocos2d::Node* scene, bool opening, std::function<void()> finished) {
  constexpr float width = 360, duration = 0.16f;
  auto* layer = cocos2d::Node::create();
  scene->addChild(layer, 100, "page-curtain");
  auto* left = cocos2d::DrawNode::create();
  auto* right = cocos2d::DrawNode::create();
  layer->addChild(left);
  layer->addChild(right);
  for (int i = 0; i < 18; ++i) {
    const int seam = 302 + i * 2;
    Box(left, 0, i * 20, seam + 1, 20, 0x242429);
    Box(left, seam - 5, i * 20, 4, 20, 0x593f35);
    Box(left, seam - 1, i * 20, 2, 20, 0xc09a63);
    Box(right, seam + 1, i * 20, 640 - seam, 20, 0x1c2025);
    Box(right, seam + 1, i * 20, 3, 20, 0x463a32);
  }
  left->setPositionX(opening ? 0 : -width);
  right->setPositionX(opening ? 0 : width);
  auto motion = [=](float x) -> cocos2d::ActionInterval* {
    auto* move = cocos2d::MoveTo::create(duration, {x, 0});
    if (opening) return cocos2d::EaseSineOut::create(move);
    return cocos2d::EaseSineIn::create(move);
  };
  left->runAction(motion(opening ? -width : 0));
  right->runAction(cocos2d::Sequence::create(motion(opening ? width : 0),
                                             cocos2d::CallFunc::create([layer, finished] {
                                               layer->removeFromParent();
                                               finished();
                                             }),
                                             nullptr));
}
}  // namespace arena::ui
