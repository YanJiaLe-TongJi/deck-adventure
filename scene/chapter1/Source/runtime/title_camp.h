#pragma once

#include "scene/battle2d/arena.h"

namespace market {
// A camp on a ledge in front of a chapter painting. Only the idle cells of
// the original two-layer atlas are used. The animation never reads game RNG.
class Campfire {
  using Color = Color4F;
  DrawNode *ridge_ = nullptr, *fire_ = nullptr, *glow_ = nullptr;
  Sprite *sky_ = nullptr, *body_ = nullptr, *scarf_ = nullptr;
  int chapter_ = 0, cell_ = -1;

  static float Loop(float u) { return u - std::floor(u); }
  static void Light(DrawNode* pen, Vec2 at, float w, float h, float power) {
    for (int i = 1; i < 13; ++i) {
      const float r = i / 12.f;
      pen->drawSolidCircle(at, r, 0, 32, w, h, {1, .41f, .063f, power * (1 - r) * .18f});
    }
  }
  // Positions follow the same three-screen-pixels grid as the scenery.
  void Rock(float x, float y, float size, Color stone) {
    ridge_->drawSolidRect({x - size, y - size * .4f}, {x + size, y + size * .25f}, stone);
    ridge_->drawSolidRect({x - size * .65f, y}, {x + size * .65f, y + size * .50f}, stone);
    ridge_->drawSolidRect({x - size * .65f, y + size * .32f}, {x + size * .44f, y + size * .5f},
                          {.72f, .42f, .24f, .56f});
  }
  void Foreground() {
    const Color black{.047f, .047f, .097f, 1}, purple{.135f, .103f, .157f, 1};
    for (int i = 0; i < 181; ++i) {
      const float x = 420 + i * 3.f;
      const float y = 3.f * std::floor((92 - std::max(0.f, 563 - x) * .48f +
                                        4 * std::sin(i * .21f) + 2 * std::cos(i * .38f)) /
                                       3);
      const float mid = y - 11 - (i * 13 % 5) * 3.f;
      ridge_->drawSolidRect({x, 0}, {x + 3, y}, black);
      ridge_->drawSolidRect({x, mid}, {x + 3, y}, purple);
      ridge_->drawSolidRect({x, y - 4}, {x + 3, y}, {.35f, .22f, .22f, 1});
      if (i % 3) ridge_->drawSolidRect({x, y}, {x + 3, y + 3}, {.63f, .35f, .16f, 1});
      if (i % 9 == 0) Rock(x, y - 19, 10 + (i % 11), {.085f, .071f, .122f, 1});
    }
    // Strata and tufts break the silhouette at the edges of the ridge.
    for (int i = 0; i < 27; ++i) {
      const float x = 484 + (i * 197) % 489;
      float y = std::min(71.f, 23.f + (x - 476) * .56f) - (i * 13 % 46);
      float w = 8 + i * 73 % 45;
      ridge_->drawSolidRect({x, y}, {x + w, y + 3}, purple);
      ridge_->drawSolidRect({x + w * .5f, y - 3}, {x + w + 4, y}, purple);
    }
    for (int i = 0; i < 23; ++i) {
      float x = i < 10 ? 476 + i * 12.f : 862 + 8 * (i - 10);
      float y = 88 - std::max(0.f, 565 - x) * .46f;
      for (int b = 0; b < 5; ++b) {
        const float h = 7 + (i * 31 + b * 27) % 21;
        Vec2 bottom{x, y - 6};
        ridge_->drawTriangle(bottom - Vec2(3, 0), bottom + Vec2(3, 0), {x + (b - 2) * 6, y + h},
                             b % 2 ? purple : black);
      }
    }
    for (int i = 0; i < 9; ++i) Rock(762 + i * 10.f, 96 + float(i * 23 % 5), 6 + i % 5, purple);
    ridge_->drawSegment({775, 107}, {824, 97}, 5, black);
    ridge_->drawSegment({784, 97}, {826, 108}, 5, black);
    ridge_->drawSegment({784, 100}, {824, 111}, 1.5f, {.62f, .25f, .095f, 1});
    ridge_->drawSolidCircle({662, 90}, 1, 0, 24, 76, 7, {.025f, .01f, .06f, .75f});
  }

