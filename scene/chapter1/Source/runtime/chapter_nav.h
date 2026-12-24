#pragma once
#include <functional>
#include <limits>
#include <map>
#include <queue>

#include "core/exploration/exploration.h"
#include "market_render.h"
#include "town_manifest.h"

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
    const auto doc =
        ParseTownManifest(FileUtils::getInstance()->getStringFromFile("Assets/chapter.json"));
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

inline int Facing(Vec2 d) {
  if (std::abs(d.x) > std::abs(d.y)) return d.x < 0 ? 1 : 2;
  return d.y > 0 ? 3 : 0;
}
}  // namespace market
