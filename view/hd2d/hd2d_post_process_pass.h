#ifndef DECK_ADVENTURE_VIEW_HD2D_HD2D_POST_PROCESS_PASS_H_
#define DECK_ADVENTURE_VIEW_HD2D_HD2D_POST_PROCESS_PASS_H_

#include "view/hd2d/render_support.h"

namespace arena::hd2d {
class HD2DPostProcessPass final : public cocos2d::Node {
 public:
  static HD2DPostProcessPass* Create();
  bool Resize(cocos2d::Size design, const cocos2d::Viewport& viewport);
  void BeginWorld(cocos2d::Renderer* renderer);
  void EndWorld(cocos2d::Renderer* renderer);
  void SetOvertime(int tier, bool snap = false);
  void update(float dt) override;

 private:
  cocos2d::RefPtr<cocos2d::backend::Program> program_;
  cocos2d::RenderTexture* target_ = nullptr;
  cocos2d::GroupCommand world_group_;
  cocos2d::Size design_, capture_;
  cocos2d::backend::UniformLocation grade_uniform_;
  float grade_ = 0, target_grade_ = 0;
};
}  // namespace arena::hd2d

#endif  // DECK_ADVENTURE_VIEW_HD2D_HD2D_POST_PROCESS_PASS_H_
