#pragma once

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "../chunk_streamer.h"
#include "../wartable_obj.h"

namespace market::cart {
using exploration::ChapterMapConfig;
using exploration::Vec3;
namespace fs = std::filesystem;
using wartable::Cross;
using wartable::Dot;
using wartable::Normal;
using wartable::Sub;

inline Vec3 Offset(Vec3 a, Vec3 d, float t) {
  return {a.x + d.x * t, a.y + d.y * t, a.z + d.z * t};
}
inline float Distance(Vec3 a, Vec3 b) {
  const auto d = Sub(a, b);
  return std::sqrt(Dot(d, d));
}

// The local origin is wheel contact. +Z is the headlamp, even when backing up.
// Only the travel tangent changes sign on the return journey.
struct Frame {
  int source = -1;
  Vec3 origin{}, right{}, up{}, forward{}, tangent{}, foot{};
  float progress = 0, speed = 0, brake = 0;
  Vec3 Local(Vec3 v) const {
    return Offset(Offset(Offset(origin, right, v.x), up, v.y), forward, v.z);
  }
};

struct Line {
  std::string id, mesh;
  int from = -1, to = -1;
  bool directed = false;
  float radius = 0, seconds = 0;
  Vec3 rider{};
  static constexpr float kStep = .28f;
  float Duration() const { return seconds + 2 * kStep; }
  float Length() const { return path_.back().metres; }
  int Other(int node) const { return node == from ? to : node == to ? from : -1; }
  bool Allows(int a, int b) const {
    return (from == a && to == b) || (!directed && from == b && to == a);
  }
  Vec3 Dock(int node) const {
    if (node == from) return path_.front().p;
    if (node == to) return path_.back().p;
    throw std::invalid_argument("Unknown minecart station");
  }
  bool Within(int node, Vec3 feet) const {
    return Other(node) >= 0 && Distance(feet, Dock(node)) <= radius;
  }
  Frame Parked(int node) const { return Pose(node == from ? path_.front() : path_.back(), node); }
  Frame Sample(int source, float age, Vec3 launch, Vec3 landing) const {
    if (!Allows(source, Other(source))) throw std::invalid_argument("Invalid minecart departure");
    const float t = std::clamp((age - kStep) / seconds, 0.f, 1.f);
    const float target = (source == from ? t : 1 - t) * path_.back().time;
    const auto it = std::lower_bound(path_.begin() + 1, path_.end() - 1, target,
                                     [](const Knot& k, float x) { return k.time < x; });
    const auto& a = it[-1];
    const auto& b = *it;
    const float u = std::clamp((target - a.time) / (b.time - a.time), 0.f, 1.f);
    // Invert the interval's constant-acceleration integral. For the motor
    // v0 == v1, so the lookup reduces to exact uniform 3-D arc length.
    const float s = u * (2 * a.v + (b.v - a.v) * u) / (a.v + b.v);
    auto frame = Pose({Offset(a.p, Sub(b.p, a.p), s), Offset(a.dir, Sub(b.dir, a.dir), s)}, source);
    frame.progress = t;
    const float remaining = Length() - (a.metres + (b.metres - a.metres) * s);
    if (directed)
      frame.brake = wartable::Ease(1 - remaining / (.12f * Length())) *
                    wartable::Ease((Duration() - age) / kStep);
    if (age >= kStep && age < kStep + seconds)
      frame.speed = (a.v + (b.v - a.v) * u) * path_.back().time / seconds;
    frame.foot = frame.Local(rider);
    if (age < kStep || age > kStep + seconds) {
      const float weight = wartable::Ease(std::min(age, Duration() - age) / kStep);
      const auto dock = age < kStep ? launch : landing;
      frame.foot = Offset(dock, Sub(frame.foot, dock), weight);
      frame.foot.y += .12f * 4 * weight * (1 - weight);
    }
    return frame;
  }

 private:
  friend class Network;
  struct Knot {
    Vec3 p, dir;
    float metres = 0, time = 0, v = 1;
  };
  std::vector<Knot> path_;
  Frame Pose(const Knot& k, int source) const {
    Frame f;
    f.source = source;
    f.origin = k.p;
    f.forward = Normal(k.dir);
    f.right = Normal(Cross({0, 1, 0}, f.forward));
    f.up = Cross(f.forward, f.right);
    f.tangent = source == from ? f.forward : Sub({}, f.forward);
    return f;
  }

