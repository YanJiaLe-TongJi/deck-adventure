#pragma once

#include <memory>
#include <stdexcept>

#include "forge_environment.h"
#include "kinetic_props.h"
#include "town_camera.h"
#include "wartable_render.h"

namespace market {
// Two ambient batches and a reusable impact batch, after opaque depth and before
// XRayQueue (order 1). No per-frame particle allocation or texture uploads.
class ForgeAtmosphere final : public Node {
  friend class MinecartTrail;
 public:
  static ForgeAtmosphere* Make(Node* owner, const exploration::ChapterMapConfig& map,
                               const std::vector<forge::Altar>& pads,
                               const std::vector<Vec4>& halos, bool hammers = false) {
    auto* fx = new ForgeAtmosphere();
    fx->autorelease();
    if (!fx->init()) throw std::runtime_error("Cannot create forge atmosphere");
    fx->setCameraMask(kWorld);
    fx->Populate(map, pads, halos, hammers);
    owner->addChild(fx);
    return fx;
  }
  static ForgeAtmosphere* MakeOutdoor(Node* owner, bool town, const std::vector<Vec4>& halos) {
    auto* fx = new ForgeAtmosphere();
    fx->autorelease();
    if (!fx->init()) throw std::runtime_error("Cannot create outdoor atmosphere");
    fx->setCameraMask(kWorld);
    // Weather wraps in world coordinates. The transfer uniform controls the
    // first snowfall or the heated door seam without rebuilding either batch.
    fx->mist_.Add(Haze, {}, {.51f,.62f,.76f}, 21, 8, 30);
    if (town) fx->glow_.Add(Firefly, {}, {1,.84f,.32f}, 14, 6, 92);
    fx->glow_.Add(Snowflake, {}, {.69f,.84f,1}, 16, 19, town ? 740 : 340);
    if (!town) {
      fx->glow_.Add(Gust, {}, {.63f,.80f,1}, 17, 12, 45);
      fx->glow_.Add(Seam, {}, {1,.29f,.038f}, .81f, 5, 86);
    }
    for (const auto& h : halos)
      fx->glow_.Add(Halo, {h.x,h.y,h.z}, {1,.53f,.16f}, h.w, town ? .24f : .19f);
    fx->Upload(false);
    owner->addChild(fx);
    return fx;
  }
  void Sync(const TownCameraPose& pose, Vec3 eye, Vec3 feet, float time, Vec4 transfer) {
    right_ = pose.Right();
    Vec3::cross(pose.Back(), right_, &up_);
    eye_ = eye;
    feet_ = feet;
    time_ = time;
    transfer_ = transfer;
  }
  void AdvanceStrikes(double time) {
    if (time < strike_clock_) strikes_.clear();
    strike_clock_ = time;
    strikes_.erase(std::remove_if(strikes_.begin(), strikes_.end(), [&](const Strike& s) {
                     return time - s.time >= kinetic::kSparkSeconds;
                   }), strikes_.end());
  }
  void Impact(Vec3 point, double time, Node* owner) {
    if (strike_clock_ - time < kinetic::kSparkSeconds) strikes_.push_back({point, time, owner});
  }
  void EnableImpacts(bool enabled) { impacts_ = enabled; }
  Vec4 StrikeLight() const {
    Vec4 light{};
    if (impacts_) {
      for (const auto& s : strikes_) {
        const float power = kinetic::Flash(float(strike_clock_ - s.time));
        if (power > light.w && s.Visible()) light = {s.point.x, s.point.y, s.point.z, power};
      }
    }
    return light;
  }
  size_t Embers() const { return embers_; }
  size_t Plumes() const { return plumes_; }
  size_t LivePads() const { return live_pads_; }
  void draw(Renderer* renderer, const Mat4& transform, uint32_t) override {
    // Commands run later, even if a scene transition removes this node.
    retain();
    autorelease();
    const auto& projection =
        Director::getInstance()->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
    const auto submit = [&](Layer& batch, Vec4 impact) {
      auto* layer = batch.Acquire(&batch != &mist_);
      auto* s = layer->state.get();
      Uniform(s, "u_MVPMatrix", projection * transform);
      Uniform(s, "u_right", right_);
      Uniform(s, "u_up", up_);
      Uniform(s, "u_feet", feet_);
      Uniform(s, "u_eye", eye_);
      Uniform(s, "u_time", time_);
      Uniform(s, "u_transfer", transfer_);
      Uniform(s, "u_impact", impact);
      layer->renderer = renderer;
      renderer->addCommand(&layer->command);
    };
    submit(mist_, {});
    submit(glow_, {});
    if (impacts_) {
      for (const auto& hit : strikes_) {
        if (!hit.Visible()) continue;
        submit(sparks_, {hit.point.x, hit.point.y, hit.point.z, float(strike_clock_ - hit.time)});
      }
    }
  }

