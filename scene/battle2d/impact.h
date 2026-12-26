#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

#include "animation.h"
#include "audio/sfx.h"

namespace duel {
// Presentation only. Times are measured from blade contact, never from a
// card drag or host queue admission. The hand, rules and network keep running.
enum class Blow { Cut, Incoming, Deflect, Guard, Skill, Pulse };
struct Contact {
  cocos2d::Vec2 source, point;
  Blow kind = Blow::Cut;
  float age = -kContact;
  int amount = 0;
  bool strong = false, pierce = false, lethal = false, lead = true;
  bool echo = false;
  unsigned seed = 0;
  bool wind = false, struck = false, flame = false, frost = false;
};

class Effects {
  using V = cocos2d::Vec2;
  using C = cocos2d::Color4F;
  using Brush = cocos2d::DrawNode;
  static constexpr float pi = 3.14159265f;
  static float Unit(float x) { return std::clamp(x, 0.f, 1.f); }
  static float Sq(float x) { return x * x; }
  static float Out(float x) { return 1 - Sq(1 - Unit(x)); }
  static V Axis(float angle) { return {std::cos(angle), std::sin(angle)}; }
  static C Alpha(C c, float a) {
    c.a *= Unit(a);
    return c;
  }
  // Hash for fixed spark directions. No calls to the game RNG.
  static float Scatter(unsigned n) {
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    n ^= n >> 16;
    return float(n & 65535u) / 65535.f;
  }

 public:
  explicit Effects(const std::filesystem::path& checks) {
    if (!checks.empty()) {
      muted_ = true;
      sound_.SetMuted(true);
      if (std::filesystem::exists(checks / "record") ||
          std::filesystem::exists(checks / "frames") || std::filesystem::exists(checks / "poses") ||
          std::filesystem::exists(checks / "dragon") || std::filesystem::exists(checks / "warden"))
        events_.open(checks / "impact.tsv", std::ios::trunc);
    }
  }
  void VolumeKey() {
    muted_ = !muted_;
    sound_.SetMuted(muted_);
    if (!muted_) sound_.Warmup();
  }
  void SetClock(double time) { clock_ = time; }
  void BossCue(Sound sound, float x, float gain) { Cue(sound, x, gain, 0); }
  void Reset() {
    hits_.clear();
    sound_.Reset();
    tint_ = 0.f;
    shake_ = {};
    under_ = light_ = ink_ = numbers_ = nullptr;
  }
  void Load(cocos2d::Node* root) {
    sound_.Warmup();
    auto layer = [root](int z, bool add) {
      auto* pen = Brush::create();
      if (add) pen->setBlendFunc(cocos2d::BlendFunc::ADDITIVE);
      root->addChild(pen, z);
      return pen;
    };
    under_ = layer(-2, true);
    light_ = layer(490, true);
    ink_ = layer(492, false);
    numbers_ = layer(525, false);
  }
  void Queue(Contact c) {
    c.seed = ++nonce_;
    hits_.push_back(c);
  }
  bool Finishing() const {
    for (const auto& c : hits_)
      if (c.lethal && c.age < .235f) return true;
    return false;
  }
  void Step(float dt, cocos2d::Node* root, cocos2d::Sprite* plate) {
    under_->clear();
    light_->clear();
    ink_->clear();
    numbers_->clear();
    shake_ = {};
    tint_ = 0;
    for (auto& c : hits_) {
      c.age += dt;
      const bool buff = c.kind == Blow::Guard || c.kind == Blow::Skill;
      if (!buff && !c.echo && c.lead && c.kind != Blow::Pulse && !c.wind && c.age >= -.087f) {
        c.wind = true;
        Cue(c.flame ? Sound::Flame : c.frost ? Sound::IceRush : Sound::Swing, c.source.x,
            (c.flame || c.frost) ? .90f : (c.strong ? .70f : .56f), c.seed);
      }
      if (c.age < 0) {
        if (!c.flame && !c.frost && !buff && c.kind != Blow::Pulse && !c.echo) Approach(c);
        continue;
      }
      if (!c.struck) {
        c.struck = true;
        if (c.lead) {
          const Sound sound = c.kind == Blow::Guard                            ? Sound::Guard
                              : c.kind == Blow::Skill || c.kind == Blow::Pulse ? Sound::Magic
                              : c.kind == Blow::Deflect                        ? Sound::Block
                              : c.kind == Blow::Incoming                       ? Sound::Enemy
                              : c.strong                                       ? Sound::Heavy
                                                                               : Sound::Slash;
          Cue(sound, c.point.x, buff ? .64f : c.echo ? .59f : .94f, c.seed);
          if (c.pierce) Cue(Sound::Break, c.point.x, .63f, c.seed + 1);
          if (c.lethal) Cue(Sound::Defeat, c.point.x, .70f, c.seed + 2);
        }
      }
      if (c.age > .63f) continue;
      if (buff)
        Aura(c);
      else
        Impact(c);
      if (c.amount > 0) Numeral(c);
    }
    hits_.erase(
        std::remove_if(hits_.begin(), hits_.end(), [](const Contact& c) { return c.age > .63f; }),
        hits_.end());
    // Keep the battle UI, hand and aim coordinates completely stationary.
    root->setPosition(std::round(shake_.x), std::round(shake_.y));
    plate->setScale(3.f * (1.f + .026f * tint_));
    const auto value = static_cast<GLubyte>(255 - 62 * tint_);
    plate->setColor(cocos2d::Color3B(value, value, GLubyte(255 - 42 * tint_)));
  }

