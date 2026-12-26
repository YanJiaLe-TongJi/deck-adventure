#pragma once

#include "impact.h"

namespace duel {
// A visual clock independent of the battle RNG. A lost intent alone is not a
// shield break: only the explicit STUMBLE move cancels a telegraphed charge.
class WardenFrost {
  using V = cocos2d::Vec2;
  using C = cocos2d::Color4F;
  using Pen = cocos2d::DrawNode;
  Pen *night_ = nullptr, *mist_ = nullptr, *ice_ = nullptr, *glow_ = nullptr;
  float time_ = 0, chill_ = 0, dash_ = 2, burst_ = 2, wall_ = 0;
  bool guard_ = false, armed_ = false;
  V target_;
  int shield_ = 0;
  static constexpr float pi = 3.14159265f;
  static float Sat(float a) { return std::clamp(a, 0.f, 1.f); }
  static float Smooth(float a) {
    a = Sat(a);
    return a * a * (3 - 2 * a);
  }
  static float Loop(float a) { return a - std::floor(a); }
  static V Axis(float a) { return V(std::cos(a), std::sin(a)); }
  static void Halo(Pen* p, V v, float w, float h, float a) {
    if (a < .003f) return;
    for (int i = 1; i <= 8; ++i) {
      float r = i / 8.f;
      p->drawSolidCircle(v, r, 0, 24, w, h, {.12f, .68f, 1.f, a * (1 - r) * .28f});
    }
  }
  static void Star(Pen* p, V v, float r, float a) {
    p->drawSolidRect(v - V(1, r), v + V(1, r), {.8f, 1, 1, a});
    p->drawSolidRect(v - V(r, 1), v + V(r, 1), {.57f, .94f, 1, a});
  }
  // Three faces with a hard white edge read clearly on snow as well as rock.
  void Crystal(Pen* p, V base, V tip, float width, float a) {
    if (a < .01f) return;
    V side = (tip - base).getPerp().getNormalized() * width;
    V mid = base + (tip - base) * .33f;
    V l = mid + side, r = mid - side, ridge = mid + side * .21f;
    p->drawTriangle(base, l, tip, {.06f, .30f, .56f, .94f * a});
    p->drawTriangle(base, r, tip, {.37f, .83f, .98f, a});
    p->drawTriangle(l, ridge, tip, {.14f, .59f, .89f, a});
    p->drawTriangle(r, ridge, tip, {.64f, .99f, 1, a});
    p->drawSegment(tip, l, .82f, {.88f, 1, 1, a});
  }
  void Rime(V foot, V eye, V nose, V mouth, V lock) {
    float pulse = .5f + .5f * std::sin(5.8f * time_);
    float f = chill_;
    night_->drawSolidRect({-18, -18}, {978, 558}, {.027f, .075f, .16f, .15f + .24f * f});
    Halo(mist_, foot + V(0, 130), 255, 218, .46f + .47f * f);
    Halo(mist_, foot, 207, 21, .78f);
    Halo(glow_, eye, 23 + f * 39, 8, .57f + f * .58f);
    Halo(glow_, lock, 42 + f * 29, 38 + f * 27, .16f + .16f * pulse + .69f * f);
    Star(glow_, eye, 2 + f * 4, .74f);
    for (int i = 0; i < 53; ++i) {
      float u = Loop(i * .647f + time_ * (.27f + .037f * (i % 6)));
      V p =
          foot + V(Loop(i * .414f) * 415 - 227 + 17 * std::sin(6 * u + i), u * (53 + i * 91 % 221));
      float a = std::sin(pi * u) * (.65f + .28f * f);
      if (i % 5 == 0)
        Star(glow_, p, 2 + i % 4, a);
      else
        mist_->drawSolidRect(p - V(1, 2), p + V(1, 2), {.54f, .9f, 1, a});
    }
    for (int i = 0; i < 13; ++i) {
      float u = Loop(i * .623f + time_ * (.98f + .11f * (i % 5)));
      V p =
          (i % 3 ? mouth : nose) + V(-u * (46 + f * 34 + i % 5 * 6),
                                     u * (i % 3 ? -14 : 9) + u * u * 17 + 5 * std::sin(6 * u + i));
      Halo(glow_, p, 5 + u * 13, 4 + u * 9, (1 - u) * (.23f + .3f * f));
      if (i % 2) Star(glow_, p, 2, (1 - u) * .8f);
    }
    if (f < .03f) return;
    // Frost contracts toward the keyhole, then runs back out along the ground.
    for (int i = 0; i < 26; ++i) {
      float u = Loop(i * .414f + time_ * (.63f + .078f * (i % 5)));
      float a = i * 2.4f + u * 1.45f;
      V p = lock + Axis(a) * ((1 - u) * (87 + i % 7 * 12) + 6);
      float fade = f * std::sin(pi * u);
      glow_->drawSegment(p, p + Axis(a - .59f) * 12, 1, {.25f, .81f, 1, fade * .8f});
      Star(glow_, p, 2 + i % 3, fade);
    }
    for (int i = 0; i < 16; ++i) {
      V p = foot + V(i * 23.f - 187, -4 + i % 3 * 2.f);
      float h = (13 + (i * 37) % 48) * f;
      Crystal(i % 3 ? night_ : ice_, p, p + V((i - 8) * h * .045f, h), h * .22f, .8f * f);
    }
  }
  void Shield(V core, bool cracked) {
    float a = wall_;
    if (a < .01f) return;
    float s = .45f + .55f * a;
    Halo(glow_, core, 79, 128, .71f * a);
    V vertices[6];
    for (int i = 0; i < 6; ++i) {
      V dir = Axis(pi * .5f + i * pi / 3);
      vertices[i] = core + V(dir.x * 48, dir.y * 90) * s;
    }
    for (int i = 0; i < 6; ++i) {
      V p = vertices[i], q = vertices[(i + 1) % 6];
      ice_->drawTriangle(core, p, q, {.05f, .37f + .05f * (i % 3), .71f, .54f * a});
      ice_->drawSegment(p, q, 3.1f, {.18f, .78f, .94f, .98f * a});
      glow_->drawSegment(p, q, 1.45f, {.89f, 1, 1, a});
      ice_->drawSegment(core + (p - core) * .8f, core + (q - core) * .8f, 1,
                        {.71f, .97f, 1, .81f * a});
      V d = Axis(pi * .5f + i * pi / 3), b = d.getPerp();
      V u = core + d * (26 * s);
      glow_->drawSegment(core, u, 1.52f, {.75f, 1, 1, a});
      for (float k : {-1.f, 1.f})
        glow_->drawSegment(u - d * 11, u + d * (-4) + b * (k * 6), 1.12f, {.76f, 1, 1, a});
      if (cracked && i % 2 == 0) {
        V prev = core;
        for (int j = 1; j <= 5; ++j) {
          V v = core + (p - core) * (j * .2f) + b * (j == 5 ? 0.f : j % 2 ? 5.f : -6.f);
          ice_->drawSegment(prev, v, 2.4f, {.024f, .11f, .24f, a});
          ice_->drawSegment(prev + V(2, 1), v + V(2, 1), .85f, {1, 1, 1, a});
          prev = v;
        }
      }
    }
    for (int i = -2; i <= 2; ++i) {
      V p = core + V(19.f * i, -91);
      Crystal(ice_, p, p + V(i * 11.f, 25.f + (i * i * 23) % 37), 10, a);
    }
  }
  void Shatter(V core) {
    const float t = burst_;
    float a = 1 - Smooth((t - .21f) / .47f);
    Halo(glow_, core, 122, 156, 1.9f * Sat(1 - t / .24f));
    for (int i = 0; i < 43; ++i) {
      V d = Axis(i * 2.4f);
      V p = core + V(20 * d.x, 59 * d.y) + d * (t * (161 + i * 107 % 329)) +
            V(0, 102 * t - 553 * t * t);
      if (p.y < 155) continue;
      V u = Axis(i * 1.84f + t * (i % 2 ? 9 : -13));
      if (i % 3)
        Crystal(ice_, p - u * 6, p + u * (8 + i % 14), 3.f + i % 5, a);
      else
        Star(glow_, p, 3 + i % 4, a);
      glow_->drawSegment(p, p - d * 24, 1, {.36f, .85f, 1, a * .77f});
    }
  }
  V Rush(V foot, cocos2d::Sprite* body, Pen* shadow) {
    const float t = dash_, impact = t - kContact;
    float drive = Sat((t - .04f) / (kContact - .04f));
    float x = foot.x + 19 * Smooth(t / .044f) - (foot.x + 19 - target_.x - 147) * drive * drive;
    V pos(x + (foot.x - x) * Smooth((impact - .094f) / .32f), foot.y + 10 * std::sin(drive * pi));
    body->setPosition(pos);
    shadow->setPosition(pos.x, foot.y);
    float a = drive * (1 - Smooth(impact / .38f));
    if (a > .01f) {
      for (int i = 0; i < 34; ++i) {
        float s = Loop(i * .573f + t * 3);
        V p = pos + V(11 + 327 * s, 8 + i * 67 % 191);
        mist_->drawSegment(p, p + V(62 + i * 29 % 139, 12), i % 3 + 1.f,
                           {.35f, .81f, 1, a * (1 - s)});
      }
      Halo(mist_, pos + V(80, 67), 224, 90, .88f * a);
    }
    if (impact >= 0) {
      Halo(glow_, target_, 119, 130, 1.1f * a);
      for (int i = 0; i < 18; ++i) {
        float u = Sat((impact + .067f - i * .007f) / .12f);
        if (u <= 0) continue;
        V p(target_.x - 61 + 24 * i, foot.y - 6 + float(i % 3) * 4);
        float h = (43 + i * 31 % 92) * u;
        Crystal(i < 6 ? ice_ : night_, p, p + V(-h * .52f, h), 10 + float(i % 5), a);
      }
    }
    return pos;
  }