 private:
  struct Strike {
    Vec3 point;
    double time;
    Node* owner;
    bool Visible() const { return owner->isVisible() && owner->getParent()->isVisible(); }
  };
  // The numeric contract is shared with forge_atmosphere.vert / .frag.
  enum Effect { Ember, DriftingEmber, Smoke, Ring, Mote, Burst, Shaft, Halo, Spark, Flash, Firefly, Snowflake, Gust, Haze, Seam };
  struct Corner {
    Vec3 origin, color;
    Vec2 uv;
    Vec4 motion;
  };
  struct Layer {
    RefPtr<backend::ProgramState> state;
    CustomCommand command;
    Renderer* renderer = nullptr;
    bool test = false, write = false;
    backend::CompareFunction compare = backend::CompareFunction::LESS;
    std::vector<Corner> vertices;
    std::vector<unsigned short> indices;
    std::unique_ptr<Layer> next;

    // A second visit before the first camera flushes must not rewrite a
    // queued transform. Only the small command and its uniforms are unique.
    Layer* Acquire(bool additive) {
      if (!renderer) return this;
      if (!next) {
        next = std::make_unique<Layer>();
        next->state.weakAssign(state->clone());
        next->command.setVertexBuffer(command.getVertexBuffer());
        next->command.setIndexBuffer(command.getIndexBuffer(), backend::IndexFormat::U_SHORT);
        next->command.setIndexDrawInfo(0, command.getIndexDrawCount());
        next->Configure(additive);
      }
      return next->Acquire(additive);
    }

