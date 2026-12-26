#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <set>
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
std::string OptionalText(const Json& o, const char* k) {
  if (!o.HasMember(k)) return {};
  const auto& v = o[k];
  if (!v.IsString()) throw std::invalid_argument(std::string("Invalid ") + k);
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
float Real(const Json& v) {
  if (!v.IsNumber() || !std::isfinite(v.GetDouble()) || std::abs(v.GetDouble()) > 100000.f)
    throw std::invalid_argument("Invalid staging or polygon coordinate");
  return v.GetFloat();
}
Vec2 Point(const Json& v) {
  if (!v.IsArray() || v.Size() != 2) throw std::invalid_argument("Expected XY point");
  return {Real(v[0]), Real(v[1])};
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
  std::set<std::string> pooled_events;
  for (const auto& n : nodes.GetArray()) {
    auto kind = kinds.find(Text(n, "kind"));
    if (kind == kinds.end()) throw std::invalid_argument("Unknown landmark kind");
    MapNode node{Text(n, "id"),
                 Text(n, "name"),
                 Text(n, "content"),
                 kind->second,
                 Position(Field(n, "position")),
                 Position(Field(n, "offset"))};
    node.fortification_tier = OptionalText(n, "fortification_tier");
    node.portal_group = OptionalText(n, "portal_group");
    if (n.HasMember("event_pool")) {
      const auto& pool = n["event_pool"];
      if (node.kind != NodeKind::kEvent || !pool.IsArray() || pool.Size() < 2)
        throw std::invalid_argument("Invalid event pool: " + node.key);
      for (const auto& id : pool.GetArray()) {
        if (!id.IsString() || !id.GetStringLength() ||
            !pooled_events.emplace(id.GetString(), id.GetStringLength()).second)
          throw std::invalid_argument("Invalid or repeated landmark event: " + node.key);
        node.event_pool.emplace_back(id.GetString(), id.GetStringLength());
      }
      if (std::find(node.event_pool.begin(), node.event_pool.end(), node.content) ==
          node.event_pool.end())
        throw std::invalid_argument("Missing default event: " + node.key);
    }
    if (n.HasMember("map_pin")) {
      const auto pin = Point(n["map_pin"]);
      if (pin.x < 0 || pin.x > 1536 || pin.y < 0 || pin.y > 1024)
        throw std::invalid_argument("Pin outside map");
      node.map_pin = pin;
    }
    if (n.HasMember("battle_camera")) {
      const auto& camera = n["battle_camera"];
      node.battle_camera =
          MapNode::BattleCamera{Position(Field(camera, "eye")), Position(Field(camera, "focus"))};
    }
    if (n.HasMember("battle_staging")) {
      const auto& v = n["battle_staging"];
      const auto& enemies = Field(v, "enemy_spots");
      if (!enemies.IsArray() || enemies.Size() != 3) throw std::invalid_argument("enemy_spots");
      node.staging = NodeBattleStaging{Point(Field(v, "hero_spot")),
                                       Point(Field(v, "landmark_spot")),
                                       {Point(enemies[0]), Point(enemies[1]), Point(enemies[2])},
                                       Real(Field(v, "view_turn"))};
      if (std::abs(node.staging->view_turn) > 60)
        throw std::invalid_argument("Invalid staging view turn");
    }
    if (n.HasMember("region_polygon")) {
      const auto& poly = n["region_polygon"];
      if (!poly.IsArray() || poly.Size() < 3) throw std::invalid_argument("region_polygon");
      for (const auto& p : poly.GetArray()) {
        const auto xy = Point(p);
        if (xy.x < 0 || xy.x > 1536 || xy.y < 0 || xy.y > 1024)
          throw std::invalid_argument("Region outside map");
        node.region_polygon.push_back(xy);
      }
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
    for (const char* key : {"directed", "one_way"}) {
      if (!item.HasMember(key)) continue;
      if (!item[key].IsBool()) throw std::invalid_argument("Invalid direction flag");
      edge.directed |= item[key].GetBool();
    }
    for (const char* key : {"kind", "traversal"}) {
      if (!item.HasMember(key)) continue;
      const auto kind = Text(item, key);
      if (kind == "zipline") edge.traversal = EdgeTraversal::kZipline;
      else if (kind == "teleport") edge.traversal = EdgeTraversal::kTeleport;
      else if (kind == "minecart") edge.traversal = EdgeTraversal::kMinecart;
      else if (kind != "road") throw std::invalid_argument("Unknown edge traversal: " + kind);
    }
    edge.portal_group = OptionalText(item, "portal_group");
    if (edge.breakable) {
      edge.roadblock_prop_id = Text(item, "roadblock_prop_id");
      edge.roadblock_position = Position(Field(item, "roadblock_position"));
    }
    const auto& bends = Field(item, "bends");
    if (!bends.IsArray()) throw std::invalid_argument("Invalid road bends");
    for (const auto& point : bends.GetArray()) edge.bends.push_back(Position(point));
    c.edges.push_back(std::move(edge));
  }
  if (d.HasMember("blockade_zones")) {
    const std::map<std::string, BlockadeKind> types{
        {"bridge_collapse", BlockadeKind::kBridgeCollapse},
        {"rubble_slide", BlockadeKind::kRubbleSlide},
        {"spiked_barricade", BlockadeKind::kSpikedBarricade},
        {"siege_wreckage", BlockadeKind::kSiegeWreckage}};
    if (!d["blockade_zones"].IsArray()) throw std::invalid_argument("blockade_zones");
    for (const auto& z : d["blockade_zones"].GetArray()) {
      const auto type = types.find(Text(z, "kind"));
      if (type == types.end()) throw std::invalid_argument("Unknown blockade kind");
      BlockadeZone zone{Text(z, "id"),    Text(z, "family"), Text(z, "reason"),
                        Text(z, "badge"), type->second,      {}};
      const auto& members = Field(z, "nodes");
      if (!members.IsArray()) throw std::invalid_argument("Invalid blockade nodes");
      for (const auto& key : members.GetArray()) {
        if (!key.IsString() || !ids.count(key.GetString()))
          throw std::invalid_argument("Unknown blockade district");
        zone.nodes.push_back(ids.at(key.GetString()));
      }
      c.blockade_zones.push_back(std::move(zone));
    }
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
std::shared_ptr<const ChapterMapConfig> TownChapterMap() {
  static const auto map = std::make_shared<const ChapterMapConfig>(ParseChapterMap(
#include "chapter1_town.inc"
      ));
  return map;
}
std::shared_ptr<const ChapterMapConfig> TownV5ChapterMap() {
  static const auto map = [] {
    // The surveyed road curves exceed MSVC's concatenated literal size limit.
    static constexpr const char* lines[] = {
#include "chapter1_town_v5.inc"
    };
    std::string json;
    for (const auto* line : lines) json += line;
    return std::make_shared<const ChapterMapConfig>(ParseChapterMap(json));
  }();
  return map;
}
std::shared_ptr<const ChapterMapConfig> SecondChapterMap() {
  static const auto map = std::make_shared<const ChapterMapConfig>(ParseChapterMap(
#include "chapter2_canyon.inc"
      ));
  return map;
}
std::shared_ptr<const ChapterMapConfig> LegacyForgeChapterMap() {
  static const auto map = std::make_shared<const ChapterMapConfig>(ParseChapterMap(
#include "chapter3_forge_legacy.inc"
      ));
  return map;
}
std::shared_ptr<const ChapterMapConfig> ThirdChapterMap() {
  static const auto map = std::make_shared<const ChapterMapConfig>(ParseChapterMap(
#include "chapter3_forge.inc"
      ));
  return map;
}
namespace {
std::shared_ptr<const ChapterMapConfig> WithoutEventPools(const ChapterMapConfig& base) {
  auto copy = std::make_shared<ChapterMapConfig>(base);
  for (auto& node : copy->nodes) node.event_pool.clear();
  return copy;
}
}  // namespace
std::shared_ptr<const ChapterMapConfig> FixedCanyonChapterMap() {
  static const auto map = WithoutEventPools(*SecondChapterMap());
  return map;
}
std::shared_ptr<const ChapterMapConfig> FixedForgeChapterMap() {
  static const auto map = WithoutEventPools(*ThirdChapterMap());
  return map;
}
std::shared_ptr<const ChapterMapConfig> PreviousCanyonChapterMap() {
  static const auto map = [] {
    // The old map predates the snow bestiary. Indexing follows its stable node IDs.
    static constexpr const char* content[] = {
        "entrance",     "field_patrol", "ash_raider",     "lost_crate",     "dusty_shrine",
        "field_patrol", "vanguard",     "bridge_raiders", "vanguard",       "bog_spider",
        "vanguard",     "lost_crate",   "lost_crate",     "bridge_raiders", "bridge_raiders",
        "dusty_shrine", "gate_guard",   "gate_guard",     "gate_guard",     "gate_guard",
        "vanguard",     "dusty_shrine", "gate_guard",     "gate_guard",     "barlok"};
    auto cfg = std::make_shared<ChapterMapConfig>(*FixedCanyonChapterMap());
    cfg->boss_visual = "VALLEY_BARLOK";
    if (cfg->nodes.size() != std::size(content)) throw std::logic_error("Legacy glacier layout");
    for (size_t i = 0; i < cfg->nodes.size(); ++i) cfg->nodes[i].content = content[i];
    return cfg;
  }();
  return map;
}
std::shared_ptr<const ChapterMapConfig> PreviousForgeChapterMap() {
  static const auto map = [] {
    // Keep the fixed portal directions and minecart edges of the most recent
    // traversal graph, but use its original content for pre-dragon saves.
    const auto& old = *LegacyForgeChapterMap();
    auto cfg = std::make_shared<ChapterMapConfig>(*FixedForgeChapterMap());
    cfg->boss_visual = old.boss_visual;
    for (size_t i = 0; i < cfg->nodes.size(); ++i) {
      if (old.nodes.at(i).key != cfg->nodes[i].key) throw std::logic_error("Legacy forge layout");
      cfg->nodes[i].content = old.nodes[i].content;
    }
    return cfg;
  }();
  return map;
}
}  // namespace exploration
