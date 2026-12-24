#pragma once

#include <optional>

#include "../canyon_render.h"
#include "../forge_atmosphere.h"
#include "minecart_traversal.h"

namespace market {
// Reuse the atmosphere's immutable quad buffers, fragment shader and late
// RGB-only blend pass. Emission origins are in the surveyed local OBJ frame.
class MinecartTrail final : public Node {
 public:
  static MinecartTrail* Make(Node* owner) {
    auto* fx = new MinecartTrail;
    fx->autorelease();
    if (!fx->init()) throw std::runtime_error("Cannot create minecart trail");
    auto* program =
        BuildStageProgram("minecart exhaust", kTrailVertex, canyon_shaders::atmosphere_frag);
    fx->puff_ = wartable::ProceduralPuff();
    fx->steam_.Add(ForgeAtmosphere::Smoke, {0, 1.95f, .655f}, {.77f, .78f, .81f}, .94f, 1.9f, 15);
    for (float side : {-1.f, 1.f}) {
      fx->sparks_.Add(ForgeAtmosphere::Spark, {.535f * side, .05f, 0}, {1, .39f, .047f}, .18f, 2.2f,
                      24);
    }
    fx->steam_.Upload(program, fx->puff_, false);
    fx->sparks_.Upload(program, fx->puff_, true);
    fx->setCameraMask(kWorld);
    fx->setVisible(false);
    owner->addChild(fx);
    return fx;
  }

  void Sync(const TownCameraPose& pose, float time, const Mat4& car, const cart::Frame& frame,
            bool powered) {
    car_ = car;
    right_ = pose.Right();
    Vec3::cross(pose.Back(), right_, &up_);
    const auto v = wartable::Vec(frame.tangent) * frame.speed;
    velocity_ = {v.x, v.y, v.z, frame.brake};
    time_ = time;
    powered_ = powered;
    setVisible(frame.speed > .01f || frame.brake > .01f);
  }

  void draw(Renderer* renderer, const Mat4& transform, uint32_t) override {
    retain();
    autorelease();
    const auto& projection =
        Director::getInstance()->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
    const auto submit = [&](ForgeAtmosphere::Layer& batch, bool additive) {
      auto* layer = batch.Acquire(additive);
      auto* state = layer->state.get();
      Uniform(state, "u_MVPMatrix", projection * transform);
      Uniform(state, "u_cart", car_);
      Uniform(state, "u_velocity", velocity_);
      Uniform(state, "u_time", time_);
      Uniform(state, "u_right", right_);
      Uniform(state, "u_up", up_);
      layer->renderer = renderer;
      renderer->addCommand(&layer->command);
    };
    if (powered_) submit(steam_, false);
    submit(sparks_, true);
  }

 private:
  static constexpr char kTrailVertex[] = R"GLSL(
attribute vec3 a_position, a_color;
attribute vec2 a_texCoord;
attribute vec4 a_motion;
uniform mat4 u_MVPMatrix, u_cart;
uniform vec3 u_right, u_up;
uniform vec4 u_velocity; // xyz in metres/second, w hydraulic pressure
uniform float u_time;
varying vec2 v_local, v_fx;
varying vec4 v_color;

float hash(float x) { return fract(sin(x * 41.31 + 5.82) * 2117.57); }
void main() {
    vec3 p=(u_cart*vec4(a_position,1.)).xyz;
    float seed=a_motion.y, h=hash(seed), g=hash(seed+17.);
    vec2 uv=a_texCoord;
    v_local=uv;
    v_fx=vec2(a_motion.x,0.);
    if (a_motion.x<2.5) {
        float t=fract(seed*.618034+u_time*(3.6+.64*g));
        float angle=6.28*h+1.28*t;
        vec2 drift=vec2(cos(angle),sin(angle));
        p+=u_cart[1].xyz*.44*t-u_velocity.xyz*(.18*t);
        p.y+=t*t*a_motion.w;
        p.xz+=t*.36*drift;
        v_local=vec2(dot(uv,drift),dot(uv,vec2(-drift.y,drift.x)));
        uv*=a_motion.z*(.22+1.15*t);
        float alpha=.45*smoothstep(0.,.13,t)*(1.-smoothstep(.4,1.,t));
        v_color=vec4(a_color+vec3(.19,.075,.034)*(1.-t),alpha);
    } else {
        float pressure=u_velocity.w;
        float life=a_motion.z*(.56+.44*g);
        float u=fract(seed*.618034+u_time/life);
        float t=u*life;
        vec3 v=u_cart[0].xyz*sign(a_position.x)*(1.65+g*4.)-u_velocity.xyz*.74;
        v.y+=a_motion.w*(.61+1.58*h+pressure);
        p+=v*t;
        p.y-=13.*t*t;
        v.y-=26.*t;
        vec2 axis=vec2(dot(u_right,v),dot(u_up,v));
        vec2 dir=normalize(axis+vec2(.0001));
        uv=dir*(uv.y*(.10+.011*length(axis)))+vec2(-dir.y,dir.x)*uv.x*(.037+.03*h);
        float power=clamp(length(u_velocity.xyz)*.026+pressure,0.,1.);
        float alpha=power*(1.-smoothstep(.39,1.,u))*smoothstep(h-.12,h+.01,power);
        v_color=vec4(mix(vec3(1.,.87,.32),a_color,u),alpha);
    }
    p+=u_right*uv.x+u_up*uv.y;
    gl_Position=u_MVPMatrix*vec4(p,1.);
}
)GLSL";
  ForgeAtmosphere::Layer steam_, sparks_;
  RefPtr<Texture2D> puff_;
  Vec3 right_, up_;
  Mat4 car_;
  Vec4 velocity_;
  float time_ = 0;
  bool powered_ = false;
};

