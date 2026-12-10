#pragma once
#include <functional>

#include "view/ui_geometry.h"

namespace arena::ui {
inline bool PageTurning(cocos2d::Node* scene) {
  return scene->getChildByName("page-curtain") != nullptr;
}

// Swap the two owners only while the curtain is opaque.
inline void Shutter(cocos2d::Node* scene, bool opening, std::function<void()> finished) {
  auto* veil = cocos2d::LayerColor::create({12, 18, 23, 255}, 640, 360);
  scene->addChild(veil, 100, "page-curtain");
  veil->setOpacity(opening ? 255 : 0);
  auto* fade = cocos2d::FadeTo::create(.15f, opening ? 0 : 255);
  veil->runAction(cocos2d::Sequence::create(cocos2d::EaseSineInOut::create(fade),
                                            cocos2d::CallFunc::create([veil, finished] {
                                              veil->removeFromParent();
                                              finished();
                                            }),
                                            nullptr));
}
}  // namespace arena::ui