 public:
  void Load(cocos2d::Node* parent) {
    *this = WardenFrost{};
    auto layer = [parent](int z, bool add) {
      auto* p = Pen::create();
      if (add) p->setBlendFunc(cocos2d::BlendFunc::ADDITIVE);
      parent->addChild(p, z);
      return p;
    };
    night_ = layer(-3, false);
    mist_ = layer(-2, true);
    ice_ = layer(457, false);
    glow_ = layer(459, true);
  }
  bool Armed() const { return armed_; }
  void Charge(V target, float delay) {
    target_ = target;
    dash_ = -delay;
  }
  void Step(float dt, const act::Enemy& foe, int frame, cocos2d::Sprite* body, Pen* shadow, V foot,
            Effects& fx) {
    static constexpr int joints[24][4][2] = {
        // eye, nose, mouth (frost breath), lock (keyhole). 192x192 local frame, origin top left, y
        // down.
        // idle
        {{62, 64}, {33, 71}, {37, 82}, {96, 118}},
        {{61, 63}, {32, 70}, {36, 80}, {94, 117}},
        {{60, 61}, {31, 66}, {35, 78}, {93, 115}},
        {{60, 60}, {31, 65}, {35, 77}, {92, 114}},
        {{61, 61}, {32, 66}, {36, 78}, {93, 115}},
        {{62, 63}, {33, 69}, {37, 81}, {95, 117}},
        {{63, 65}, {34, 72}, {38, 84}, {97, 118}},
        {{63, 65}, {34, 73}, {39, 84}, {97, 119}},
        // attack
        {{66, 72}, {38, 82}, {44, 92}, {96, 122}},
        {{76, 92}, {51, 108}, {58, 116}, {101, 125}},
        {{69, 101}, {47, 120}, {56, 128}, {107, 126}},
        {{45, 97}, {25, 118}, {35, 126}, {102, 112}},
        {{44, 98}, {20, 116}, {30, 128}, {94, 117}},
        {{48, 92}, {22, 106}, {30, 120}, {87, 127}},
        {{57, 77}, {28, 85}, {33, 98}, {86, 124}},
        {{62, 64}, {33, 71}, {37, 82}, {96, 118}},
        // hurt
        {{71, 61}, {42, 65}, {45, 78}, {96, 111}},
        {{84, 58}, {54, 57}, {54, 72}, {101, 109}},
        {{82, 60}, {53, 59}, {53, 75}, {107, 111}},
        {{73, 72}, {44, 76}, {47, 90}, {111, 120}},
        {{62, 83}, {35, 94}, {40, 105}, {107, 128}},
        {{57, 81}, {30, 93}, {36, 103}, {99, 126}},
        {{59, 71}, {30, 80}, {35, 90}, {94, 122}},
        {{62, 64}, {33, 71}, {37, 82}, {96, 118}},
    };
    night_->clear();
    mist_->clear();
    ice_->clear();
    glow_->clear();
    if (frame < 0 || frame >= 24 || !body->isVisible() || !foe.Alive()) return;
    const auto& id = act::NextMove(foe).id;
    if (!guard_ && id == "WARDEN_GUARD") fx.BossCue(Sound::IceForm, foot.x, .85f);
    if (armed_ && id == "WARDEN_STUMBLE") burst_ = -kContact;
    guard_ = id == "WARDEN_GUARD";
    if (!armed_ && id == "WARDEN_CHARGE") shield_ = foe.block;
    armed_ = id == "WARDEN_CHARGE";
    time_ = std::fmod(time_ + dt, 600.f);
    dash_ += dt;
    if (burst_ < 0 && burst_ + dt >= 0) fx.BossCue(Sound::IceBreak, foot.x - 170, .95f);
    burst_ += dt;
    float power = armed_ ? 1.f : guard_ ? .62f : 0;
    chill_ += (power - chill_) * Sat(dt * 7);
    if (armed_)
      wall_ = Sat(wall_ + dt * 5);
    else if (burst_ >= 0)
      wall_ = 0;
    V pivot = dash_ >= 0 && dash_ < .58f ? Rush(foot, body, shadow) : body->getPosition();
    auto joint = [&](int k) {
      const auto& j = joints[frame][k];
      return pivot + V(j[0] - 96.f, 160.f - j[1]) * body->getScale();
    };
    Rime(pivot, joint(0), joint(1), joint(2), joint(3));
    V core = foot + V(-171, 89);
    Shield(core, foe.block < shield_);
    if (burst_ >= 0 && burst_ < .68f) Shatter(core);
  }
};
}  // namespace duel
