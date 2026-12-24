#pragma once

#include "wartable_render.h"

namespace market::wartable {
inline constexpr int kSnowCount = 128, kGustCount = 24;
inline constexpr int kEmberCount = 50, kSparkCount = 12, kAshCount = 18;

inline Texture2D* WinterParticleTexture(bool gust) {
  constexpr int size = 64;
  std::vector<unsigned char> bytes;
  bytes.reserve(size * size * 4);
  for (int j = 0; j < size; ++j)
    for (int i = 0; i < size; ++i) {
      const float x = (2 * i + 1.f) / size - 1, y = (2 * j + 1.f) / size - 1;
      float alpha = 0;
      if (gust) {
        const float bend = .34f * x * x - .11f * x;
        const float body = std::exp(-std::pow((y - bend) * 6.5f, 2.f));
        const float wisps = .27f * std::exp(-std::pow((y - bend + .28f) * 10.f, 2.f));
        alpha = (body + wisps) * std::pow(std::max(0.f, 1 - x * x), 1.6f);
      } else {
        const float r = std::hypot(x, y), angle = std::atan2(y, x);
        const float limb = std::pow(std::abs(std::cos(angle * 3)), 21.f);
        const float branch = std::pow(std::abs(std::cos(angle * 6 + 12 * r)), 12.f) *
                             std::exp(-std::pow((r - .52f) * 8.f, 2.f));
        alpha = (limb + .61f * branch + std::exp(-r * r * 32.f)) * (1 - Ease((r - .51f) / .43f));
      }
      bytes.insert(bytes.end(), {232, 247, 255, static_cast<unsigned char>(255 * std::min(1.f, alpha))});
    }
  return Texture(size, size, bytes);
}

class TableWeather {
 public:
  void Build(Node* parent, Workshop& workshop, bool forge = false) {
    forge_ = forge;
    auto* flake = workshop.Image(forge ? "ember_particle.png" : "snowflake_particle.png");
    auto* streak = workshop.Image(forge ? "spark_streak.png" : "wind_streak.png");
    if (!flake) flake = forge ? workshop.disk() : WinterParticleTexture(false);
    if (!streak) streak = forge ? workshop.disk() : WinterParticleTexture(true);
    unsigned seed = 820731u;
    const auto random = [&] {
      seed = 1664525u * seed + 1013904223u;
      return float(seed >> 8) / 16777216.f;
    };
    const int count = forge ? kEmberCount + kSparkCount + kAshCount : kSnowCount + kGustCount;
    for (int i = 0; i < count; ++i) {
      const bool ash = forge && i >= kEmberCount + kSparkCount;
      const bool gust = !ash && i >= (forge ? kEmberCount : kSnowCount);
      auto* texture = ash ? workshop.smoke() : gust ? streak : flake;
      particles_.push_back({workshop.Sprite(parent, texture, true, {1, 1, 1, 0}), random(),
                            random(), random(), random(), gust, ash});
    }
  }
  void Open() { fade_ = 0; }
  void Tick(float dt, const Quaternion& rotation, float cover) {
    time_ += dt;
    fade_ = std::min(1.f, fade_ + dt * 2.6f);
    const float opacity = Ease(fade_) * cover;
    for (const auto& p : particles_) {
      if (forge_) {
        const float cycle = p.phase + time_ * (p.ash ? .13f : p.gust ? .76f : .26f + .18f * p.size);
        const float u = cycle - std::floor(cycle), wave = std::sin(time_ * 1.48f + p.phase * 11);
        const float rise = .04f + u * (.82f + .72f * p.height);
        const float x = (p.height - .5f) * 5.45f + u * (.11f + wave * .19f);
        const float z = (p.depth - .5f) * 3.33f + .1f * wave;
        const float size = p.ash ? .18f + .31f * u : p.gust ? .088f : .016f + .022f * p.size;
        const float alpha = opacity * Ease(9 * u) * Ease(4 * (1 - u));
        p.model.root->setPosition3D({x, rise, z});
        p.model.root->setRotationQuat(rotation * Quaternion(Vec3::UNIT_Z, 1.33f + .22f * wave));
        p.model.root->setScaleX(size);
        p.model.root->setScaleY(p.gust ? size * .14f : size);
        p.model.Tone(p.ash ? Vec4(.54f, .48f, .44f, .13f * alpha)
                           : Vec4(1, .74f, .46f, (.72f + .21f * wave) * alpha));
        continue;
      }
      const float speed = p.gust ? 1.1f + .48f * p.size : .62f + .80f * p.size;
      const float wave = std::sin(time_ * 1.9f + p.depth * 5.f);
      const float cycle = p.phase + time_ * speed * (p.gust ? .54f : .79f) + .037f * wave;
      const float u = cycle - std::floor(cycle);
      const float x = -3.40f + 6.80f * u;
      const float y = p.gust ? .24f + p.height * .72f - .17f * u
                             : .08f + (1.42f + .53f * p.height) * (1 - u);
      const float z = -1.74f + 3.15f * p.depth + .52f * u;
      const float size = p.gust ? .53f + 1.2f * p.size : .026f + .064f * p.size * p.size;
      const float edge = Ease(u * 8) * Ease((1 - u) * 8);
      p.model.root->setPosition3D({x, y, z});
      p.model.root->setRotationQuat(rotation * Quaternion(Vec3::UNIT_Z,
          p.gust ? -.29f + .062f * wave : p.phase * 9.f + time_ * (p.height - .5f) * 4.f));
      p.model.root->setScaleX(size);
      p.model.root->setScaleY(p.gust ? size * .13f : size);
      const float pulse = p.gust ? .16f + .29f * std::max(0.f, wave) : .57f + .35f * p.size;
      p.model.Tone({.91f, .97f, 1, pulse * edge * opacity});
    }
  }
  size_t Count() const { return particles_.size(); }
  float Time() const { return time_; }

 private:
  struct Particle {
    Model model;
    float phase, depth, height, size;
    bool gust, ash;
  };
  bool forge_ = false;
  std::vector<Particle> particles_;
  float time_ = 0, fade_ = 0;
};
}  // namespace market::wartable
