#pragma once

#include <string>

namespace cocos2d {
class Animate3D;
}

namespace arena::p3d {

struct ActorVisual {
  std::string model;
  float height;
};

struct ClipVisual {
  std::string take;
  float impact;  // Normalized time within the take.
  std::string file;
  int start_frame = 0;
  int end_frame = 0;
  float fps = 30.f;
};

struct ActionVisual {
  std::string action;
  std::string vfx;
};

struct EffectVisual {
  std::string icon;
  std::string vfx;
  unsigned int color;
};

const ActorVisual& Actor(const std::string& id);
const ClipVisual& Clip(const std::string& action);
const ClipVisual& ActorClip(const std::string& actor, const std::string& action);
cocos2d::Animate3D* MakeAnimation(const std::string& actor, const std::string& action);
const ActionVisual& CardAction(const std::string& id);
const ActionVisual& IntentAction(const std::string& id);
const EffectVisual& StatusVisual(const std::string& id);
const EffectVisual& RelicVisual(const std::string& id);
std::string Prop(const std::string& id);

}  // namespace arena::p3d