  void Bake(const std::vector<Vec3>& points) {
    // Cubic Hermite interpolation with a slope limiter on elevation. A
    // horizontal berth must remain level right up to its last survey knot.
    struct Guide {
      Vec3 forward, slope;
    };
    std::vector<Guide> guides;
    for (size_t i = 0; i < points.size(); ++i) {
      const auto prev = points[i == 0 ? 0 : i - 1], p = points[i];
      const auto next = points[std::min(i + 1, points.size() - 1)];
      if (i && (wartable::PlanarDistance(prev, p) < .001f || (directed && p.y > prev.y)))
        throw std::invalid_argument("Invalid rail segment: " + id);
      const auto forward = Normal(Sub(next, prev));
      auto slope = forward;
      if (i && i + 1 < points.size()) {
        const float l = Normal(Sub(p, prev)).y, r = Normal(Sub(next, p)).y;
        slope.y = l * r <= 0 ? 0 : 2 * l * r / (l + r);
      }
      if (std::hypot(forward.x, forward.z) < .01f)
        throw std::invalid_argument("Vertical rail: " + id);
      guides.push_back({forward, slope});
    }
    if (directed && points.front().y <= points.back().y)
      throw std::invalid_argument("Gravity rail must descend: " + id);
    constexpr int samples = 64;
    path_.reserve(1 + samples * (points.size() - 1));
    path_.push_back({points.front(), guides.front().forward});
    for (size_t i = 1; i < points.size(); ++i) {
      const Vec3 a = points[i - 1], b = points[i];
      const auto& left = guides[i - 1];
      const auto& right = guides[i];
      const float d = Distance(a, b);
      const auto axis = Normal(Sub(b, a));
      // The exported railhead is made of straight spans. Fade the cubic
      // correction out over the first and last eighths so the wheels cannot
      // float over the steep drive racks or sink into the level wheel beds.
      const auto blend = [](float t) {
        const float fade = std::max(0.f, 1 - 8 * t);
        return t * fade * fade;
      };
      for (int j = 1; j <= samples; ++j) {
        const float t = float(j) / samples;
        auto p = Offset(a, Sub(b, a), t);
        p = Offset(p, Sub(left.slope, axis), d * blend(t));
        p = Offset(p, Sub(right.slope, axis), -d * blend(1 - t));
        if (j == samples) p = b;
        const auto& last = path_.back();
        const float metres = last.metres + Distance(last.p, p);
        if (!(metres > last.metres)) throw std::invalid_argument("Degenerate rail: " + id);
        // The asset's suspension uses centred secants at guide knots. Blend
        // those in vector space to keep both wheel treads on the swept heads.
        const auto dir = Offset(left.forward, Sub(right.forward, left.forward), t);
        path_.push_back({p, dir, metres});
      }
    }
    constexpr float launch = 7.f, gravity = 9.81f;
    if (directed) path_.front().v = launch;
    for (size_t i = 1; i < path_.size(); ++i) {
      auto& k = path_[i];
      const auto& last = path_[i - 1];
      if (directed) {
        // Gain kinetic energy from the actual loss of height, then let the
        // hydraulic catch absorb it over the final 10% of the guide.
        const float v2 = launch * launch + 2 * gravity * (points.front().y - k.p.y);
        const float stop = std::min(1.f, (Length() - k.metres) / (.10f * Length()));
        k.v = std::sqrt(v2 * stop);
      }
      k.time = last.time + 2 * (k.metres - last.metres) / (last.v + k.v);
    }
  }
};

class Network {
 public:
  const std::vector<Line>& Lines() const { return lines_; }
  const Line* At(int node) const {
    for (const auto& line : lines_)
      if (line.Other(node) >= 0) return &line;
    return nullptr;
  }
  const Line* Find(int from, int to) const {
    const auto* line = At(from);
    return line && line->Allows(from, to) ? line : nullptr;
  }
  static Network Load(const fs::path& assets, const ChapterMapConfig& config) {
    if (Count(config) == 0) return {};
    const auto path = assets / "anim/minecart_lines.json";
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() <= 0 || file.tellg() > 4 * 1024 * 1024)
      throw std::runtime_error("Cannot read minecart manifest: " + path.u8string());
    std::string json(size_t(file.tellg()), '\0');
    if (!file.seekg(0).read(json.data(), json.size()))
      throw std::runtime_error("Incomplete minecart manifest: " + path.u8string());
    return Parse(json, config);
  }
  static Network Parse(std::string_view json, const ChapterMapConfig& config) {
    using namespace streaming::detail;
    rapidjson::Document doc;
    if (json.empty() || json.find('\0') != json.npos ||
        doc.Parse<rapidjson::kParseValidateEncodingFlag>(json.data(), json.size())
            .HasParseError() ||
        !Field(doc, "version").IsInt() || doc["version"].GetInt() != 1 ||
        Text(Field(doc, "coordinate_space")) != "cocos")
      throw std::invalid_argument("Invalid minecart_lines.json");
    const auto& items = Field(doc, "lines");
    if (!items.IsArray() || items.Size() != Count(config))
      throw std::invalid_argument("Incomplete minecart network");
    const auto node = [&](const std::string& key) {
      for (size_t i = 0; i < config.nodes.size(); ++i)
        if (config.nodes[i].key == key) return int(i);
      throw std::invalid_argument("Unknown minecart node: " + key);
    };
    Network network;
    std::unordered_set<std::string> ids;
    for (const auto& item : items.GetArray()) {
      Line line;
      line.id = Text(Field(item, "id"));
      line.from = node(Text(Field(item, "from_node")));
      line.to = node(Text(Field(item, "to_node")));
      const int edge = config.FindEdge(line.from, line.to);
      if (!ids.insert(line.id).second || network.At(line.from) || network.At(line.to) ||
          line.from == line.to || edge < 0 || !config.edges[edge].IsMinecart())
        throw std::invalid_argument("Invalid minecart link: " + line.id);
      line.directed = config.edges[edge].directed;
      if (!Field(item, "directed").IsBool() || item["directed"].GetBool() != line.directed ||
          Text(Field(item, "kind")) != (line.directed ? "gravity_one_way" : "powered_two_way"))
        throw std::invalid_argument("Minecart direction mismatch: " + line.id);
      line.mesh = Text(Field(item, "cart_mesh"));
      const auto mesh = fs::u8path(line.mesh);
      if (mesh.parent_path() != "anim" || mesh.extension() != ".obj" ||
          line.mesh.find_first_of(":\\") != std::string::npos)
        throw std::invalid_argument("Invalid minecart mesh: " + line.id);
      const auto number = [&](const char* key) {
        const auto& v = Field(item, key);
        if (!v.IsNumber() || !(v.GetDouble() > .001 && v.GetDouble() <= 120))
          throw std::invalid_argument(line.id + ": invalid " + key);
        return v.GetFloat();
      };
      line.seconds = number("travel_seconds");
      line.radius = number("board_radius_m");
      line.rider = Point(Field(item, "rider_offset_local"));
      const auto& rail = Field(item, "rail_points_cocos");
      if (!rail.IsArray() || rail.Size() < 2 || rail.Size() > 4096)
        throw std::invalid_argument("Invalid rail samples: " + line.id);
      std::vector<Vec3> points;
      for (const auto& v : rail.GetArray()) points.push_back(Point(v));
      if (Distance(points.front(), Point(Field(item, "dock_from_cocos"))) > .001f ||
          Distance(points.back(), Point(Field(item, "dock_to_cocos"))) > .001f)
        throw std::invalid_argument("Detached minecart dock: " + line.id);
      line.Bake(points);
      network.lines_.push_back(std::move(line));
    }
    return network;
  }

 private:
  static size_t Count(const ChapterMapConfig& c) {
    return std::count_if(c.edges.begin(), c.edges.end(),
                         [](const auto& e) { return e.IsMinecart(); });
  }
  std::vector<Line> lines_;
};
}  // namespace market::cart
