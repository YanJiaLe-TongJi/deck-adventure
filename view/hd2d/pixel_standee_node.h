#ifndef DECK_ADVENTURE_VIEW_HD2D_PIXEL_STANDEE_NODE_H_
#define DECK_ADVENTURE_VIEW_HD2D_PIXEL_STANDEE_NODE_H_

#include "view/hd2d/render_support.h"

namespace arena::hd2d {

enum class Motion { kStrike, kRush, kGuard, kCast, kRally };

struct StandeeArt {
  cocos2d::Texture2D* sheet = nullptr;  // Horizontal strip of equal, untrimmed cells.
  int frames = 1;
  float pixels_per_unit = 32.f;
  bool flip_x = false;
  float tilt_degrees = -6.f;
};

class PixelStandeeNode final : public cocos2d::Node {
 public:
  static PixelStandeeNode* Create(const StandeeArt& art, cocos2d::backend::Program* program,
                                  cocos2d::Texture2D* radial);
  // The root is the foot pivot. normal is the sampled terrain normal (Y up).
  void SetGround(cocos2d::Vec3 foot, cocos2d::Vec3 normal = {0, 1, 0});
  void SetAmbient(const cocos2d::Vec3& tint);
  void Play(Motion motion, cocos2d::Vec3 toward);
  void FlashHit();
  cocos2d::Vec3 HeadWorld() const;
  cocos2d::AABB WorldBounds() const;
  bool Intersects(const cocos2d::Ray& ray, float* distance) const;
  void update(float dt) override;

 private:
  bool InitArt(const StandeeArt& art, cocos2d::backend::Program* program,
               cocos2d::Texture2D* radial);
  void SetFrame(int frame);
  WorldSprite* body_ = nullptr;
  WorldSprite* shadow_ = nullptr;
  WorldSprite* ghost_ = nullptr;
  WorldSprite* aura_ = nullptr;
  cocos2d::Node* pivot_ = nullptr;
  cocos2d::backend::UniformLocation flash_, ambient_;
  cocos2d::Size cell_;
  cocos2d::Vec3 ground_normal_{0, 1, 0}, direction_{1, 0, 0};
  float height_ = 0, width_ = 0, idle_time_ = 0, remaining_ = 0, hit_time_ = 0;
  int frames_ = 1, frame_ = -1;
  Motion motion_ = Motion::kStrike;
};
}  // namespace arena::hd2d

#endif  // DECK_ADVENTURE_VIEW_HD2D_PIXEL_STANDEE_NODE_H_
