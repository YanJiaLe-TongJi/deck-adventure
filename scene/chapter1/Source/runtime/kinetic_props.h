#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "chunk_streamer.h"
#include "wartable_obj.h"

namespace market::kinetic {
using exploration::Vec3;
namespace fs = std::filesystem;
inline constexpr double kTau = 6.28318530717958647692;
inline constexpr double kContact = .78;
inline constexpr float kFlashSeconds = .18f;
inline constexpr float kSparkSeconds = .54f;
inline constexpr int kSparks = 32;

enum class Motion { Rotate, Hammer, Crank, Pendulum, Bob };
struct BridgeSpan {
  Vec3 start, end;
  float half_width_m;
  std::string edge_id;
  // Filled once from the imported OBJ. Some end boards meet the socket
  // obliquely, so one corner can project inside the nominal free span.
  float hinge = 0;
  std::vector<std::array<Vec3, 3>> boards;

  float U(Vec3 p) const {
    const float dx = end.x - start.x, dz = end.z - start.z;
    return ((p.x - start.x) * dx + (p.z - start.z) * dz) / (dx * dx + dz * dz);
  }
  bool Contains(Vec3 p) const {
    const float u = U(p);
    if (u < 0 || u > 1) return false;
    const float x = p.x - start.x - u * (end.x - start.x);
    const float z = p.z - start.z - u * (end.z - start.z);
    const float radius = half_width_m + .5f;
    return x * x + z * z <= radius * radius;
  }
  void AddBoard(const wartable::Triangle& face, Vec3 pivot) {
    using namespace wartable;
    std::array<Vec3, 3> v;
    for (size_t i = 0; i < v.size(); ++i) {
      const auto q = face[i].p;
      v[i] = {q.x + pivot.x, q.y + pivot.y, q.z + pivot.z};
    }
    // Keep cross-deck faces, including the narrow infill between boards.
    // The vertical ray below resolves the top surface above any braces.
    const auto across = [&](Vec3 a, Vec3 b) {
      const auto q = Sub(b, a);
      const auto d = Sub(end, start);
      return std::abs(d.z * q.x - d.x * q.z) > half_width_m * std::hypot(d.x, d.z);
    };
    if (std::abs(Cross(Sub(v[1], v[0]), Sub(v[2], v[0])).y) < 1e-6f) return;
    bool wide = false;
    for (size_t i = 0; i < v.size(); ++i) {
      const auto a = v[i], b = v[(i + 1) % v.size()];
      if (!across(a, b)) continue;
      wide = true;
      for (auto end_point : {start, end}) {
        if (std::abs(a.y - end_point.y) > .0001f || std::abs(b.y - end_point.y) > .0001f ||
            PlanarDistance(a, end_point) > half_width_m * 1.15f ||
            PlanarDistance(b, end_point) > half_width_m * 1.15f)
          continue;
        for (float u : {U(a), U(b)}) hinge = std::max(hinge, std::min(u, 1 - u) + .00001f);
      }
    }
    if (wide) boards.push_back(v);
  }
};

struct Prop {
  std::string id, node, chunk, mesh;
  Motion motion = Motion::Rotate;
  Vec3 pivot{}, axis{0, 1, 0}, axis2{};
  std::optional<Vec3> spark;
  double speed_deg = 0, phase_deg = 0, period = 1, phase = 0;
  float amplitude_m = 0, amplitude_deg = 0, radius = 0;
  std::optional<BridgeSpan> bridge_span;
};

struct Pose {
  Vec3 axis, offset;
  double degrees;
  float sag = 0;  // Displacement at the centre, before the span envelope.
};

// The simulation advances load once per tick. Render passes (including
// screenshot and culling comparisons) only sample it. Each span unloads
// independently, even when two spans share a landing and node name.
struct BridgeLoad {
  float ramp = 0, speed = 0, stride = 0;
  float Load() const { return ramp * ramp * (3 - 2 * ramp); }
  void Advance(bool occupied, float dt, float metres_per_second, float gait) {
    if (dt <= 0) return;
    ramp = std::clamp(ramp + (occupied ? dt : -dt) / .35f, 0.f, 1.f);
    const float target = occupied ? std::clamp(metres_per_second, 0.f, 13.f) : 0.f;
    speed += (target - speed) * (1 - std::exp(-18.f * dt));
    if (target > 0) stride = gait;
    if (!ramp) speed = 0;
  }
};
using BridgeLoadState = std::vector<BridgeLoad>;

inline void AdvanceBridges(const std::vector<Prop>& props, BridgeLoadState& state,
                           std::optional<Vec3> feet, float dt, float speed, float stride) {
  state.resize(props.size());
  for (size_t i = 0; i < props.size(); ++i) {
    const auto& span = props[i].bridge_span;
    if (span) state[i].Advance(feet && span->Contains(*feet), dt, speed, stride);
  }
}

inline float HammerHeight(double u) {
  if (u < .56) {
    const double t = u / .56;
    return float(t * t * (3 - 2 * t));
  }
  if (u < .68) return 1;
  if (u < kContact) {
    const double t = (u - .68) / (kContact - .68);
    return float(1 - t * t * t);
  }
  if (u < .85) {
    const double t = (u - kContact) / (.85 - kContact);
    return float(.24 * t * (1 - t));
  }
  return 0;
}

inline Pose Sample(const Prop& p, double clock, const BridgeLoad& rider = {}) {
  const double angle = p.phase_deg + clock * p.speed_deg;
  Pose pose{p.axis, {}, 0};
  const auto along = [](Vec3 d, double length) {
    return Vec3{float(d.x * length), float(d.y * length), float(d.z * length)};
  };
  switch (p.motion) {
    case Motion::Rotate:
      pose.degrees = angle;
      break;
    case Motion::Hammer: {
      const double cycle = clock / p.period + p.phase;
      pose.offset = along(p.axis, HammerHeight(cycle - std::floor(cycle)) * p.amplitude_m);
      break;
    }
    case Motion::Crank: {
      const double rad = angle * kTau / 360.;
      const auto a = along(p.axis, p.radius * std::cos(rad));
      const auto b = along(p.axis2, p.radius * std::sin(rad));
      pose.offset = {a.x + b.x, a.y + b.y, a.z + b.z};
      break;
    }
    case Motion::Pendulum:
      pose.degrees = std::sin(kTau * clock / p.period + p.phase) * p.amplitude_deg;
      if (p.bridge_span) {
        const float load = rider.Load();
        pose.degrees *= 1 + .45 * load;
        // One small roll impulse per footfall, phase locked to the walk atlas.
        pose.degrees += .035 * rider.speed * load * std::sin(.5 * kTau * rider.stride);
        pose.offset.y =
            float(std::sin(kTau * clock / (p.period * .72) + p.phase * 1.7) * p.amplitude_m * .55);
        pose.sag = -.085f * load;
      }
      break;
    case Motion::Bob:
      pose.axis = {0, 1, 0};
      pose.offset.y = float(std::sin(kTau * clock / p.period + p.phase) * p.amplitude_m);
      pose.degrees = angle;
      break;
  }
  return pose;
}

// Same coefficients and pivot-local Rodrigues rotation as winter.vert.
struct BridgeMotion {
  float sine, bend, heave, sag;
  explicit BridgeMotion(const Pose& pose) {
    const double angle = pose.degrees * kTau / 360.;
    sine = float(std::sin(angle));
    bend = float(1 - std::cos(angle));
    heave = pose.offset.y;
    sag = pose.sag;
  }
  Vec3 Transform(const Prop& p, Vec3 point) const {
    using namespace wartable;
    const auto& span = *p.bridge_span;
    const float u = span.U(point);
    const float d = std::min(u, 1 - u) - span.hinge;
    if (d <= 0) return point;
    const float pin = Ease(d / .16f);
    const auto q = Sub(point, p.pivot), a = p.axis, arm = Cross(a, q);
    const float axial = Dot(a, q);
    point.x += pin * (arm.x * sine + (a.x * axial - q.x) * bend);
    point.y += pin * (arm.y * sine + (a.y * axial - q.y) * bend + heave);
    point.z += pin * (arm.z * sine + (a.z * axial - q.z) * bend);
    point.y += sag * float(std::sin(.5 * kTau * u)) * (span.hinge > 0 ? Ease(d / .04f) : 1.f);
    return point;
  }
};

inline float BridgeVerticalOffset(const Prop& p, const Pose& pose, Vec3 feet) {
  if (!p.bridge_span || !p.bridge_span->Contains(feet)) return 0;
  const auto& span = *p.bridge_span;
  const float u = span.U(feet);
  if (u <= span.hinge || u >= 1 - span.hinge) return 0;
  const BridgeMotion motion(pose);
  const float estimate = motion.Transform(p, feet).y;
  // Roll also moves a bowed deck sideways. Intersect the deformed board
  // at the actual XZ of the sole, not the displaced XZ of a rest vertex.
  std::optional<float> height;
  for (const auto& board : span.boards) {
    const auto a = motion.Transform(p, board[0]);
    const auto q = wartable::Sub(motion.Transform(p, board[1]), a);
    const auto r = wartable::Sub(motion.Transform(p, board[2]), a);
    const float dx = feet.x - a.x, dz = feet.z - a.z, det = q.x * r.z - q.z * r.x;
    if (std::abs(det) < 1e-8f) continue;
    const float v = (dx * r.z - dz * r.x) / det, w = (q.x * dz - q.z * dx) / det;
    if (v < -.00005f || w < -.00005f || v + w > 1.00005f) continue;
    const float y = a.y + v * q.y + w * r.y;
    if (std::abs(y - estimate) < .15f && (!height || y > *height)) height = y;
  }
  return height.value_or(estimate) - feet.y;
}

inline float BridgeVerticalOffset(const std::vector<Prop>& props, double clock, Vec3 feet,
                                  const BridgeLoadState& state) {
  for (size_t i = 0; i < props.size(); ++i) {
    const auto& p = props[i];
    if (p.bridge_span && p.bridge_span->Contains(feet))
      return BridgeVerticalOffset(p, Sample(p, clock, i < state.size() ? state[i] : BridgeLoad{}),
                                  feet);
  }
  return 0;
}

// Use absolute cycle indices for the half-open interval (before, now].
// Repeated renders, a clock reset and a wrap through zero cannot double-hit.
template <class Emit>
void Impacts(const Prop& p, double before, double now, Emit emit) {
  if (p.motion != Motion::Hammer || !p.spark || !(now > before)) return;
  const auto count = [&](double t) { return std::floor(t / p.period + p.phase - kContact); };
  const double last = count(now);
  for (double i = count(before) + 1; i <= last; ++i)
    emit(*p.spark, (i + kContact - p.phase) * p.period);
}

inline float Flash(float age) {
  const float t = std::clamp(1.f - age / kFlashSeconds, 0.f, 1.f);
  return age < 0 ? 0 : t * t;
}

inline std::vector<Prop> Parse(std::string_view json) {
  using namespace streaming::detail;
  rapidjson::Document doc;
  if (json.empty() || json.find('\0') != json.npos ||
      doc.Parse<rapidjson::kParseValidateEncodingFlag>(json.data(), json.size()).HasParseError())
    throw std::invalid_argument("Invalid kinetic_props.json");
  const auto& list = Field(doc, "props");
  if (!list.IsArray()) throw std::invalid_argument("Expected kinetic props array");
  std::vector<Prop> props;
  std::unordered_set<std::string> ids;
  for (const auto& item : list.GetArray()) {
    Prop p;
    p.id = Text(Field(item, "id"));
    if (!ids.insert(p.id).second) throw std::invalid_argument("Duplicate kinetic id: " + p.id);
    p.chunk = Id(Field(item, "chunk"));
    if (item.HasMember("node")) p.node = Text(item["node"]);
    p.mesh = Text(Field(item, "mesh"));
    std::replace(p.mesh.begin(), p.mesh.end(), '\\', '/');
    const auto path = fs::u8path(p.mesh);
    if (path.has_root_path() || path.extension() != ".obj" || p.mesh.find(':') != p.mesh.npos ||
        std::any_of(path.begin(), path.end(), [](const auto& s) { return s == ".." || s == "."; }))
      throw std::invalid_argument("Invalid kinetic mesh: " + p.id);
    p.pivot = Point(Field(item, item.HasMember("pivot") ? "pivot" : "pivot_cocos"));
    const auto tag = Text(Field(item, "motion"));
    if (tag == "rotate")
      p.motion = Motion::Rotate;
    else if (tag == "hammer_strike")
      p.motion = Motion::Hammer;
    else if (tag == "crank_translate")
      p.motion = Motion::Crank;
    else if (tag == "pendulum")
      p.motion = Motion::Pendulum;
    else if (tag == "bob_rotate")
      p.motion = Motion::Bob;
    else
      throw std::invalid_argument("Unknown kinetic motion: " + tag);
    const auto scalar = [&](const rapidjson::Value& obj, const char* key) {
      const auto& v = Field(obj, key);
      if (!v.IsNumber() || !std::isfinite(v.GetDouble()) || std::abs(v.GetDouble()) > 1e6)
        throw std::invalid_argument(p.id + ": invalid " + key);
      return v.GetDouble();
    };
    const auto number = [&](const char* key) { return scalar(item, key); };
    const auto axis = [&](const char* key) {
      const auto v = Point(Field(item, key));
      const double length = std::hypot(double(v.x), double(v.y), double(v.z));
      if (!(length > 1e-6)) throw std::invalid_argument(p.id + ": zero axis");
      return Vec3{float(v.x / length), float(v.y / length), float(v.z / length)};
    };
    if (item.HasMember("axis"))
      p.axis = axis("axis");
    else if (item.HasMember("axis_cocos"))
      p.axis = axis("axis_cocos");
    if (item.HasMember("phase_deg")) p.phase_deg = number("phase_deg");
    if (item.HasMember("phase")) p.phase = number("phase");
    if (p.motion == Motion::Rotate || p.motion == Motion::Crank || p.motion == Motion::Bob)
      p.speed_deg = number("speed_deg_per_sec");
    if (p.motion == Motion::Crank) {
      p.axis2 = axis("axis2");
      p.radius = float(number("radius_m"));
    }
    if (p.motion == Motion::Hammer || p.motion == Motion::Bob || p.motion == Motion::Pendulum) {
      p.period = number(item.HasMember("period_sec") ? "period_sec" : "period_seconds");
      if (p.period < .001) throw std::invalid_argument(p.id + ": invalid period");
      if (p.motion == Motion::Pendulum) {
        p.amplitude_deg = float(number("amplitude_deg"));
        if (item.HasMember("amplitude_m")) p.amplitude_m = float(number("amplitude_m"));
      } else
        p.amplitude_m = float(number("amplitude_m"));
    }
    if (item.HasMember("bridge_span")) {
      const auto& span = item["bridge_span"];
      BridgeSpan b{Point(Field(span, "start_cocos")),
                   Point(Field(span, "end_cocos")),
                   float(scalar(span, "half_width_m")),
                   Text(Field(span, "edge_id")),
                   0,
                   {}};
      const float dx = b.end.x - b.start.x, dz = b.end.z - b.start.z;
      if (p.motion != Motion::Pendulum || !(b.half_width_m > 0) || p.amplitude_m < 0 ||
          !std::isfinite(dx * dx + dz * dz) || dx * dx + dz * dz < 1e-6f)
        throw std::invalid_argument(p.id + ": invalid bridge span");
      if (!item.HasMember("axis") && !item.HasMember("axis_cocos")) {
        const float length = std::hypot(dx, dz);
        p.axis = {dx / length, 0, dz / length};
      }
      p.bridge_span = std::move(b);
    }
    if (item.HasMember("strike_spark_cocos")) p.spark = Point(item["strike_spark_cocos"]);
    props.push_back(std::move(p));
  }
  return props;
}

inline std::vector<Prop> Load(const fs::path& assets) {
  const auto file = assets / "anim/kinetic_props.json";
  if (!fs::exists(file)) return {};
  std::ifstream in(file, std::ios::binary | std::ios::ate);
  if (!in || in.tellg() <= 0 || in.tellg() > 4 * 1024 * 1024)
    throw std::runtime_error("Cannot read kinetic manifest: " + file.u8string());
  std::string json(size_t(in.tellg()), '\0');
  if (!in.seekg(0).read(json.data(), json.size()))
    throw std::runtime_error("Incomplete kinetic manifest: " + file.u8string());
  return Parse(json);
}
}  // namespace market::kinetic
