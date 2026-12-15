#include <array>
#include <iterator>
#include <stdexcept>
#include <string_view>

#include "chapter/valley.h"

namespace act {
namespace {
namespace ex = exploration;
using E = Effect;
using O = ex::OccupationState;
using T = ex::EncounterTier;
enum class Ecology { Sanctuary, Workshop, Supply, Defense, Trial };
enum class Quota { Rest, Craft, Relic };

struct District {
  std::string_view key;
  Ecology ecology;
  bool outer = false;
  bool stronghold = false;
};
constexpr District kDistricts[] = {{"start", Ecology::Defense},
                                   {"barn", Ecology::Supply, true},
                                   {"wood", Ecology::Trial, true},
                                   {"dock", Ecology::Supply, true},
                                   {"watergate", Ecology::Defense, true},
                                   {"toll", Ecology::Supply, true},
                                   {"bridge", Ecology::Defense},
                                   {"south", Ecology::Defense, false, true},
                                   {"chapel", Ecology::Sanctuary, true},
                                   {"orchard", Ecology::Supply, true},
                                   {"eastgate", Ecology::Defense},
                                   {"post", Ecology::Defense, false, true},
                                   {"wheel", Ecology::Workshop},
                                   {"homes", Ecology::Supply},
                                   {"mill", Ecology::Trial, true},
                                   {"market", Ecology::Supply},
                                   {"forge", Ecology::Workshop},
                                   {"sTop", Ecology::Trial},
                                   {"store", Ecology::Supply},
                                   {"armory", Ecology::Workshop, false, true},
                                   {"boss", Ecology::Trial, false, true},
                                   {"high_chapel", Ecology::Sanctuary},
                                   {"viaduct", Ecology::Defense},
                                   {"falls", Ecology::Trial},
                                   {"northgate", Ecology::Defense}};

struct Landmark {
  const char* id;
  Ecology ecology;
  std::string_view preferred;
  Event event;
};
const vector<Landmark>& Landmarks() {
  using L = Ecology;
  using R = Region;
  using P = Potion;
  static const vector<Landmark> landmarks{
      {"chapel_relic",
       L::Sanctuary,
       "chapel",
       {R::Grove,
        "瓦砾下的圣物",
        "石棺已经破开，祭司留下的圣物仍被裹在蜡布里。",
        {{"揭开蜡布", "从基础池获得一件遗物", {{E::Relic}}}}}},
      {"chapel_oracle",
       L::Sanctuary,
       "chapel",
       {R::Grove,
        "残存神谕",
        "碎玻璃投下三道浅光，残碑背面还刻着另一条训诫。",
        {{"聆听三道回声", "从三张神谕卡中选一张", {{E::Draft}}},
         {"临摹石刻", "选择一张牌升级", {{E::Upgrade}}}}}},
      {"chapel_altar",
       L::Sanctuary,
       "chapel",
       {R::Grove,
        "夺回祭坛",
        "守军的炉灰覆盖了祭坛。灰堆下面还藏有一件祭器。",
        {{"触碰余烬", "失去 6 生命，从稀有池获得一件遗物", {{E::Hp, -6}, {E::Relic, 1}}},
         {"收集灯油", "获得能量药水", {{E::Potion, int(P::Energy)}}}}}},
      {"bell_vestry",
       L::Sanctuary,
       "high_chapel",
       {R::Grove,
        "断钟楼藏室",
        "钟摆背后有一间狭小的藏室。守钟人还在等回来的脚步。",
        {{"收下守钟人的赠礼", "获得 32 金", {{E::Gold, 32}}},
         {"听他指路", "侦察两跳内的未封锁道路", {{E::Scout, 2}}}}}},
      {"anvil",
       L::Workshop,
       "forge",
       {R::Grove,
        "炉火未熄",
        "铁匠拢住余火，火钳旁排着几件未完工的器具。",
        {{"趁热重锻", "选择一张牌升级", {{E::Upgrade}}},
         {"卸下旧件", "选择一张牌移除", {{E::Remove}}}}}},
      {"wheel_workbench",
       L::Workshop,
       "wheel",
       {R::Grove,
        "磨坊主的台钳",
        "水车还在缓慢转动，磨坊主把工作台让给你。",
        {{"重新配重", "选择一张牌升级", {{E::Upgrade}}},
         {"清掉累赘", "选择一张牌移除", {{E::Remove}}}}}},
      {"armory_rack",
       L::Workshop,
       "armory",
       {R::Grove,
        "封存的军械架",
        "铁架上有开封的刀匣，也有一盒尚未发往前线的器具。",
        {{"校准装备", "选择一张牌升级", {{E::Upgrade}}},
         {"启封器具匣", "获得力量药水", {{E::Potion, int(P::Strength)}}}}}},
      {"hay_shelter",
       L::Supply,
       "barn",
       {R::Grove,
        "干草下的歇脚处",
        "半边屋顶仍然挡风，空粮袋里还留着一捆干绷带。",
        {{"停下包扎", "回复 14 生命", {{E::Hp, 14}}}}}},
      {"orchard_press",
       L::Supply,
       "orchard",
       {R::Grove,
        "果园榨汁台",
        "压板下堆着未被踩坏的苹果，石槽里有清甜的果汁。",
        {{"喝下果汁", "回复 12 生命", {{E::Hp, 12}}},
         {"捡走果农零钱", "获得 22 金", {{E::Gold, 22}}}}}},
      {"hearth",
       L::Supply,
       "homes",
       {R::Grove,
        "西岸炉边",
        "屋里的人只敢点一盏小灯，但他们已经烧好了热水。",
        {{"取暖包扎", "回复 16 生命", {{E::Hp, 16}}},
         {"带幸存者出门", "侦察两跳内的未封锁道路", {{E::Scout, 2}}}}}},
      {"miller_rations",
       L::Supply,
       "toll",
       {R::Grove,
        "干草车的暗格",
        "赶车人把征粮的记录藏在座板下，旁边是一小包口粮。",
        {{"补充口粮", "回复 10 生命", {{E::Hp, 10}}},
         {"翻看征粮簿", "获得 24 金", {{E::Gold, 24}}}}}},
      {"wharf_crate",
       L::Supply,
       "dock",
       {R::Grove,
        "倒扣的补给箱",
        "绳索勾住了一只还没进水的木箱。",
        {{"取出药瓶", "获得格挡药水", {{E::Potion, int(P::Block)}}},
         {"清点箱底", "获得 25 金", {{E::Gold, 25}}}}}},
      {"market_box",
       L::Supply,
       "market",
       {R::Grove,
        "集市寄存匣",
        "摊主托你带走未能送出的行李，免得它们被下一拨人抢去。",
        {{"打开寄存匣", "从基础池获得一件遗物", {{E::Relic}}},
         {"只拿散钱", "获得 27 金", {{E::Gold, 27}}}}}},
      {"warehouse_cache",
       L::Supply,
       "store",
       {R::Grove,
        "仓街封签木箱",
        "盖上的封签还没干，撬痕却已经被人重新抹平。",
        {{"掀开箱盖", "获得火焰药水", {{E::Potion, int(P::Fire)}}},
         {"取走货单", "获得 28 金", {{E::Gold, 28}}}}}},
      {"scout_post",
       L::Defense,
       "post",
       {R::Grove,
        "岗楼瞭望台",
        "从断裂的扶梯上去，还能看见山道上的旗号。",
        {{"登高记下旗号", "侦察两跳内的未封锁道路", {{E::Scout, 2}}}}}},
      {"signal_orders",
       L::Defense,
       "south",
       {R::Grove,
        "军令铜筒",
        "未送出的军令记着换岗时刻，沿途可以省下一程。",
        {{"依照换岗表赶路", "行动力 +1", {{E::ActionPoints, 1}}},
         {"倒出筒底碎银", "获得 20 金", {{E::Gold, 20}}}}}},
      {"bridge_lines",
       L::Defense,
       "bridge",
       {R::Grove,
        "桥防巡查图",
        "守桥人留下的标线穿过几条隐蔽的短巷。",
        {{"描下巡查图", "侦察两跳内的未封锁道路", {{E::Scout, 2}}},
         {"带走拒马旁的药瓶", "获得火焰药水", {{E::Potion, int(P::Fire)}}}}}},
      {"mill_watch",
       L::Trial,
       "mill",
       {R::Grove,
        "断翼上的旗布",
        "爬过缺了两级的木梯，从断翼间可以看清河弯。",
        {{"登上木梯", "侦察两跳内的未封锁道路", {{E::Scout, 2}}},
         {"沿风声演练", "从三张牌中选一张", {{E::Draft}}}}}},
      {"plaza_trial",
       L::Trial,
       "boss",
       {R::Grove,
        "裂泉残阵",
        "废阵仍按某种节奏亮起，微光沿石缝汇向熟悉的剑路。",
        {{"踏过残阵", "失去 4 生命，从三张牌中选一张", {{E::Hp, -4}, {E::Draft}}},
         {"收好阵眼碎片", "获得 26 金", {{E::Gold, 26}}}}}},
      {"falls_pool",
       L::Trial,
       "falls",
       {R::Grove,
        "瀑口寒潭",
        "冰水洗掉护甲上的血迹，一只药瓶卡在石槽尽头。",
        {{"清洗伤口", "回复 12 生命", {{E::Hp, 12}}},
         {"捡起药瓶", "获得敏捷抽牌药水", {{E::Potion, int(P::Swift)}}}}}},
      {"chapel_supplies",
       L::Sanctuary,
       "chapel",
       {R::Grove,
        "瓦砾下的蜡布袋",
        "圣物已经被人取走。蜡布裹着完好无损的一瓶药。",
        {{"收起药瓶", "获得格挡药水", {{E::Potion, int(P::Block)}}},
         {"取走烛台碎银", "获得 24 金", {{E::Gold, 24}}}}}},
      {"market_supplies",
       L::Supply,
       "market",
       {R::Grove,
        "集市寄存匣",
        "摊主托你带走药瓶和来不及收账的零钱。",
        {{"打开寄存匣", "获得敏捷抽牌药水", {{E::Potion, int(P::Swift)}}},
         {"只拿散钱", "获得 27 金", {{E::Gold, 27}}}}}}};
  return landmarks;
}

bool Provides(const Event& event, Quota quota) {
  for (const auto& choice : event.choices)
    for (const auto& change : choice.changes) {
      if (quota == Quota::Rest && change.type == E::Hp && change.n > 0) return true;
      if (quota == Quota::Craft && (change.type == E::Upgrade || change.type == E::Remove))
        return true;
      if (quota == Quota::Relic && change.type == E::Relic) return true;
    }
  return false;
}

vector<ex::NodeRuntimePlan> PlanTown(const ex::ExplorationEngine& topology, std::uint64_t seed) {
  // Layout generation must not advance the combat/loot stream or the roadblock stream.
  Random rng{seed ^ 0x7269766572746f77ULL};
  const auto& map = topology.config();
  if (map.nodes.size() != std::size(kDistricts))
    throw std::logic_error("Wrong town district count");
  vector<ex::NodeRuntimePlan> plans(map.nodes.size());
  vector<int> districts;
  for (size_t i = 0; i < map.nodes.size(); ++i) {
    if (map.nodes[i].key != kDistricts[i].key) throw std::logic_error("Misordered town district");
    if (static_cast<int>(i) == map.start || static_cast<int>(i) == map.boss ||
        topology.blocked_nodes()[i])
      continue;
    if (kDistricts[i].stronghold) {
      plans[i].occupation = O::kFortified;
      plans[i].tier = T::kTierElite;
    } else {
      districts.push_back(static_cast<int>(i));
      plans[i].tier = kDistricts[i].outer ? T::kTierWeak : T::kTierNormal;
    }
  }
  plans[map.boss].tier = T::kTierBoss;
  plans[map.boss].encounter = map.nodes[map.boss].content;
  rng.Shuffle(districts);
  int elites = static_cast<int>(std::count_if(
      plans.begin(), plans.end(), [](const auto& p) { return p.occupation == O::kFortified; }));
  while (elites < 2) {
    auto& plan = plans[districts.back()];
    districts.pop_back();
    plan.occupation = O::kFortified;
    plan.tier = T::kTierElite;
    ++elites;
  }
  // Retain safe stops without flooding the smaller open graph with guards.
  for (size_t i = (districts.size() + 1) / 2; i < districts.size(); ++i)
    plans[districts[i]].occupation = O::kOccupied;
  std::array<vector<string>, 3> encounters;
  for (const auto& e : TownEncounters()) encounters.at(static_cast<int>(e.rank)).push_back(e.id);
  for (auto& pool : encounters) rng.Shuffle(pool);
  for (auto& plan : plans) {
    if (!plan.Guarded()) continue;
    auto& pool = encounters.at(static_cast<int>(plan.tier));
    if (pool.empty()) throw std::logic_error("Town encounter pool exhausted");
    plan.encounter = pool.back();
    pool.pop_back();
  }

  const auto& events = Landmarks();
  auto event_id = [&](std::string_view key) {
    const auto found = std::find_if(events.begin(), events.end(),
                                    [&](const auto& event) { return event.id == key; });
    if (found == events.end()) throw std::logic_error("Missing town event");
    return static_cast<int>(found - events.begin());
  };
  const int chapel_supplies = event_id("chapel_supplies");
  const int market_supplies = event_id("market_supplies");
  const int market_relic = event_id("market_box");
  Random supply_rng{seed ^ 0x72697665726c6f6fULL};
  const bool direct_relic = supply_rng.Below(3) == 0;
  vector<bool> used(events.size());
  vector<int> shuffled;
  for (int i = 3; i < static_cast<int>(events.size()); ++i)
    if (i != chapel_supplies && i != market_supplies) shuffled.push_back(i);
  rng.Shuffle(shuffled);
  auto place = [&](int node, int event) {
    plans[node].features.push_back({events[event].id});
    used[event] = true;
  };
  const int chapel = 8;
  bool ordinary_relic = false;
  if (!topology.blocked_nodes()[chapel]) {
    const int event = rng.Below(plans[chapel].Guarded() ? 3 : 2);
    place(chapel, event == 0 && !direct_relic ? chapel_supplies : event);
    ordinary_relic = event == 0 && direct_relic;
  }
  auto available = [&](int n) {
    return n != map.start && n != map.boss && !topology.blocked_nodes()[n];
  };

  // Prefer the authored district, then a matching district, then an open fallback.
  // Reserve distinct slots before the optional ecology pass.
  for (auto [quota, minimum] : {std::pair{Quota::Rest, 2}, {Quota::Craft, 2}}) {
    int left = minimum;
    for (int i : shuffled) {
      if (used[i] || !Provides(events[i].event, quota)) continue;
      int best = -1, score = -1;
      for (int n = 0; n < static_cast<int>(map.nodes.size()); ++n) {
        if (!available(n) || !plans[n].features.empty()) continue;
        const int fit = events[i].preferred == kDistricts[n].key     ? 4
                        : events[i].ecology == kDistricts[n].ecology ? 2
                                                                     : 0;
        const int rank = fit + !plans[n].Guarded();
        if (rank > score) {
          best = n;
          score = rank;
        }
      }
      if (best >= 0) {
        place(best, i);
        --left;
      }
      if (left == 0) break;
    }
    if (left) throw std::logic_error("Town event quota cannot be satisfied");
  }
  if (!ordinary_relic) {
    // Market is not a blockade candidate and always has a free second slot.
    place(15, direct_relic ? market_relic : market_supplies);
  }
  for (int i : shuffled) {
    if (used[i] || Provides(events[i].event, Quota::Relic) || rng.Below(5) == 0) continue;
    vector<int> compatible;
    int preferred = -1;
    for (size_t n = 1; n + 1 < map.nodes.size(); ++n) {
      if (!available(static_cast<int>(n)) || n == chapel || plans[n].features.size() == 2) continue;
      if (events[i].preferred == kDistricts[n].key) preferred = static_cast<int>(n);
      if (events[i].ecology == kDistricts[n].ecology && plans[n].features.empty())
        compatible.push_back(static_cast<int>(n));
    }
    if (preferred >= 0 && (compatible.empty() || rng.Below(4) != 0))
      place(preferred, i);
    else if (!compatible.empty())
      place(compatible[rng.Below(static_cast<int>(compatible.size()))], i);
  }
  return plans;
}
}  // namespace

const std::map<string, Event>& TownEvents() {
  static const auto events = [] {
    std::map<string, Event> result;
    for (const auto& landmark : Landmarks()) result.emplace(landmark.id, landmark.event);
    return result;
  }();
  return events;
}

const vector<Encounter>& TownEncounters() {
  using R = Rank;
  const auto g = Region::Grove;
  static const vector<Encounter> encounters{
      {"river_weak_raider", "散落的劫掠者", g, R::Weak, {{"VALLEY_RAIDER"}}},
      {"river_weak_patrol", "掉队的巡逻兵", g, R::Weak, {{"VALLEY_PATROL"}}},
      {"river_weak_spider", "河滩毒蛛", g, R::Weak, {{"VALLEY_SPIDER"}}},
      {"river_weak_flask", "孤身瓶手", g, R::Weak, {{"VALLEY_THROWER"}}},
      {"river_weak_horn", "掉队的号角手", g, R::Weak, {{"VALLEY_HORN"}}},
      {"river_weak_pair", "村道劫匪", g, R::Weak, {{"VALLEY_RAIDER"}, {"VALLEY_PATROL"}}},
      {"river_weak_web", "林缘伏击", g, R::Weak, {{"VALLEY_SPIDER"}, {"VALLEY_PATROL"}}},
      {"river_weak_sling", "河畔散兵", g, R::Weak, {{"VALLEY_RAIDER"}, {"VALLEY_THROWER"}}},
      {"river_doubles", "街巷掠夺队", g, R::Normal, {{"VALLEY_RAIDER"}, {"VALLEY_RAIDER"}}},
      {"river_patrols", "石阶巡逻队", g, R::Normal, {{"VALLEY_PATROL"}, {"VALLEY_PATROL"}}},
      {"river_flasks", "毒瓶手编队", g, R::Normal, {{"VALLEY_THROWER"}, {"VALLEY_THROWER"}}},
      {"river_iron", "孤立的持盾铁卫", g, R::Normal, {{"VALLEY_GUARD"}}},
      {"river_horn_raid", "号角劫掠队", g, R::Normal, {{"VALLEY_HORN"}, {"VALLEY_RAIDER"}}},
      {"river_horn_patrol", "城门号角哨", g, R::Normal, {{"VALLEY_HORN"}, {"VALLEY_PATROL"}}},
      {"river_horn_flask", "毒烟号令", g, R::Normal, {{"VALLEY_HORN"}, {"VALLEY_THROWER"}}},
      {"river_bottle_patrol", "仓街混编队", g, R::Normal, {{"VALLEY_PATROL"}, {"VALLEY_THROWER"}}},
      {"river_bridge_guard", "桥头铁卫", g, R::Normal, {{"VALLEY_GUARD"}, {"VALLEY_RAIDER"}}},
      {"river_lock_guard", "水门盾阵", g, R::Normal, {{"VALLEY_GUARD"}, {"VALLEY_SPIDER"}}},
      {"river_bridge_web", "桥洞毒蛛", g, R::Normal, {{"VALLEY_SPIDER"}, {"VALLEY_SPIDER"}}},
      {"river_web_flask", "巷口毒网", g, R::Normal, {{"VALLEY_SPIDER"}, {"VALLEY_THROWER"}}},
      {"river_elite_gate", "正门重装守卫", g, R::Elite, {{"VALLEY_GUARD"}, {"VALLEY_PATROL"}}},
      {"river_elite_wall", "双盾铁卫", g, R::Elite, {{"VALLEY_GUARD"}, {"VALLEY_GUARD"}}},
      {"river_elite_flask", "军械库盾瓶阵", g, R::Elite, {{"VALLEY_GUARD"}, {"VALLEY_THROWER"}}},
      {"river_elite_horn", "督军亲卫号阵", g, R::Elite, {{"VALLEY_GUARD"}, {"VALLEY_HORN"}}}};
  return encounters;
}
const vector<Relic>& TownRelicPool(bool high_tier) {
  static const vector<Relic> basic{Relic::Anchor,     Relic::Vajra,      Relic::Bag,
                                   Relic::Strawberry, Relic::Orichalcum, Relic::BloodVial};
  static const vector<Relic> high{Relic::Scales,    Relic::Marble,      Relic::Lantern,
                                  Relic::Clay,      Relic::HappyFlower, Relic::LostWisp,
                                  Relic::ScoutGlass};
  return high_tier ? high : basic;
}
Run StartTown(std::uint64_t seed, int ascension) {
  return StartTownOnMap(seed, ascension, ex::TownChapterMap());
}
Run StartTownOnMap(std::uint64_t seed, int ascension,
                   std::shared_ptr<const ex::ChapterMapConfig> map) {
  Run r = Start(seed, Region::Grove, ascension);
  const ex::ExplorationEngine topology(map, seed);
  r.exploration.emplace(map, seed, PlanTown(topology, seed));
  r.boss = &ValleyEncounter(map->nodes[map->boss].content);
  r.screen = Screen::Map;
  r.last = "抵达镇外三岔口";
  return r;
}
bool HasFullMapIntel(const Player& player) { return player.Has(Relic::ScoutGlass); }

std::optional<NodeIntel> TownNodeIntel(const Run& run, ex::NodeId node) {
  if (!InTown(run)) return std::nullopt;
  const auto& map = *run.exploration;
  if (node < 0 || static_cast<size_t>(node) >= map.visibility().size() ||
      map.blocked_nodes()[node] || map.visibility()[node] == ex::VisibilityState::kUnseen)
    return std::nullopt;
  const auto& plan = map.plans()[node];
  const bool boss = node == map.config().boss;
  NodeIntel intel;
  intel.landmark = map.config().nodes[node].name;
  intel.has_enemy = plan.Guarded() || (boss && map.phase() != ex::Phase::kWon);
  intel.is_elite = plan.occupation == O::kFortified;
  intel.has_event_or_chest = std::any_of(plan.features.begin(), plan.features.end(),
                                         [](const auto& f) { return !f.consumed; });
  intel.cleared = !intel.has_enemy && (plan.occupation == O::kLiberated ||
                                       map.states()[node] == ex::NodeState::kCleared || boss);
  if (!HasFullMapIntel(run.player)) return intel;
  auto& full = intel.full.emplace();
  if (intel.has_enemy) {
    full.encounter_name = ValleyEncounter(plan.encounter).name;
    full.rewards.push_back(boss             ? "稀有选牌 · 金币 · 高阶遗物"
                           : intel.is_elite ? "选牌 · 金币 · 高阶遗物"
                                            : "选牌 · 金币");
  }
  for (const auto& feature : plan.features) {
    if (feature.consumed) continue;
    const auto& event = ValleyEvent(feature.content);
    full.event_names.push_back(event.name);
    string summary;
    for (const auto& choice : event.choices) {
      if (!summary.empty()) summary += " / ";
      summary += choice.detail;
    }
    full.rewards.push_back(std::move(summary));
  }
  return intel;
}
}  // namespace act
