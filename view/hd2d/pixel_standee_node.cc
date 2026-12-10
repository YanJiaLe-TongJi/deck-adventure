#include "view/hd2d/pixel_standee_node.h"

#include <algorithm>
#include <cmath>

namespace arena::hd2d {
namespace backend = cocos2d::backend;
using cocos2d::AABB;
using cocos2d::BlendFunc;
using cocos2d::Color3B;
using cocos2d::Node;
using cocos2d::Quaternion;
using cocos2d::Ray;
using cocos2d::Rect;
using cocos2d::Texture2D;
using cocos2d::Vec3;
using cocos2d::Vec4;
namespace {
constexpr float kPi = 3.14159265f;
constexpr float kPoseSeconds = .38f;
constexpr float kHitSeconds = .18f;
}  // namespace

PixelStandeeNode* PixelStandeeNode::Create(const StandeeArt& art, backend::Program* program,
                                           Texture2D* radial) {
  auto* node = new PixelStandeeNode();
  if (!node->init() || !node->InitArt(art, program, radial)) {
    node->release();
    return nullptr;
  }
  node->autorelease();
  return node;
}

bool PixelStandeeNode::InitArt(const StandeeArt& art, backend::Program* program,
                               Texture2D* radial) {
  if (!art.sheet || !program || !radial || art.frames < 1 || art.frames > 4 ||
      art.pixels_per_unit <= 0 ||
      static_cast<int>(art.sheet->getContentSizeInPixels().width) % art.frames != 0)
    return false;
  frames_ = art.frames;
  cell_ = art.sheet->getContentSize();
  cell_.width /= frames_;
  const float scale = CC_CONTENT_SCALE_FACTOR() / art.pixels_per_unit;
  width_ = cell_.width * scale;
  height_ = cell_.height * scale;
  SetPixelSampler(art.sheet);
  body_ = WorldSprite::Create(art.sheet, true);
  ghost_ = WorldSprite::Create(art.sheet, false);
  shadow_ = WorldSprite::Create(radial, false);
  aura_ = WorldSprite::Create(radial, false);
  pivot_ = Node::create();
  if (!body_ || !ghost_ || !shadow_ || !aura_ || !pivot_) return false;
  addChild(shadow_);
  addChild(ghost_);
  addChild(pivot_);
  pivot_->addChild(body_);
  pivot_->addChild(aura_);
  setCameraMask(kWorldMask, true);
  for (auto* sprite : {body_, ghost_}) {
    sprite->setAnchorPoint({.5f, 0});
    sprite->setScale(scale);
    sprite->setFlippedX(art.flip_x);
    sprite->setRotation3D({art.tilt_degrees, 0, 0});
  }
  SetFrame(0);
  auto* state = new backend::ProgramState(program);
  body_->setProgramState(state);
  state->release();  // The Sprite owns its own instance of all actor-specific uniforms.
  ambient_ = state->getUniformLocation("u_ambientTint");
  flash_ = state->getUniformLocation("u_flashColor");
  float pma = art.sheet->hasPremultipliedAlpha() ? 1.f : 0.f;
  state->setUniform(state->getUniformLocation("u_premultiplied"), &pma, sizeof(pma));
  SetAmbient({1, 1, 1});
  const Vec4 clear_flash(1, 1, 1, 0);
  state->setUniform(flash_, &clear_flash, sizeof(clear_flash));
  shadow_->setColor(Color3B::BLACK);
  shadow_->setOpacity(158);
  shadow_->setScaleX(.85f * width_ / radial->getContentSize().width);
  shadow_->setScaleY(.36f * width_ / radial->getContentSize().height);
  ghost_->setVisible(false);
  aura_->setBlendFunc(BlendFunc::ADDITIVE);
  aura_->setPosition3D({0, height_ * .47f, .055f});
  aura_->setVisible(false);
  SetGround(Vec3::ZERO);
  scheduleUpdate();
  return true;
}

void PixelStandeeNode::SetGround(Vec3 foot, Vec3 normal) {
  setPosition3D(foot);
  ground_normal_ = normal.y > .01f ? normal.getNormalized() : Vec3::UNIT_Y;
  // Local XY decal: align its +Z face with the slope normal.
  Vec3 axis;
  Vec3::cross(Vec3::UNIT_Z, ground_normal_, &axis);
  Quaternion rotation;
  Quaternion::createFromAxisAngle(axis.getNormalized(),
                                  std::acos(std::clamp(ground_normal_.z, -1.f, 1.f)), &rotation);
  shadow_->setRotationQuat(rotation);
  shadow_->setPosition3D(ground_normal_ * .012f);
}

void PixelStandeeNode::SetFrame(int frame) {
  if (frame_ == frame) return;
  frame_ = frame;
  const Rect rect(frame * cell_.width, 0, cell_.width, cell_.height);
  body_->setTextureRect(rect);
  ghost_->setTextureRect(rect);
}

void PixelStandeeNode::SetAmbient(const Vec3& tint) {
  body_->getProgramState()->setUniform(ambient_, &tint, sizeof(tint));
}

void PixelStandeeNode::Play(Motion motion, Vec3 toward) {
  motion_ = motion;
  toward.y = 0;
  direction_ = toward.lengthSquared() > .0001f ? toward.getNormalized() : Vec3::UNIT_X;
  remaining_ = kPoseSeconds;
}

void PixelStandeeNode::FlashHit() { hit_time_ = kHitSeconds; }

void PixelStandeeNode::update(float dt) {
  if (!isVisible()) return;
  if (frames_ > 1) {
    idle_time_ = std::fmod(idle_time_ + dt, frames_ * .24f);
    SetFrame(std::min(frames_ - 1, static_cast<int>(idle_time_ / .24f)));
  }
  if (remaining_ <= 0 && hit_time_ <= 0) return;
  remaining_ = std::max(0.f, remaining_ - dt);
  hit_time_ = std::max(0.f, hit_time_ - dt);
  const float phase = 1.f - remaining_ / kPoseSeconds;
  const float pulse = remaining_ > 0 ? std::sin(kPi * phase) : 0.f;
  const bool rush = motion_ == Motion::kRush;
  const bool melee = rush || motion_ == Motion::kStrike;
  Vec3 travel = direction_ * (melee ? pulse * height_ * (rush ? .65f : .28f) : 0.f);
  travel.y = -(travel.x * ground_normal_.x + travel.z * ground_normal_.z) / ground_normal_.y;
  shadow_->setPosition3D(travel + ground_normal_ * .012f);
  const float hit = hit_time_ / kHitSeconds;
  const float shake = std::sin(hit * 5 * kPi) * hit * width_ * .06f;
  pivot_->setPosition3D(travel +
                        Vec3(shake, motion_ == Motion::kRally ? height_ * .08f * pulse : 0, 0));
  const Vec4 flash(1, 1, 1, hit);
  body_->getProgramState()->setUniform(flash_, &flash, sizeof(flash));
  ghost_->setVisible(rush && pulse > .05f);
  if (ghost_->isVisible()) {
    ghost_->setPosition3D(travel * .38f - Vec3(0, 0, .025f));
    ghost_->setOpacity(static_cast<uint8_t>(90 * pulse));
  }
  aura_->setVisible(!melee && pulse > .01f);
  if (aura_->isVisible()) {
    const bool guard = motion_ == Motion::kGuard;
    aura_->setColor(guard                      ? Color3B(86, 196, 255)
                    : motion_ == Motion::kCast ? Color3B(196, 115, 255)
                                               : Color3B(255, 190, 87));
    aura_->setOpacity(static_cast<uint8_t>(180 * pulse));
    const float diameter = height_ * (guard ? 1.3f : .8f + .6f * phase);
    aura_->setScale(diameter / aura_->getContentSize().width);
  }
}

Vec3 PixelStandeeNode::HeadWorld() const {
  Vec3 head(cell_.width * .5f, cell_.height, 0);
  body_->getNodeToWorldTransform().transformPoint(&head);
  return head;
}

AABB PixelStandeeNode::WorldBounds() const {
  const float half_depth = .025f * cell_.width;
  AABB box({0, 0, -half_depth}, {cell_.width, cell_.height, half_depth});
  box.transform(body_->getNodeToWorldTransform());
  return box;
}

bool PixelStandeeNode::Intersects(const Ray& ray, float* distance) const {
  if (!isVisible()) return false;
  *distance = 0.f;  // Cocos 4 does not set the output when the origin lies inside.
  return ray.intersects(WorldBounds(), distance);
}
}  // namespace arena::hd2d
