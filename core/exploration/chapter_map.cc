#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>

#include "core/exploration/exploration.h"
#include "third_party/rapidjson/document.h"

namespace exploration {
namespace {
using Json = rapidjson::Value;
const Json& Field(const Json& obj, const char* key) {
  if (!obj.IsObject() || !obj.HasMember(key))
    throw std::invalid_argument(std::string("Missing map field: ") + key);
  return obj[key];
}
std::string Text(const Json& o, const char* k) {
  const auto& v = Field(o, k);
  if (!v.IsString() || !v.GetStringLength()) throw std::invalid_argument(k);
  return {v.GetString(), v.GetStringLength()};
}
int Number(const Json& o, const char* k) {
  const auto& v = Field(o, k);
  if (!v.IsInt() || v.GetInt() < 0 || v.GetInt() > 1000000) throw std::invalid_argument(k);
  return v.GetInt();
}
Vec3 Position(const Json& v) {
  if (!v.IsArray() || v.Size() != 3) throw std::invalid_argument("Expected XYZ position");
  float values[3];
  for (unsigned i = 0; i < 3; ++i) {
    if (!v[i].IsNumber() || std::abs(v[i].GetDouble()) > std::numeric_limits<float>::max())
      throw std::invalid_argument("Invalid map coordinate");
    values[i] = static_cast<float>(v[i].GetDouble());
  }
  return {values[0], values[1], values[2]};
}
BossOvertimeModifier BossMod(const Json& v) {
  return {Number(v, "initial_block"), Number(v, "strength")};
}
}  // namespace
ChapterMapConfig ParseChapterMap(std::string_view json) {
  rapidjson::Document d;
  if (json.find('\0') != std::string_view::npos) throw std::invalid_argument("NUL in map JSON");
  d.Parse<rapidjson::kParseValidateEncodingFlag>(std::string(json).c_str());
  if (d.HasParseError())
    throw std::invalid_argument("Invalid chapter JSON at byte " +
                                std::to_string(d.GetErrorOffset()));
  ChapterMapConfig c;
  c.id = Text(d, "id");
  c.name = Text(d, "name");
  c.scenery = Text(d, "scenery");
  if (d.HasMember("baked_scenery")) c.baked_scenery = Text(d, "baked_scenery");
  c.boss_visual = Text(d, "boss_visual");
  c.initial_ap = Number(d, "initial_ap");
  c.blocked_count = Number(d, "blocked_count");
  const auto& rules = Field(d, "overtime");
  c.alert = BossMod(Field(rules, "tier1_boss"));
  const auto& penalty = Field(rules, "tier2_global");
  c.lockdown = {Number(penalty, "enemy_strength"), Number(penalty, "player_vulnerable")};
  c.chase_extra = BossMod(Field(rules, "tier3_extra"));
  c.chase_bonus_gold = Number(rules, "chase_bonus_gold");
  const auto& nodes = Field(d, "nodes");
  const auto& edges = Field(d, "edges");
  if (!nodes.IsArray() || !edges.IsArray()) throw std::invalid_argument("Expected map arrays");
  const std::map<std::string, NodeKind> kinds{{"START", NodeKind::kStart},
                                              {"COMBAT", NodeKind::kCombat},
                                              {"ELITE", NodeKind::kElite},
                                              {"EVENT", NodeKind::kEvent},
                                              {"BOSS", NodeKind::kBoss}};
  std::map<std::string, NodeId> ids;
  for (const auto& n : nodes.GetArray()) {
    auto kind = kinds.find(Text(n, "kind"));
    if (kind == kinds.end()) throw std::invalid_argument("Unknown landmark kind");
    MapNode node{Text(n, "id"),
                 Text(n, "name"),
                 Text(n, "content"),
                 kind->second,
                 Position(Field(n, "position")),
                 Position(Field(n, "offset"))};
    if (n.HasMember("battle_camera")) {
      const auto& camera = n["battle_camera"];
      node.battle_camera = MapNode::BattleCamera{Position(Field(camera, "eye")),
                                                 Position(Field(camera, "focus"))};
    }
    const int id = static_cast<int>(c.nodes.size());
    if (!ids.emplace(node.key, id).second)
      throw std::invalid_argument("Duplicate node " + node.key);
    if (node.kind == NodeKind::kStart) c.start = id;
    if (node.kind == NodeKind::kBoss) c.boss = id;
    c.nodes.push_back(std::move(node));
  }
  for (const auto& item : edges.GetArray()) {
    auto a = ids.find(Text(item, "from")), b = ids.find(Text(item, "to"));
    if (a == ids.end() || b == ids.end()) throw std::invalid_argument("Unknown road endpoint");
    MapEdge edge{a->second, b->second, false, {}, {}, {}};
    const auto& flag = Field(item, "breakable");
    if (!flag.IsBool()) throw std::invalid_argument("Invalid breakable flag");
    edge.breakable = flag.GetBool();
    if (edge.breakable) {
      edge.roadblock_prop_id = Text(item, "roadblock_prop_id");
      edge.roadblock_position = Position(Field(item, "roadblock_position"));
    }
    const auto& bends = Field(item, "bends");
    if (!bends.IsArray()) throw std::invalid_argument("Invalid road bends");
    for (const auto& point : bends.GetArray()) edge.bends.push_back(Position(point));
    c.edges.push_back(std::move(edge));
  }
  return c;
}
ChapterMapConfig LoadChapterMap(std::istream& input) {
  if (!input.good()) throw std::invalid_argument("Cannot read chapter map");
  return ParseChapterMap(std::string(std::istreambuf_iterator<char>(input), {}));
}
std::shared_ptr<const ChapterMapConfig> FirstChapterMap() {
  static const auto map = std::make_shared<const ChapterMapConfig>(ParseChapterMap(
#include "chapter1_map.inc"
      ));
  return map;
}
std::shared_ptr<const ChapterMapConfig> LegacyFirstChapterMap() {
  static const auto map = std::make_shared<const ChapterMapConfig>(ParseChapterMap(
#include "chapter1_legacy.inc"
      ));
  return map;
}
}  // namespace exploration
