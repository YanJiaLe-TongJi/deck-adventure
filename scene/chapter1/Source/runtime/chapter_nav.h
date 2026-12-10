#pragma once
#include <functional>
#include <limits>
#include <map>
#include <queue>

#include "core/exploration/exploration.h"
#include "market_render.h"

namespace market {
struct Passage {
  std::string edge, to;
  Vec2 end, arrival, outward;
  float half_width = .92f;
  bool shared = false;
  std::vector<Vec2> route;
};
struct Place {
  std::string id, name;
  int number = 0;
  Vec2 pin, hub;
  std::vector<Passage> exits;
  const Passage& Via(const std::string& destination) const {
    for (const auto& e : exits)
      if (e.to == destination) return e;
    throw std::runtime_error("Unpaired exit from " + id + " to " + destination);
  }
};
struct RoadLine {
  std::string a, b;
  std::vector<Vec2> line;
};
class Chapter {
 public:
  Chapter() {
    rapidjson::Document doc;
    doc.Parse(FileUtils::getInstance()->getStringFromFile("Assets/chapter.json").c_str());
    if (doc.HasParseError() || !doc.IsObject()) throw std::runtime_error("Invalid chapter map");
    for (const auto& v : doc["nodes"].GetArray()) {
      Place n;
      n.id = v["id"].GetString();
      n.name = v["name"].GetString();
      n.number = v["number"].GetInt();
      n.pin = Read2(v["pin"]);
      n.hub = Read2(v["hub"]);
      for (const auto& p : v["ports"].GetArray()) {
        n.exits.push_back({p["edge"].GetString(), p["to"].GetString(), Read2(p["at"]),
                           Read2(p["arrival"]), Read2(p["direction"]),
                           p.HasMember("half_width") ? p["half_width"].GetFloat() : .92f,
                           p.HasMember("half_width")});
        for (const auto& at : p["route"].GetArray()) n.exits.back().route.push_back(Read2(at));
      }
      order.push_back(n.id);
      places.emplace(n.id, n);
    }
    for (const auto& v : doc["edges"].GetArray()) {
      RoadLine e;
      e.a = v["a"].GetString();
      e.b = v["b"].GetString();
      for (const auto& p : v["line"].GetArray()) e.line.push_back(Read2(p));
      roads.push_back(std::move(e));
    }
    for (const auto& n : places)
      for (const auto& p : n.second.exits) {
        const auto& reverse = places.at(p.to).Via(n.first);
        if (reverse.edge != p.edge || (reverse.outward + p.outward).length() > .002f)
          throw std::runtime_error("Mismatched road " + p.edge);
      }
  }
  // Graph-first binding when there is no surveyed TownWalk road/walk-grid package.
  explicit Chapter(const exploration::ChapterMapConfig& map) {
    for (size_t i = 0; i < map.nodes.size(); ++i) {
      const auto& n = map.nodes[i];
      const auto p = n.Anchor();
      const auto pin = n.map_pin.value_or(exploration::Vec2{768, 512});
      order.push_back(n.key);
      places.emplace(n.key, Place{n.key, n.name, static_cast<int>(i) + 1,
                                  {pin.x, pin.y}, {p.x, -p.z}, {}});
    }
  }
  int Id(const std::string& key) const { return places.at(key).number - 1; }
  int GridDistrict(const std::string& key) const {
    return static_cast<int>(std::find(order.begin(), order.end(), key) - order.begin()) + 1;
  }
  void CheckRules(const exploration::ChapterMapConfig& rules) const {
    if (rules.nodes.size() != places.size() || rules.edges.size() != roads.size())
      throw std::runtime_error("Town map assets do not match the gameplay graph");
    for (const auto& [key, place] : places) {
      const int id = Id(key);
      if (id < 0 || static_cast<size_t>(id) >= rules.nodes.size() || rules.nodes[id].key != key)
        throw std::runtime_error("Wrong district binding: " + key);
      for (const auto& exit : place.exits)
        if (rules.FindEdge(id, Id(exit.to)) < 0)
          throw std::runtime_error("Wrong gameplay road: " + exit.edge);
    }
    for (const auto& road : roads) {
      if (rules.FindEdge(Id(road.a), Id(road.b)) < 0)
        throw std::runtime_error("Missing gameplay road: " + road.a + " " + road.b);
      places.at(road.a).Via(road.b);
      places.at(road.b).Via(road.a);
    }
  }
  std::map<std::string, Place> places;
  std::vector<std::string> order;
  std::vector<RoadLine> roads;
};

// The raster already includes the traveller's foot radius, waterline, stairs,
// route corridors and solid meshes. Manual and map-directed travel share it.
class WalkGrid {
 public:
  WalkGrid(const std::string& place, const MarketModel& model) : model_(model) {
    std::ifstream input(fs::u8path("Assets/nodes/" + place + "/walk.bin"), std::ios::binary);
    input.read(reinterpret_cast<char*>(&w_), 4);
    input.read(reinterpret_cast<char*>(&h_), 4);
    input.read(reinterpret_cast<char*>(&west_), 4);
    input.read(reinterpret_cast<char*>(&south_), 4);
    input.read(reinterpret_cast<char*>(&step_), 4);
    if (!input || w_ < 1 || h_ < 1 || w_ > 2048 || h_ > 2048 || !(step_ > .01f))
      throw std::runtime_error("Invalid walk grid " + place);
    cells_.resize(w_ * h_);
    input.read(reinterpret_cast<char*>(cells_.data()), cells_.size());
    if (!input) throw std::runtime_error("Truncated walk grid " + place);
    std::ifstream region(fs::u8path("Assets/nodes/" + place + "/region.bin"), std::ios::binary);
    region_.resize(cells_.size());
    region.read(reinterpret_cast<char*>(region_.data()), region_.size());
    if (!region) throw std::runtime_error("Invalid district grid");
  }
  int District(Vec2 p) const {
    const int i = Index(p);
    return i < 0 ? 0 : region_[i];
  }
  bool Free(Vec2 p) const {
    const int i = Index(p);
    return i >= 0 && cells_[i];
  }
  Passage BoundarySlot(Passage slot, int from, int to) const {
    // The portal's sculpted marker and its painted district seam can differ by
    // a metre on curved/stair approaches. Align the blocker to the actual lane seam.
    const Vec2 authored = slot.end;
    float best = std::numeric_limits<float>::infinity();
    Vec2 last;
    int district = 0;
    for (size_t i = 1; i < slot.route.size(); ++i) {
      const Vec2 a = slot.route[i - 1], delta = slot.route[i] - a;
      const float length = delta.length();
      if (length < .001f) continue;
      const int steps = std::max(1, static_cast<int>(std::ceil(length / .06f)));
      for (int j = 0; j <= steps; ++j) {
        const Vec2 p = a + delta * (static_cast<float>(j) / steps);
        const int n = District(p);
        if (!Free(p) || !n) continue;
        if (n == to && district == from && p.distanceSquared(authored) < best) {
          best = p.distanceSquared(authored);
          slot.end = (p + last) * .5f;
          slot.outward = delta / length;
        }
        last = p;
        district = n;
      }
    }
    return slot;
  }
  bool Step(Vec2 a, Vec2 b) const {
    return Free(b) && std::abs(model_.Ground(a) - model_.Ground(b)) <= .186f;
  }
  using Access = std::function<bool(Vec2)>;
  bool Clear(Vec2 a, Vec2 b, const Access& allowed = {}) const {
    int count = std::max(1, int(std::ceil(a.distance(b) / (step_ * .30f))));
    if (!Free(a)) return false;
    Vec2 prev = a;
    for (int i = 1; i <= count; ++i) {
      Vec2 next = a + (b - a) * (float(i) / count);
      if (!Step(prev, next) || (allowed && !allowed(next))) return false;
      prev = next;
    }
    return true;
  }
  std::vector<Vec2> Path(Vec2 from, Vec2 to, const Access& allowed = {}) const {
    if (!Free(from) || !Free(to) || (allowed && (!allowed(from) || !allowed(to)))) return {};
    int start = Index(from), goal = Index(to);
    if (Clear(from, to, allowed)) return {to};
    std::vector<int> parent(cells_.size(), -1);
    std::queue<int> open;
    open.push(start);
    parent[start] = start;
    constexpr int moves[][2] = {{1, 0}, {-1, 0}, {0, 1},  {0, -1},
                                {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    while (!open.empty() && parent[goal] < 0) {
      int cur = open.front();
      open.pop();
      int x = cur % w_, y = cur / w_;
      for (auto& m : moves) {
        int nx = x + m[0], ny = y + m[1];
        if (nx < 0 || nx >= w_ || ny < 0 || ny >= h_) continue;
        int next = ny * w_ + nx;
        if (!cells_[next] || parent[next] >= 0 || !Step(Centre(cur), Centre(next)) ||
            (allowed && !allowed(Centre(next))))
          continue;
        if (m[0] && m[1] && (!cells_[y * w_ + nx] || !cells_[ny * w_ + x])) continue;
        parent[next] = cur;
        open.push(next);
      }
    }
    if (parent[goal] < 0) return {};
    std::vector<Vec2> all{to};
    for (int k = goal; k != start; k = parent[k]) all.push_back(Centre(k));
    all.push_back(from);
    std::reverse(all.begin(), all.end());
    std::vector<Vec2> route;
    for (size_t i = 0; i + 1 < all.size();) {
      size_t j = i + 1;
      while (j + 1 < all.size() && Clear(all[i], all[j + 1], allowed)) ++j;
      route.push_back(all[j]);
      i = j;
    }
    return route;
  }

 private:
  int Index(Vec2 p) const {
    int x = int(std::lround((p.x - west_) / step_)), y = int(std::lround((p.y - south_) / step_));
    return x < 0 || x >= w_ || y < 0 || y >= h_ ? -1 : y * w_ + x;
  }
  Vec2 Centre(int i) const { return Vec2(west_ + (i % w_) * step_, south_ + (i / w_) * step_); }
  const MarketModel& model_;
  int w_ = 0, h_ = 0;
  float west_ = 0, south_ = 0, step_ = 0;
  std::vector<uint8_t> cells_, region_;
};
inline int Facing(Vec2 d) {
  if (std::abs(d.x) > std::abs(d.y)) return d.x < 0 ? 1 : 2;
  return d.y > 0 ? 3 : 0;
}
}  // namespace market
