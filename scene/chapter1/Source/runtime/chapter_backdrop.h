#pragma once
#include "market_render.h"

namespace market {
// The chapter plate and ambient shader depend on no map, actor or fight state.
class ChapterBackdrop final : public Node {
 public:
  static ChapterBackdrop* Create(const Size& viewport) {
    auto* node = new ChapterBackdrop();
    if (!node->init()) {
      node->release();
      throw std::runtime_error("Cannot create chapter backdrop");
    }
    node->autorelease();
    auto* image = Sprite::createWithTexture(PixelTexture("chapter1_battlefield"));
    image->setAnchorPoint(Vec2::ZERO);
    image->setScaleX(viewport.width / image->getContentSize().width);
    image->setScaleY(viewport.height / image->getContentSize().height);
    node->addChild(image);
    auto* state = new backend::ProgramState(
        BuildStageProgram("chapter field", canyon_shaders::lens_vert, chapter_field_frag));
    image->setProgramState(state);
    state->release();
    node->state_ = state;
    node->clock_ = state->getUniformLocation("u_clock");
    node->setCameraMask(kUI, true);
    return node;
  }
  void SetClock(float time) { state_->setUniform(clock_, &time, sizeof(time)); }

 private:
  backend::ProgramState* state_ = nullptr;
  backend::UniformLocation clock_{};
};
}  // namespace market