 private:
  void Cue(Sound s, float x, float gain, unsigned variation) {
    const float pan = std::clamp((x - 480.f) / 880.f, -.48f, .48f);
    sound_.Fire(s, pan, gain, variation);
    if (events_.is_open())
      events_ << clock_ << ' ' << int(s) << ' ' << pan << ' ' << gain << ' ' << variation
              << std::endl;
  }
  // Radial falloff, edge-light and a tapered core. All geometry uses screen
  // space, with no temporary textures or per-spark nodes.
  void Bloom(V p, float radius, C color, float amount, Brush* layer = nullptr) {
    if (amount <= .001f) return;
    auto* brush = layer ? layer : light_;
    for (int i = 1; i <= 20; ++i) {
      const float t = float(i) / 20;
      brush->drawSolidCircle(p, radius * t, 0, 24, Alpha(color, amount * (1 - t) * .115f));
    }
  }
  static void Ray(Brush* g, V a, V b, float width, C color, float belly = .36f) {
    V axis = b - a;
    if (axis.lengthSquared() < .05f || width <= 0 || color.a <= .001f) return;
    V perp = V(-axis.y, axis.x).getNormalized() * width;
    V p = a + axis * belly;
    g->drawTriangle(a, p - perp, p + perp, color);
    g->drawTriangle(p + perp, p - perp, b, color);
  }
  static C Tone(const Contact& c) {
    if (c.kind == Blow::Deflect || c.kind == Blow::Guard) return {.25f, .79f, 1.f, 1};
    if (c.kind == Blow::Incoming) return {1.f, .24f, .12f, 1};
    if (c.kind == Blow::Skill || c.kind == Blow::Pulse) return {.68f, .42f, 1.f, 1};
    if (c.strong) return {1.f, .35f, .055f, 1};
    return {1.f, .64f, .13f, 1};
  }
  void Approach(const Contact& c) {
    const float age = c.age + kContact;
    if (age < 0) return;
    const float back = Unit(age / .075f);
    const C col = Tone(c);
    Bloom(c.source, 30 + back * 14, col, back * .48f);
    if (age < .09f) return;
    const float u = Unit((age - .09f) / (kContact - .09f));
    const V delta = c.point - c.source;
    const float dir = delta.x > 0 ? 1.f : -1.f;
    // A narrow crescent thrown from the blade, its two trailing edges
    // converge at the actual victim, even for a rear teammate.
    V p = c.source + delta * (u * u) + V(0, 16 * std::sin(pi * u));
    const float size = .55f + u * .45f;
    V last;
    for (int i = 0; i <= 12; i++) {
      const float v = (i - 6) / 6.f;
      V next = p + V(-dir * (27 * v * v + 10 * v), 49 * v) * size;
      if (i) {
        const float w = (1 - v * v) * size;
        light_->drawSegment(last, next, 1.2f + 4 * w, Alpha(col, .40f));
        ink_->drawSegment(last, next, .45f + w * 1.4f, {1, .97f, .80f, .96f});
      }
      last = next;
    }
    for (int i = -1; i <= 1; i++) {
      V head = p + V(-4 * dir * std::abs(i), i * 14.f);
      V tail = head + V(-dir * (42 + 76 * u - i * i * 34), -6.f - i * 8.f);
      Ray(light_, tail, head, 4, Alpha(col, .58f), .85f);
      Ray(ink_, tail, head, 1, {1, .94f, .74f, .84f}, .85f);
    }
  }
  // Let the tail of the sword cut remain visible across the contact frames.
  void Trail(const Contact& c, float power, C col) {
    const float u = Unit(c.age / .145f);
    if (c.echo || u >= 1 || c.kind == Blow::Pulse) return;
    const V d = c.point - c.source;
    const float dir = d.x < 0 ? -1.f : 1.f;
    const float arc = std::min(24.f, std::abs(d.x) * .096f);
    const float alpha = Sq(1 - u);
    const auto path = [&](float q, float curve) {
      return c.source + d * q + V(0, curve * 4.f * q * (1 - q) - 7 * (1 - q));
    };
    for (int band = 0; band < 3; band++) {
      const float s = .09f + band * .09f, start = s + u * (1 - s);
      const float h = arc * (band == 0 ? -.57f : band == 1 ? .32f : -1.04f);
      const float weight = (band == 0 ? 2.3f : 1.f) * power;
      V prev = path(start, h);
      for (int j = 1; j <= 12; ++j) {
        const float q = start + (1 - start) * j / 12.f;
        const V p = path(q, h);
        const float w = weight * std::sqrt(float(j) / 12.f);
        light_->drawSegment(prev, p, w * 2.4f, Alpha(col, alpha * .29f));
        ink_->drawSegment(prev, p, w * .44f,
                          Alpha(band == 0 ? C(1, .96f, .76f, 1) : col, alpha * .9f));
        prev = p;
      }
    }
    for (int i = 0; i < 9; i++) {
      const unsigned id = c.seed * 67 + i * 13;
      V head = path(.12f + .78f * Scatter(id), -arc * .58f) +
               V(dir * u * 26, (i % 2 ? 1 : -1) * (5 + Scatter(id + 1) * 16));
      Ray(ink_, head - V(dir * (14 + 37 * Scatter(id + 2)), i % 2 ? 2.f : -2.f), head, 1.06f,
          Alpha(col, .92f * alpha), .86f);
    }
  }
  void Impact(const Contact& c) {
    const float t = c.age;
    const bool block = c.kind == Blow::Deflect;
    const float dir = c.point.x < c.source.x ? -1.f : 1.f;
    const float power = (c.strong || c.lethal ? 1.24f : block ? .76f : 1.f) * (c.echo ? .74f : 1.f);
    const float freeze = c.strong || c.lethal ? .085f : .055f;
    const V p = c.point;
    const C col = Tone(c);
    const C hot(1, .98f, .85f, 1);
    const float blast = Unit(1 - std::max(0.f, t - freeze) / .115f);
    const float tail = Unit(1 - t / .39f);
    const float kick = power * Unit(1 - t / .16f);
    if (kick > 0 && c.lead) {
      const float dx = dir * (c.strong ? 4.6f : 3.5f) * kick * std::cos(80 * t);
      if (std::abs(dx) > std::abs(shake_.x)) shake_ = {dx, kick * 2.3f * std::cos(97 * t + .6f)};
    }
    tint_ = std::max(tint_, std::min(1.f, power * (c.strong ? 1.f : .85f) * Unit(1 - t / .21f)));
    Trail(c, power, col);
    Bloom(p, 108 * power, col, .70f * tail, under_);
    Bloom(p, 68 * power, col, blast);
    Bloom(p, 35 * power, hot, blast * .76f);
    if (blast > 0) {
      // A bright cutting edge, followed by the much shorter cross flare.
      const float angle = (c.seed % 2 ? .82f : -.89f) + dir * .09f;
      const V blade = Axis(angle);
      const float len = (block ? 43 : 94) * power * (.62f + .38f * Out(t / .06f));
      const float w = power * blast;
      const V a = p - blade * (len * .90f), b = p + blade * len;
      Ray(light_, a, b, 12 * w, Alpha(col, .55f * blast), .47f);
      Ray(ink_, a, b, 4.1f * w, Alpha(col, .92f * blast), .47f);
      Ray(ink_, a, b, 2.0f * w, Alpha(hot, blast), .47f);
      for (int i = 0; i < 7; i++) {
        const V d = Axis(angle + float(i) * .8976f + .14f);
        const float l = (i % 2 == 0 ? 51.f : 27.f) * power * blast;
        Ray(light_, p - d * 4, p + d * l, 6 * w, Alpha(col, blast), .15f);
        Ray(ink_, p - d * 3, p + d * (l * .87f), 2.6f * w, Alpha(hot, blast), .12f);
      }
    }
    // Broken guard shards are cyan even when damage bleeds through to HP.
    if (block || c.pierce) Shield(p, t, c.pierce);
    const int n = c.lethal ? 27 : c.strong ? 22 : c.echo ? 9 : 14;
    for (int i = 0; i < n; ++i) {
      int id = int(c.seed % 1301) * 101 + i * 13;
      const float span = .19f + Scatter(id) * .23f + (c.lethal ? .14f : 0);
      if (t >= span) continue;
      const float u = t / span;
      const V d = Axis(2 * pi * (i + Scatter(id + 1)) / n);
      const float reach = power * (38 + 86 * Scatter(id + 2));
      const V drift = V(dir * 24 * u, (-55 * u + 12) * u);
      const V head = p + drift + d * (reach * Out(u) + 12);
      const V back = head - d * ((i % 3 == 0 ? 24 : 12) * Sq(1 - u) + 1.7f);
      const float fade = Unit(2.1f * (1 - u));
      const C shard = i % 3 == 0 && c.pierce ? C(.20f, .83f, 1.f, 1) : col;
      Ray(light_, back, head, 3.2f * fade, Alpha(shard, .64f * fade));
      Ray(ink_, back, head, 1.55f * fade, Alpha(i % 3 ? shard : hot, fade), .62f);
      if ((i % 3 == 0 || c.lethal) && fade > .3f)
        ink_->drawSolidRect(head - V(1, 1), head + V(1, 1), Alpha(hot, fade));
    }
  }
  void Shield(V p, float t, bool broken) {
    if (t >= .36f) return;
    const float size = Out(t / .095f), fade = Unit((.36f - t) / .19f);
    const C ice(.26f, .83f, 1, fade);
    for (int i = 0; i < 6; i++) {
      const float a = pi * i / 3.f + pi / 6;
      const V offset = broken ? Axis(a + pi / 6) * (t * 103) : V::ZERO;
      const float r = 28 + 12 * size;
      V u = p + offset + Axis(a) * r, v = p + offset + Axis(a + pi / 3) * r;
      light_->drawTriangle(p + offset, u, v, Alpha(ice, .27f));
      light_->drawSegment(u, v, 3, Alpha(ice, .56f));
      ink_->drawSegment(u, v, 1, ice);
    }
  }
  void Aura(const Contact& c) {
    const float t = c.age, fade = Unit((.44f - t) / .26f);
    if (fade <= 0) return;
    auto col = Tone(c);
    Bloom(c.point, 88, col, .73f * fade, under_);
    if (c.kind == Blow::Guard) Shield(c.point + V(18, 0), t, false);
    for (int i = 0; i < 10; i++) {
      float u = Unit(t / .47f + .17f * Scatter(c.seed + i));
      V p = c.point + V(51.f * std::cos(i * 2.4f), u * 97 - 54);
      Ray(light_, p - V(0, 18), p + V(0, 7), 1.9f, Alpha(col, fade));
      Ray(ink_, p - V(4, 0), p + V(4, 0), .9f, Alpha(C(1, 1, 1, 1), fade));
    }
  }
  // Small slanted bitmap figures remain crisp in the 960x540 design space.
  // Show only an authoritative total, once even on a multi-strike card.
  void Numeral(const Contact& c) {
    constexpr unsigned char glyph[10][7] = {
        {14, 27, 27, 27, 27, 27, 14}, {4, 12, 28, 12, 12, 12, 31}, {14, 27, 3, 6, 12, 24, 31},
        {30, 3, 3, 14, 3, 3, 30},     {6, 14, 30, 22, 31, 6, 6},   {31, 24, 30, 3, 3, 27, 14},
        {7, 12, 24, 30, 27, 27, 14},  {31, 3, 6, 6, 12, 12, 12},   {14, 27, 27, 14, 27, 27, 14},
        {14, 27, 27, 15, 3, 6, 28}};
    const float t = c.age, fade = Unit((.54f - t) / .15f);
    if (fade <= 0) return;
    const bool shield = c.kind == Blow::Deflect || c.kind == Blow::Guard;
    const float size = (c.strong || c.lethal ? 4.f : 3.1f) * (1 + .25f * Unit(1 - t / .12f));
    const auto text = std::to_string(c.amount);
    const float dir = c.point.x > 480 ? -1.f : 1.f;
    const float width = (int(text.size()) * 6 - 1) * size;
    const float x =
        std::round(std::clamp(c.point.x + dir * (64 + 28 * t) - width * .5f, 5.f, 950 - width));
    const float y =
        std::round(std::min(387.f, c.point.y + 12 + 36 * Out(t / .16f) - 19 * Sq(t / .62f)));
    for (int pass = 0; pass < 2; pass++) {
      const float edge = pass ? 0 : 2.f;
      for (int i = 0; i < int(text.size()); i++)
        for (int v = 0; v < 7; v++) {
          const int row = glyph[text[i] - '0'][v];
          const float b = y + (6 - v) * size;
          C color(1.f, .98f, .84f, fade);
          if (v >= 3)
            color = shield                     ? C(.40f, .9f, 1.f, fade)
                    : c.kind == Blow::Incoming ? C(1, .40f, .24f, fade)
                                               : C(1, v < 5 ? .86f : .65f, .26f, fade);
          for (int j = 0; j < 5;) {
            if (!(row & (16 >> j))) {
              ++j;
              continue;
            }
            const int left = j;
            while (j < 5 && (row & (16 >> j))) ++j;
            const float a = x + (i * 6 + left) * size + int((6 - v) * .63f);
            numbers_->drawSolidRect({a - edge, b - edge * 1.4f},
                                    {a + (j - left) * size + edge + .3f, b + size + edge + .25f},
                                    pass ? color : C(.083f, .045f, .065f, fade));
          }
        }
    }
  }
  Sfx sound_;
  bool muted_ = false;
  std::ofstream events_;
  double clock_ = 0;
  unsigned nonce_ = 0;
  std::vector<Contact> hits_;
  Brush *under_ = nullptr, *light_ = nullptr, *ink_ = nullptr, *numbers_ = nullptr;
  float tint_ = 0;
  V shake_;
};
}  // namespace duel