    void Add(Effect effect, Vec3 p, Vec3 rgb, float radius, float rise, int count = 1) {
      for (int n = 0; n < count; ++n) {
        if (vertices.size() > 65531) throw std::runtime_error("Forge effect index overflow");
        const auto i = static_cast<unsigned short>(vertices.size());
        const Vec4 motion(float(effect), float(i / 4 + 1), radius, rise);
        for (const Vec2 uv : {Vec2(-1, -1), Vec2(1, -1), Vec2(1, 1), Vec2(-1, 1)})
          vertices.push_back({p, rgb, uv, motion});
        for (auto k : {0, 1, 2, 0, 2, 3}) indices.push_back(static_cast<unsigned short>(i + k));
      }
    }
    void Upload(backend::Program* program, Texture2D* puff, bool additive) {
      state.weakAssign(new backend::ProgramState(program));
      state->setTexture(state->getUniformLocation("u_texture"), 0, puff->getBackendTexture());
      const auto layout = state->getVertexLayout();
      const auto attr = [&](const char* name, backend::VertexFormat format, size_t offset) {
        layout->setAttribute(name, program->getAttributeLocation(name), format, offset, false);
      };
      attr("a_position", backend::VertexFormat::FLOAT3, offsetof(Corner, origin));
      attr("a_color", backend::VertexFormat::FLOAT3, offsetof(Corner, color));
      attr("a_texCoord", backend::VertexFormat::FLOAT2, offsetof(Corner, uv));
      attr("a_motion", backend::VertexFormat::FLOAT4, offsetof(Corner, motion));
      layout->setLayout(sizeof(Corner));
      using Usage = backend::BufferUsage;
      command.createVertexBuffer(sizeof(Corner), vertices.size(), Usage::STATIC);
      command.createIndexBuffer(backend::IndexFormat::U_SHORT, indices.size(), Usage::STATIC);
      command.updateVertexBuffer(vertices.data(), vertices.size() * sizeof(Corner));
      command.updateIndexBuffer(indices.data(), indices.size() * sizeof(unsigned short));
      std::vector<Corner>().swap(vertices);
      std::vector<unsigned short>().swap(indices);
      Configure(additive);
    }
    void Configure(bool additive) {
      auto& pipe = command.getPipelineDescriptor();
      pipe.programState = state;
      // Cocos GL maps the separate factors to glBlendFuncSeparate.
      auto& blend = pipe.blendDescriptor;
      using Factor = backend::BlendFactor;
      blend.blendEnabled = true;
      blend.sourceRGBBlendFactor = Factor::SRC_ALPHA;
      blend.destinationRGBBlendFactor = additive ? Factor::ONE : Factor::ONE_MINUS_SRC_ALPHA;
      blend.sourceAlphaBlendFactor = Factor::ZERO;
      blend.destinationAlphaBlendFactor = Factor::ONE;
      command.setBeforeCallback([this] {
        test = renderer->getDepthTest();
        write = renderer->getDepthWrite();
        compare = renderer->getDepthCompareFunction();
        renderer->setDepthTest(true);
        renderer->setDepthWrite(false);
        renderer->setDepthCompareFunction(backend::CompareFunction::LESS);
      });
      command.setAfterCallback([this] {
        renderer->setDepthTest(test);
        renderer->setDepthWrite(write);
        renderer->setDepthCompareFunction(compare);
        renderer = nullptr;
      });
      command.init(additive ? .65f : .45f);
    }
  };
  void Populate(const exploration::ChapterMapConfig& map, const std::vector<forge::Altar>& pads,
                const std::vector<Vec4>& halos, bool hammers) {
    const auto at = [&](int number) { return wartable::Vec(map.nodes.at(number - 1).Anchor()); };
    const auto sparks = [&](Vec3 p, float radius, float rise, int count) {
      glow_.Add(Ember, p, {}, radius, rise, count);
      embers_ += count;
    };
    // Periodic field for the walkable volume, plus fixed hot updraughts.
    glow_.Add(DriftingEmber, {}, {}, 14.f, 15.f, 192);
    embers_ = 192;
    sparks(at(26) + Vec3(0, -21.4f, 0), 15.2f, 29.f, 220);
    sparks(at(17) + Vec3(0, -5, 0), 8.f, 14.f, 64);
    sparks(at(24) + Vec3(0, -2.6f, 0), 9.f, 12.f, 72);
    sparks(at(25), 7.5f, 10.f, 52);
    sparks(at(14), 5.4f, 7.4f, 32);
    sparks(at(20) + Vec3(2.95f, .6f, 3.f), 2.85f, 9.f, 66);
    const Vec3 steam(.70f, .66f, .63f), smoke(.23f, .175f, .165f), soot(.044f, .036f, .042f);
    const auto vent = [&](Vec3 p, Vec3 color, float width, float rise, int count = 10) {
      mist_.Add(Smoke, p, color, width, rise, count);
      ++plumes_;
    };
    // Surveyed offsets from the workshop anchors to the actual pipe mouths,
    // sluice and the four staggered chimneys (Cocos Y up, north = -Z).
    for (Vec3 d :
         {Vec3(-2.70f, 5.24f, -1.88f), Vec3(-.45f, 6.35f, -2.44f), Vec3(1.64f, 5.51f, -1.99f)})
      vent(at(8) + d, steam, .99f, 4.1f);
    vent(at(9) + Vec3(4.08f, 5.17f, -2.75f), steam, 1.3f, 4.65f);
    for (float x : {-4.02f, -3.1f, -2.29f}) vent(at(15) + Vec3(x, .78f, -.16f), steam, 1.17f, 3.4f);
    for (Vec3 d : {Vec3(1.36f, 7.32f, -.95f), Vec3(2.29f, 9.13f, -1.35f),
                   Vec3(3.50f, 8.46f, -1.45f), Vec3(4.65f, 6.64f, -.85f)})
      vent(at(20) + d, smoke, 1.73f, 7.8f, 14);
    for (int i = 0; i < 9; ++i) {
      const float angle = 2.f * wartable::kPi * i / 9;
      vent(at(26) + Vec3(13.6f * std::cos(angle), -21.3f, 13.6f * std::sin(angle)), smoke, 2.6f,
           9.f);
    }
    for (const auto& pad : pads) {
      const auto p = wartable::Vec(pad.center), color = wartable::Vec(pad.color);
      if (!pad.live) {
        // Wisps escape from the rim so standing in the middle cannot
        // hide the only remaining signal of an extinguished gate.
        for (float sign : {-1.f, 1.f})
          vent(p + Vec3(sign * .59f * pad.radius, .08f, .08f), soot, .78f, 3.15f, 8);
        continue;
      }
      ++live_pads_;
      glow_.Add(Ring, p, color, pad.radius, 0);
      glow_.Add(Mote, p, color, pad.radius, 2.38f, 25);
      glow_.Add(Burst, p, color, pad.radius, 4.3f, 54);
      glow_.Add(Shaft, p, color, pad.radius, 5.6f);
    }
    for (auto h : halos) {
      const Vec3 p(h.x, h.y, h.z);
      glow_.Add(Halo, p, {1, .45f, .105f}, h.w, h.w > 1.f ? .26f : .19f);
      if (h.w > 1.f) sparks(p, .64f, 3.8f, 8);
    }
    Upload(hammers);
  }
  void Upload(bool hammers) {
    auto* program = BuildStageProgram("forge atmosphere", canyon_shaders::atmosphere_vert,
                                      canyon_shaders::atmosphere_frag);
    puff_ = wartable::ProceduralPuff();
    mist_.Upload(program, puff_, false);
    glow_.Upload(program, puff_, true);
    if (hammers) {
      sparks_.Add(Spark, {}, {}, kinetic::kSparkSeconds, 0, kinetic::kSparks);
      sparks_.Add(Flash, {}, {1, .52f, .12f}, kinetic::kFlashSeconds, 0);
      sparks_.Upload(program, puff_, true);
      strikes_.reserve(4);
    }
  }
  Layer mist_, glow_, sparks_;
  std::vector<Strike> strikes_;
  double strike_clock_ = 0;
  bool impacts_ = true;
  RefPtr<Texture2D> puff_;
  Vec3 right_, up_, feet_, eye_;
  Vec4 transfer_;
  float time_ = 0;
  size_t embers_ = 0, plumes_ = 0, live_pads_ = 0;
};
}  // namespace market