 public:
  void Build(Scene* owner) {
    sky_ = Sprite::createWithTexture(duel::Arena::Texture("DUEL_1_5"));
    sky_->setAnchorPoint({0, 1});
    owner->addChild(sky_);
    Landscape(1);
    auto shade = LayerGradient::create({8, 11, 27, 0}, {9, 9, 22, 230}, {0, -1});
    shade->setContentSize({960, 540});
    owner->addChild(shade, 1);
    ridge_ = DrawNode::create();
    owner->addChild(ridge_, 2);
    Foreground();
    auto* sheet = duel::Arena::Texture("DUEL_LAYERS_TRAVELER");
    for (int i = 0; i < 2; ++i) {
      auto* layer = Sprite::createWithTexture(sheet, {0, 576.f * i, 192, 192});
      layer->setAnchorPoint({.5f, 32.f / 192});
      layer->setPosition(659, 90);
      layer->setScale(2.25f);
      owner->addChild(layer, 4 - i);
      if (i)
        scarf_ = layer;
      else
        body_ = layer;
    }
    fire_ = DrawNode::create();
    owner->addChild(fire_, 5);
    glow_ = DrawNode::create();
    glow_->setBlendFunc(BlendFunc::ADDITIVE);
    owner->addChild(glow_, 6);
    // Fade the painted sky into the menu without a visible panel edge.
    auto* side = LayerGradient::create({8, 12, 27, 253}, {10, 12, 29, 0}, {1, 0});
    side->setContentSize({610, 540});
    owner->addChild(side, 7);
    auto* depth = LayerGradient::create({4, 9, 24, 210}, {12, 19, 35, 0}, {1, 0});
    depth->setContentSize({552, 540});
    owner->addChild(depth, 8);
    auto* shadeBottom = LayerGradient::create({8, 10, 24, 245}, {8, 10, 24, 0}, {0, 1});
    shadeBottom->setContentSize({960, 73});
    owner->addChild(shadeBottom, 8);
  }
  void Landscape(int n) {
    if (n == chapter_) return;
    chapter_ = n;
    auto* tex = duel::Arena::Texture(n == 3 ? "DUEL_3_24" : n == 2 ? "DUEL_2_1" : "DUEL_1_5");
    sky_->setTexture(tex);
    sky_->setTextureRect({0, 0, 320, 180});
    sky_->setScale(n == 3 ? 3.52f : 3.6f);
    sky_->setPosition(n == 3 ? 0 : -18, n == 3 ? 563 : 548);
    sky_->setColor(n == 1 ? Color3B(245, 214, 201) : Color3B(220, 213, 225));
  }
  void Animate(float t) {
    const int frame = int(t * 6.66667f) % 8;
    if (frame != cell_) {
      cell_ = frame;
      body_->setTextureRect({192.f * cell_, 0, 192, 192});
      scarf_->setTextureRect({192.f * cell_, 576, 192, 192});
    }
    glow_->clear();
    fire_->clear();
    const float pulse = .85f + .09f * std::sin(9 * t) + .06f * std::sin(21 * t);
    Light(glow_, {799, 115}, 135, 115, pulse);
    Light(glow_, {799, 93}, 114, 18, pulse * .85f);
    if (chapter_ == 1) Light(glow_, {683, 427}, 121, 111, .25f + .04f * std::sin(t));
    int tick = int(t * 12);
    for (int i = -6; i <= 6; ++i) {
      float height = (7 - std::abs(i)) * (.62f + .4f * std::sin(i * 4 + tick * 1.4f)) + 5 +
                     3 * std::sin(i * 1.6f - tick * .57f);
      for (int j = 0; j < int(height); ++j) {
        const float u = j / height;
        const float x =
            798 + 4 * i + 4 * std::round(u * std::sin(i * .62f + tick * .55f + j * .42f) * 2);
        const float y = 105 + 4 * j;
        const Color c = u > .78f   ? Color(.95f, .21f, .03f, .88f)
                        : u > .47f ? Color(1, .50f, .05f, 1)
                                   : Color(1, .88f, .34f, 1);
        fire_->drawSolidRect({x, y}, {x + 4, y + 4}, c);
      }
    }
    for (int i = 0; i < 63; ++i) {
      const float u = Loop(i * .618f + t * (.11f + .049f * (i % 8)));
      const float x =
          800 + (Loop(i * .4267f) - .5f) * 53 - u * (51 + i * 67 % 183) + 10 * std::sin(u * 8 + i);
      const float y = 119 + u * (47 + i * 47 % 298);
      float a = std::sin(u * 3.14159f);
      const float r = i % 4 ? 1 : 2;
      glow_->drawSolidRect({x - r, y - r}, {x + r, y + r}, {1, .58f, .13f, a});
      if (i % 7 == 0) Light(glow_, {x, y}, 8, 8, a * .52f);
    }
  }
};
}  // namespace market