class MinecartRig {
 public:
  void Load(Node* owner, const fs::path& assets, const exploration::ChapterMapConfig& config,
            CanyonRenderer& renderer, std::unordered_set<std::string>& textures) {
    network_ = cart::Network::Load(assets, config);
    for (const auto& line : network_.Lines()) {
      const auto batches = canyon_mesh::Read(assets / fs::u8path(line.mesh));
      auto* node = Node::create();
      owner->addChild(node);
      const auto stats = renderer.DrawObj(node, batches, false, textures, nullptr, true);
      if (!stats.draws) throw std::runtime_error("Missing or empty cart mesh: " + line.mesh);
      node->setCameraMask(kWorld, true);
      float radius = 0;
      for (const auto& b : batches)
        for (const auto& tri : b.tris)
          for (const auto& v : tri) radius = std::max(radius, cart::Distance({}, v.p));
      stock_.push_back({node, line.from, radius, {}});
    }
    if (!stock_.empty()) trail_ = MinecartTrail::Make(owner);
  }

  const cart::Network& Rails() const { return network_; }
  void Ride(const cart::Frame& frame) {
    ride_ = frame;
    sampled_ = true;
  }
  void Update(const TownCameraPose& pose, exploration::Vec3 hero, float time) {
    if (!trail_) return;
    // A capture may render the very same simulation tick twice.
    if (!sampled_ && time != previous_) ride_.reset();
    sampled_ = false;
    previous_ = time;
    trail_->setVisible(false);
    constexpr auto profile = Profile(ChapterKind::kForgeDepths);
    const auto eye = pose.target + pose.Back() * pose.distance;
    const streaming::ViewFrustum view(wartable::Pos(eye), wartable::Pos(pose.Right()),
                                      wartable::Pos(pose.Back()), kTownFov, kWidth / kHeight,
                                      profile.near_plane, profile.far_plane);
    for (size_t i = 0; i < stock_.size(); ++i) {
      auto& car = stock_[i];
      const auto& line = network_.Lines()[i];
      const bool riding = ride_ && line.Other(ride_->source) >= 0;
      if (!line.directed) {
        if (riding) {
          car.berth = line.Other(ride_->source);
        } else {
          // Summon only on a definite approach to the opposite station.
          // Elsewhere the motor waits at its last arrival.
          const int other = line.Other(car.berth);
          const float away = cart::Distance(hero, line.Dock(other));
          if (away < 5 * line.radius &&
              away + line.radius < cart::Distance(hero, line.Dock(car.berth)))
            car.berth = other;
        }
      }
      const auto frame = riding ? *ride_ : line.Parked(car.berth);
      const auto p = frame.origin;
      const float r = car.radius;
      const streaming::WorldBounds box{{p.x - r, p.y - r, p.z - r}, {p.x + r, p.y + r, p.z + r}};
      car.node->setVisible(car.hold.Test(riding || view.Intersects(box), time));
      if (!car.node->isVisible()) continue;
      Mat4 transform;
      int i_col = 0;
      for (const auto v : {frame.right, frame.up, frame.forward, p}) {
        transform.m[i_col] = v.x;
        transform.m[i_col + 1] = v.y;
        transform.m[i_col + 2] = v.z;
        i_col += 4;
      }
      car.node->setAdditionalTransform(transform);
      if (riding) trail_->Sync(pose, time, transform, frame, !line.directed);
    }
  }

 private:
  struct Car {
    Node* node;
    int berth;
    float radius;
    streaming::VisibilityHold hold;
  };
  cart::Network network_;
  std::vector<Car> stock_;
  MinecartTrail* trail_ = nullptr;
  std::optional<cart::Frame> ride_;
  bool sampled_ = false;
  float previous_ = -1;
};
}  // namespace market
