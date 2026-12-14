#pragma once

#include "canyon_render.h"

namespace market {
// Full-frustum far curtain with a small camera-relative translation to keep the
// skyline on screen while preserving parallax. Optional world-space authored
// cards depth-test in front of it; neither belongs to a streamed chunk.
class BackdropCardLayer {
 public:
  BackdropCardLayer(Node* root, CanyonRenderer& renderer, const std::string& mesh,
                    const TownCameraPose& orientation,
                    std::unordered_set<std::string>& used_textures, const ChapterProfile& profile)
      : yaw_(orientation.yaw) {
    auto* texture = CanyonTexture(profile.backdrop);
    external_texture_ = texture != nullptr;
    if (texture) used_textures.insert(profile.backdrop);
    if (!texture) texture = profile.Forge() ? MakeCavern() : MakePeaks();
    const auto right = orientation.Right(), back = orientation.Back();
    Vec3 up;
    Vec3::cross(back, right, &up);
    std::vector<wartable::Triangle> panels;
    constexpr int segments = 16;
    for (int i = 0; i < segments; ++i) {
      const auto vertex = [&](int x, bool top) {
        const float u = static_cast<float>(x) / segments, side = 2 * u - 1;
        const auto p = right * (side * 119.f) + up * (top ? 74.f : -74.f) + back * (10.f * side * side);
        return wartable::Corner{wartable::Pos(p), wartable::Pos(back), {u, top ? 0.f : 1.f}};
      };
      const auto a = vertex(i, false), b = vertex(i + 1, false);
      const auto c = vertex(i + 1, true), d = vertex(i, true);
      panels.push_back({a, b, c});
      panels.push_back({a, c, d});
    }
    auto base = renderer.Make(root, panels, texture, CanyonRenderer::Backdrop, {1,1,1,1}, true);
    curtain_ = base.root;
    draw_calls_ = base.draws;
    triangles_ = panels.size();

    const auto authored = renderer.DrawObj(root, canyon_mesh::Read(fs::u8path("Assets/chunks/" + mesh)),
                                            true, used_textures);
    draw_calls_ += authored.draws;
    triangles_ += authored.triangles;
    external_mesh_ = authored.triangles > 0;
  }

  void Follow(const TownCameraPose& pose, Vec3 eye) const {
    const auto right = pose.Right(), back = pose.Back();
    Vec3 up;
    Vec3::cross(back, right, &up);
    // Offset only along the card plane. Z stays beyond gameplay terrain and inside the far clip.
    curtain_->setRotation3D({0, pose.yaw-yaw_, 0});
    curtain_->setPosition3D(eye - back * 218.f - right * (.36f * eye.dot(right)) -
                           up * (.28f * eye.dot(up)));
  }
  size_t TriangleCount() const { return triangles_; }
  size_t DrawCalls() const { return draw_calls_; }
  bool HasExternalMesh() const { return external_mesh_; }
  bool HasExternalTexture() const { return external_texture_; }

 private:
  static Texture2D* MakeCavern() {
    constexpr int width = 768, height = 320;
    std::vector<uint8_t> rgba(width * height * 4, 255);
    for (int y = 0; y < height; ++y)
      for (int x = 0; x < width; ++x) {
        const float u = float(x) / width, v = float(y) / height;
        Vec3 c(.065f, .065f, .085f);
        for (int layer = 0; layer < 4; ++layer) {
          const float a = u * 38 + layer * 13, ridge = .27f + .14f * layer + .085f * std::sin(a) +
                                                       .04f * std::cos(4.7f * a) +
                                                       .013f * std::sin(16 * a);
          if (v > ridge)
            c = Vec3(.25f, .18f, .165f) * (.89f - .13f * layer + .07f * std::cos(a * 3));
        }
        c = c.lerp({.027f, .025f, .045f}, std::clamp((v - .55f) * 2.4f, 0.f, 1.f));
        const size_t i = (y * width + x) * 4;
        rgba[i] = uint8_t(c.x * 255);
        rgba[i + 1] = uint8_t(c.y * 255);
        rgba[i + 2] = uint8_t(c.z * 255);
      }
    return wartable::Texture(width, height, rgba, false);
  }
  static Texture2D* MakePeaks() {
    constexpr int width = 768, height = 320;
    constexpr std::array<float, 13> skyline{.54f, .38f, .47f, .18f, .43f, .28f, .51f,
                                                .32f, .42f, .15f, .40f, .25f, .52f};
    const auto mix = [](Vec3 a, Vec3 b, float t) { return a.lerp(b, std::clamp(t, 0.f, 1.f)); };
    std::vector<unsigned char> pixels(width * height * 4);
    for (int x = 0; x < width; ++x) {
      const float u = static_cast<float>(x) / width;
      const auto ridge = [&](float shift, float depth) {
        const float p = std::fmod(u + shift, 1.f) * (skyline.size() - 1);
        const auto i = static_cast<size_t>(p);
        return skyline[i] + (p - i) * (skyline[i + 1] - skyline[i]) + depth +
               .012f * std::sin(u * 171.f + shift * 100.f) + .006f * std::sin(u * 391.f);
      };
      const float far_ridge = ridge(.20f, .025f), near_ridge = ridge(0, .15f);
      for (int y = 0; y < height; ++y) {
        const float v = static_cast<float>(y) / height;
        Vec3 c = mix({.27f, .43f, .64f}, {.67f, .79f, .88f}, v * 1.44f);
        if (v > far_ridge) c = mix({.81f, .91f, .98f}, {.49f, .65f, .80f}, (v - far_ridge) * 4.f);
        if (v > near_ridge) {
          const float facet = std::sin(123.f * u + 22.f * v) + .45f * std::sin(285.f * u - 33.f * v);
          const float snow = std::clamp(1.f - (v - near_ridge) * 6.f + facet * .24f, 0.f, 1.f);
          c = mix({.30f, .48f, .67f}, {.90f, .96f, 1.f}, snow);
        }
        c = mix(c, {.55f, .69f, .80f}, (v - .53f) * 2.12f);
        const size_t offset = (static_cast<size_t>(y) * width + x) * 4;
        pixels[offset] = static_cast<unsigned char>(c.x * 255);
        pixels[offset + 1] = static_cast<unsigned char>(c.y * 255);
        pixels[offset + 2] = static_cast<unsigned char>(c.z * 255);
        pixels[offset + 3] = 255;
      }
    }
    auto* texture = new Texture2D;
    texture->autorelease();
    if (!texture->initWithData(pixels.data(), pixels.size(), backend::PixelFormat::RGBA8888,
                               width, height, {width, height}))
      throw std::runtime_error("Cannot allocate canyon backdrop texture");
    texture->setTexParameters({backend::SamplerFilter::LINEAR, backend::SamplerFilter::LINEAR,
                               backend::SamplerAddressMode::CLAMP_TO_EDGE,
                               backend::SamplerAddressMode::CLAMP_TO_EDGE});
    return texture;
  }

  float yaw_;
  Node* curtain_ = nullptr;
  size_t triangles_ = 0, draw_calls_ = 0;
  bool external_mesh_ = false, external_texture_ = false;
};
}  // namespace market
