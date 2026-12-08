#include "view/hd2d/hd2d_post_process_pass.h"

#include <algorithm>
#include <cmath>

namespace arena::hd2d {
namespace backend = cocos2d::backend;
using cocos2d::BlendFunc;
using cocos2d::Camera;
using cocos2d::Director;
using cocos2d::Rect;
using cocos2d::Renderer;
using cocos2d::RenderTexture;
using cocos2d::Size;
using cocos2d::Vec2;
using cocos2d::Vec4;
using cocos2d::Viewport;

HD2DPostProcessPass* HD2DPostProcessPass::Create() {
  auto* pass = new HD2DPostProcessPass();
  pass->program_ = LoadProgram("hd2d_postprocess");
  if (!pass->init() || !pass->program_ ||
      !pass->Resize(Director::getInstance()->getWinSize(), Camera::getDefaultViewport())) {
    pass->release();
    return nullptr;
  }
  pass->autorelease();
  pass->scheduleUpdate();
  return pass;
}

bool HD2DPostProcessPass::Resize(Size design, const Viewport& viewport) {
  const float csf = CC_CONTENT_SCALE_FACTOR();
  if (viewport.w == 0 || viewport.h == 0 || design.width <= 0 || design.height <= 0) {
    return target_ != nullptr;
  }
  const int width = std::max(1, static_cast<int>(std::round(viewport.w / csf)));
  const int height = std::max(1, static_cast<int>(std::round(viewport.h / csf)));
  const Size capture(width, height);
  if (capture.equals(capture_) && design.equals(design_)) return true;
  auto* next = RenderTexture::create(width, height, backend::PixelFormat::RGBA8888,
                                     backend::PixelFormat::D24S8);
  if (!next) return false;
  next->setAutoDraw(false);
  next->setKeepMatrix(true);
  auto* surface = next->getSprite();  // Already flipped on the project's OpenGL backend.
  auto* texture = surface->getTexture();
  SetPixelSampler(texture);
  surface->setTextureRect(Rect(0, 0, width, height));
  surface->setPosition(design.width * .5f, design.height * .5f);
  surface->setScaleX(design.width / width);
  surface->setScaleY(design.height / height);
  surface->setBlendFunc(BlendFunc::DISABLE);
  auto* state = new backend::ProgramState(program_);
  surface->setProgramState(state);
  state->release();
  const Vec2 texel(1.f / texture->getPixelsWide(), 1.f / texture->getPixelsHigh());
  const Vec2 extent(static_cast<int>(width * csf) * texel.x,
                    static_cast<int>(height * csf) * texel.y);
  const Vec4 focus(.50f, .205f, .27f, 4.5f * height * csf / 720.f);
  state->setUniform(state->getUniformLocation("u_texelSize"), &texel, sizeof(texel));
  state->setUniform(state->getUniformLocation("u_uvExtent"), &extent, sizeof(extent));
  state->setUniform(state->getUniformLocation("u_focus"), &focus, sizeof(focus));
  grade_uniform_ = state->getUniformLocation("u_overtime");
  state->setUniform(grade_uniform_, &grade_, sizeof(grade_));
  if (target_) removeChild(target_);
  addChild(next);
  target_ = next;
  capture_ = capture;
  design_ = design;
  return true;
}

void HD2DPostProcessPass::BeginWorld(Renderer* renderer) {
  target_->beginWithClear(.105f, .145f, .205f, 1.f, 1.f);
  // RenderTexture's bind/clear/unbind callbacks live at global Z=0. Keep ALL sorted 3D
  // commands in a nested group between them, or they execute before the FBO bind.
  world_group_.init(0);
  renderer->addCommand(&world_group_);
  renderer->pushGroup(world_group_.getRenderQueueID());
}

void HD2DPostProcessPass::EndWorld(Renderer* renderer) {
  renderer->popGroup();
  target_->end();
}

void HD2DPostProcessPass::SetOvertime(int tier, bool snap) {
  target_grade_ = static_cast<float>(std::clamp(tier, 0, 2));
  if (snap) {
    grade_ = target_grade_;
    target_->getSprite()->getProgramState()->setUniform(grade_uniform_, &grade_, sizeof(grade_));
  }
}

void HD2DPostProcessPass::update(float dt) {
  if (grade_ == target_grade_) return;
  grade_ += (target_grade_ - grade_) * (1.f - std::exp(-5.f * dt));
  if (std::abs(grade_ - target_grade_) < .001f) grade_ = target_grade_;
  target_->getSprite()->getProgramState()->setUniform(grade_uniform_, &grade_, sizeof(grade_));
}
}  // namespace arena::hd2d
