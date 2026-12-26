#include "chapter/valley.h"

#include <fstream>
#include <map>
#include <stdexcept>

namespace act {
namespace {
std::shared_ptr<const exploration::ChapterMapConfig>& CampaignMap() {
  static auto map = exploration::FirstChapterMap();
  return map;
}
}  // namespace
std::shared_ptr<const exploration::ChapterMapConfig> PreviousStreetMap() {
  static const auto map = std::make_shared<const exploration::ChapterMapConfig>(
      exploration::ParseChapterMap(
#include "chapter1_streets_v4.inc"
          ));
  return map;
}
void LoadValleyMapFile(const std::filesystem::path& file) {
  if (!std::filesystem::exists(file)) return;  // Standalone headless binaries embed the same JSON.
  std::ifstream input(file, std::ios::binary);
  auto map =
      std::make_shared<const exploration::ChapterMapConfig>(exploration::LoadChapterMap(input));
  exploration::ExplorationEngine checked(map, 0);
  for (const auto& n : map->nodes) {
    if (n.kind == exploration::NodeKind::kEvent) {
      ValleyEvent(n.content);
      for (const auto& id : n.event_pool) ValleyEvent(id);
    } else if (n.kind != exploration::NodeKind::kStart)
      ValleyEncounter(n.content);
  }
  CampaignMap() = std::move(map);
}
const vector<Monster>& ValleyMonsters() {
  static const vector<Monster> monsters{
      {"VALLEY_RAIDER",
       "烬鳞劫掠者",
       18,
       22,
       {},
       {{"SLASH", "劈砍", 5, 1, 0, 0, {}}, {"GUARD", "架刀", 3, 1, 3, 0, {}}},
       {0, 1}},
      {"VALLEY_PATROL",
       "掠夺巡逻兵",
       18,
       23,
       {},
       {{"JAB", "刺击", 4, 1, 0, 0, {}}, {"PRESS", "压迫", 3, 1, 0, 0, {{"VULNERABLE", 1}}}},
       {0, 1}},
      {"VALLEY_SPIDER",
       "腐沼毒蛛",
       22,
       27,
       {},
       {{"BITE", "毒牙", 6, 1, 0, 0, {}}, {"WEB", "缠丝", 0, 1, 2, 0, {{"WEAK", 1}}}},
       {0, 1, 0}},
      {"VALLEY_THROWER",
       "毒瓶投掷手",
       16,
       20,
       {},
       {{"FLASK", "掷毒瓶", 4, 1, 0, 0, {{"FRAIL", 1}}}, {"SLING", "投石", 5, 1, 0, 0, {}}},
       {0, 1}},
      {"VALLEY_GUARD",
       "持盾铁卫",
       33,
       37,
       {{"PLATING", 3}},
       {{"SHIELD", "列盾", 0, 1, 7, 0, {}},
        {"BASH", "盾击", 8, 1, 0, 0, {}},
        {"RIPOSTE", "负伤反击", 5, 2, 0, 0, {}}},
       {0, 1}},
      {"VALLEY_BARLOK",
       "灰烬督军·巴洛克",
       76,
       76,
       {},
       {{"SWEEP", "横斩", 8, 1, 0, 0, {}},
        {"RALLY", "集结", 0, 1, 6, 0, {{"STRENGTH", 1}}},
        {"AXE", "裂甲斧", 11, 1, 0, 0, {}},
        {"CHASE_RUSH", "破门冲锋", 5, 2, 0, 0, {}},
        {"CHASE_BRAND", "烬印追击", 8, 1, 0, 0, {{"VULNERABLE", 1}}}},
       {0, 1, 2}},
      {"VALLEY_HORN",
       "烬旗号角手",
       19,
       23,
       {},
       {{"SIGNAL", "吹响战号", 0, 1, 3, 0, {{"STRENGTH", 2}}},
        {"JAB", "短矛刺击", 5, 1, 0, 0, {}},
        {"DESPERATE", "绝境连刺", 3, 2, 0, 0, {}}},
       {0, 1}},
      // Glacier pass. Keep the winged enemies light and the gates well armoured.
      {"ICE_WOLF",
       "霜脊雪狼",
       26,
       30,
       {},
       {{"FANG", "霜牙撕咬", 7, 1, 0, 0, {}},
        {"CIRCLE", "绕后", 3, 1, 0, 0, {{"VULNERABLE", 1}}},
        {"LEAP", "跃袭", 8, 1, 0, 0, {}}},
       {0, 1, 2}},
      {"ICE_OWL",
       "冰翼枭",
       23,
       27,
       {},
       {{"SNOW_BLIND", "振翅扬雪", 0, 1, 2, 0, {{"WEAK", 1}}},
        {"TALONS", "冰爪", 4, 2, 0, 0, {}},
        {"DIVE", "俯冲", 7, 1, 0, 0, {}}},
       {0, 1, 2}},
      {"ICE_GOLEM",
       "裂冰魔像",
       42,
       46,
       {{"PLATING", 3}},
       {{"ICE_WALL", "结冰", 0, 1, 8, 0, {}},
        {"ICE_FIST", "冰锤", 12, 1, 0, 0, {}},
        {"ICE_SHARDS", "裂冰飞溅", 4, 2, 0, 0, {}}},
       {0, 1, 2}},
      {"ICE_LANCER",
       "雪岭枪卫",
       34,
       39,
       {},
       {{"BRACE", "架枪", 4, 1, 5, 0, {}},
        {"THRUST", "穿雪突刺", 10, 1, 0, 0, {}},
        {"HOOK", "钩挑", 6, 1, 0, 0, {{"FRAIL", 1}}}},
       {0, 1, 2}},
      {"ICE_WARDEN",
       "霜牙门兽",
       144,
       144,
       {},
       {{"WARDEN_CLAW", "冰爪横扫", 6, 2, 0, 0, {}},
        {"WARDEN_GUARD", "覆冰蓄势", 0, 1, 12, 0, {}},
        {"WARDEN_CHARGE", "撞门冲锋", 24, 1, 0, 0, {}},
        {"WARDEN_BITE", "裂甲撕咬", 10, 1, 0, 0, {{"VULNERABLE", 1}}},
        {"WARDEN_STUMBLE", "冰盾碎裂，冲锋落空", 0, 1, 0, 0, {}}},
       {0, 1, 2, 3}},
      // Forge depths. The beetle replates after the first hit, the smith
      // improves his hammer and the mechanical guard alternates its pistons.
      {"FORGE_IMP",
       "炉渣小鬼",
       29,
       34,
       {},
       {{"CINDER", "飞溅火星", 7, 1, 0, 0, {}},
        {"COAL", "吞炭", 0, 1, 0, 0, {{"STRENGTH", 1}}},
        {"HOT_CLAWS", "烫爪", 3, 2, 0, 0, {}}},
       {0, 1, 2}},
      {"FORGE_BEETLE",
       "赤铜甲虫",
       34,
       39,
       {{"SKITTISH", 3}},
       {{"PINCERS", "铜钳", 7, 1, 0, 0, {}},
        {"RAM", "滚烫冲撞", 10, 1, 0, 0, {}},
        {"SHELL", "缩壳", 0, 1, 6, 0, {}}},
       {0, 1, 2}},
      {"FORGE_SMITH",
       "熔铁锻工",
       45,
       50,
       {},
       {{"TEMPER", "回火", 0, 1, 6, 0, {{"STRENGTH", 1}}},
        {"MAUL", "落锤", 12, 1, 0, 0, {}},
        {"TONGS", "灼热铁钳", 6, 1, 0, 0, {{"WEAK", 1}}}},
       {0, 1, 2}},
      {"FORGE_SENTINEL",
       "熔炉重卫",
       52,
       58,
       {{"PLATING", 3}},
       {{"PISTONS", "活塞连击", 5, 2, 0, 0, {}},
        {"RELOAD", "蒸汽充压", 0, 1, 9, 0, {}},
        {"CRUSHER", "重压", 14, 1, 0, 0, {}}},
       {0, 1, 2}},
      {"FORGE_DRAGON",
       "烬冠火龙",
       216,
       216,
       {},
       {{"DRAGON_CLAW", "龙爪", 14, 1, 0, 0, {}},
        {"DRAGON_INHALE", "吸气蓄焰", 0, 1, 0, 0, {}},
        {"DRAGON_BREATH", "熔火吐息", 8, 3, 0, 0, {}},
        {"DRAGON_TAIL", "甩尾", 7, 2, 0, 0, {}},
        {"DRAGON_CHOKE", "吐息中断", 0, 1, 0, 0, {}}},
       {0, 1, 2, 3}}};
  return monsters;
}
const Monster* ValleySpecies(const string& id) {
  for (const auto& m : ValleyMonsters())
    if (m.id == id) return &m;
  return nullptr;
}
// The old fixed-event maps also identify the original mountain balance in saved replays.
// Restore the old rolls before generating HP, keeping the RNG and hit counts identical.
const Monster* FixedMountainSpecies(const string& id) {
  static const auto frozen = [] {
    std::map<string, Monster> models;
    auto restore = [&](const string& key, int low, int high,
                       std::initializer_list<std::pair<int, int>> stats) {
      auto& m = models.emplace(key, *ValleySpecies(key)).first->second;
      m.hp_min = low;
      m.hp_max = high;
      size_t i = 0;
      for (const auto& [damage, block] : stats) {
        m.moves.at(i).damage = damage;
        m.moves.at(i++).block = block;
      }
    };
    restore("ICE_WOLF", 19, 23, {{5, 0}, {2, 0}, {6, 0}});
    restore("ICE_OWL", 17, 21, {{0, 2}, {3, 0}, {5, 0}});
    restore("ICE_GOLEM", 30, 34, {{0, 6}, {9, 0}, {3, 0}});
    restore("ICE_LANCER", 23, 27, {{3, 4}, {8, 0}, {4, 0}});
    restore("ICE_WARDEN", 88, 88, {{4, 0}, {0, 6}, {17, 0}, {8, 0}, {0, 0}});
    restore("FORGE_IMP", 17, 21, {{5, 0}, {0, 0}, {2, 0}});
    restore("FORGE_BEETLE", 21, 24, {{4, 0}, {7, 0}, {0, 4}});
    restore("FORGE_SMITH", 26, 30, {{0, 4}, {8, 0}, {4, 0}});
    restore("FORGE_SENTINEL", 32, 36, {{3, 0}, {0, 7}, {10, 0}});
    restore("FORGE_DRAGON", 108, 108, {{9, 0}, {0, 0}, {6, 0}, {5, 0}, {0, 0}});
    return models;
  }();
  auto it = frozen.find(id);
  return it == frozen.end() ? nullptr : &it->second;
}
const vector<Encounter>& ValleyEncounters() {
  static const vector<Encounter> fights{
      {"ash_raider", "烬鳞劫掠者", Region::Grove, Rank::Weak, {{"VALLEY_RAIDER"}}},
      {"field_patrol", "掠夺巡逻兵", Region::Grove, Rank::Weak, {{"VALLEY_PATROL"}}},
      {"bog_spider", "腐沼毒蛛", Region::Grove, Rank::Normal, {{"VALLEY_SPIDER"}}},
      {"bridge_raiders",
       "桥头劫掠兵",
       Region::Grove,
       Rank::Normal,
       {{"VALLEY_RAIDER"}, {"VALLEY_PATROL"}}},
      {"gate_guard",
       "正门重装守卫",
       Region::Grove,
       Rank::Elite,
       {{"VALLEY_GUARD"}, {"VALLEY_PATROL"}}},
      {"orchard_spider", "果园潜伏毒蛛", Region::Grove, Rank::Weak, {{"VALLEY_SPIDER"}}},
      {"east_patrol",
       "东墙巡逻队",
       Region::Grove,
       Rank::Normal,
       {{"VALLEY_PATROL"}, {"VALLEY_PATROL"}}},
      {"poison_throwers",
       "毒瓶投掷手编队",
       Region::Grove,
       Rank::Normal,
       {{"VALLEY_THROWER"}, {"VALLEY_THROWER"}}},
      {"shield_wardens",
       "持盾铁卫小队",
       Region::Grove,
       Rank::Elite,
       {{"VALLEY_GUARD"}, {"VALLEY_GUARD"}}},
      {"vanguard", "督军亲卫前哨", Region::Grove, Rank::Normal, {{"VALLEY_GUARD"}}},
      {"town_raiders",
       "镇内掠夺者",
       Region::Grove,
       Rank::Normal,
       {{"VALLEY_RAIDER"}, {"VALLEY_THROWER"}}},
      {"ash_ambush",
       "烬鳞伏兵",
       Region::Grove,
       Rank::Normal,
       {{"VALLEY_RAIDER"}, {"VALLEY_PATROL"}}},
      {"barlok", "灰烬督军·巴洛克", Region::Grove, Rank::Boss, {{"VALLEY_BARLOK"}}},
      {"ice_wolf", "霜脊雪狼", Region::Grove, Rank::Weak, {{"ICE_WOLF"}}},
      {"ice_owl", "冰翼枭", Region::Grove, Rank::Weak, {{"ICE_OWL"}}},
      {"ice_golem", "裂冰魔像", Region::Grove, Rank::Normal, {{"ICE_GOLEM"}}},
      {"ice_lancer", "雪岭枪卫", Region::Grove, Rank::Normal, {{"ICE_LANCER"}}},
      {"ice_hunters", "冰桥伏击", Region::Grove, Rank::Normal, {{"ICE_WOLF"}, {"ICE_OWL"}}},
      {"ice_pack", "雪狼夹击", Region::Grove, Rank::Normal, {{"ICE_WOLF"}, {"ICE_WOLF"}}},
      {"ice_nest", "悬索上的枭群", Region::Grove, Rank::Normal, {{"ICE_OWL"}, {"ICE_OWL"}}},
      {"ice_patrol", "雪狼巡哨", Region::Grove, Rank::Elite, {{"ICE_LANCER"}, {"ICE_WOLF"}}},
      {"ice_dam", "冰坝封锁", Region::Grove, Rank::Elite, {{"ICE_GOLEM"}, {"ICE_OWL"}}},
      {"ice_watch", "关楼哨兵", Region::Grove, Rank::Elite, {{"ICE_OWL"}, {"ICE_LANCER"}}},
      {"ice_wall", "城墙猎手", Region::Grove, Rank::Elite, {{"ICE_GOLEM"}, {"ICE_WOLF"}}},
      {"ice_keep", "主堡铁卫", Region::Grove, Rank::Elite, {{"ICE_GOLEM"}, {"ICE_LANCER"}}},
      {"ice_spears", "雪岭枪阵", Region::Grove, Rank::Elite, {{"ICE_LANCER"}, {"ICE_LANCER"}}},
      {"ice_warden", "熔炉大门守卫", Region::Grove, Rank::Boss, {{"ICE_WARDEN"}}},
      {"forge_imp", "炉渣小鬼", Region::Grove, Rank::Weak, {{"FORGE_IMP"}}},
      {"forge_beetle", "赤铜甲虫", Region::Grove, Rank::Weak, {{"FORGE_BEETLE"}}},
      {"forge_smith", "熔铁锻工", Region::Grove, Rank::Normal, {{"FORGE_SMITH"}}},
      {"forge_sentinel", "熔炉重卫", Region::Grove, Rank::Normal, {{"FORGE_SENTINEL"}}},
      {"forge_sparks", "火星追逐战", Region::Grove, Rank::Normal, {{"FORGE_IMP"}, {"FORGE_IMP"}}},
      {"forge_crane", "铁水伏击", Region::Grove, Rank::Normal, {{"FORGE_IMP"}, {"FORGE_BEETLE"}}},
      {"forge_swarm",
       "铜甲虫群",
       Region::Grove,
       Rank::Normal,
       {{"FORGE_BEETLE"}, {"FORGE_BEETLE"}}},
      {"forge_assembly",
       "巨械护甲组",
       Region::Grove,
       Rank::Elite,
       {{"FORGE_SENTINEL"}, {"FORGE_BEETLE"}}},
      {"forge_apprentice",
       "炉边师徒",
       Region::Grove,
       Rank::Elite,
       {{"FORGE_SMITH"}, {"FORGE_IMP"}}},
      {"forge_west", "西关火哨", Region::Grove, Rank::Elite, {{"FORGE_SENTINEL"}, {"FORGE_IMP"}}},
      {"forge_east", "东关铜甲队", Region::Grove, Rank::Elite, {{"FORGE_SMITH"}, {"FORGE_BEETLE"}}},
      {"forge_casters", "铸炮双锤", Region::Grove, Rank::Elite, {{"FORGE_SMITH"}, {"FORGE_SMITH"}}},
      {"forge_furnace",
       "炉堡卫队",
       Region::Grove,
       Rank::Elite,
       {{"FORGE_SENTINEL"}, {"FORGE_SMITH"}}},
      {"forge_runic",
       "秘纹充能组",
       Region::Grove,
       Rank::Elite,
       {{"FORGE_BEETLE"}, {"FORGE_SENTINEL"}}},
      {"forge_guard",
       "炽核双卫",
       Region::Grove,
       Rank::Elite,
       {{"FORGE_SENTINEL"}, {"FORGE_SENTINEL"}}},
      {"forge_dragon", "烬冠火龙", Region::Grove, Rank::Boss, {{"FORGE_DRAGON"}}}};
  return fights;
}
const Encounter& ValleyEncounter(const string& key) {
  for (const auto& e : ValleyEncounters())
    if (e.id == key) return e;
  for (const auto& e : TownEncounters())
    if (e.id == key) return e;
  throw std::invalid_argument("Unknown valley encounter " + key);
}
#include "chapter/mountain_events.inc"
const Event& ValleyEvent(const string& key) {
  const auto& mountain = MountainEvents();
  auto mountain_event = mountain.find(key);
  if (mountain_event != mountain.end()) return mountain_event->second;
  const auto& town = TownEvents();
  auto town_event = town.find(key);
  if (town_event != town.end()) return town_event->second;
  using E = Effect;
  static const std::map<string, Event> events{
      {"lost_crate",
       {Region::Grove,
        "遗落的补给箱",
        "码头的起重绳垂在水面。箱盖下还有干燥的物资。",
        {{"取走钱袋", "获得 24 金", {{E::Gold, 24}}},
         {"取走药剂", "获得格挡药水", {{E::Potion, int(Potion::Block)}}}}}},
      {"hidden_miller",
       {Region::Grove,
        "躲藏的磨坊主",
        "磨坊主从草车下探出头，把他的藏粮分给你。",
        {{"带上口粮", "回复 8 生命", {{E::Hp, 8}}},
         {"听他传授战技", "从三张牌中选一张", {{E::Draft}}}}}},
      {"dusty_shrine",
       {Region::Grove,
        "蒙尘的古老神龛",
        "石龛刻着一只张开的手，掌心凝着暗红色的光。",
        {{"献血祈愿", "失去 7 生命，获得一件遗物", {{E::Hp, -7}, {E::Relic}}}}}},
      {"untended_orchard",
       {Region::Grove,
        "无人看管的果园",
        "墙下还有一筐完好的苹果。",
        {{"摘取苹果", "回复 6 生命", {{E::Hp, 6}}}, {"收集补给", "获得 15 金", {{E::Gold, 15}}}}}},
      {"refuge",
       {Region::Grove,
        "避难民居",
        "瀑布的水声掩住了脚步。居民邀请你在火炉旁坐一会。",
        {{"包扎休整", "回复 12 生命", {{E::Hp, 12}}},
         {"研习战技", "从三张牌中选一张", {{E::Draft}}}}}},
      {"salvage_market",
       {Region::Grove,
        "劫余集市",
        "幸存商贩把珍藏摆回摊上，等候进城的冒险者。",
        {{"挑选战技", "从三张牌中选一张", {{E::Draft}}},
         {"交换遗物", "支付 35 金，获得一件遗物", {{E::Gold, -35}, {E::Relic}}}}}},
      {"warm_anvil",
       {Region::Grove,
        "余温铁砧",
        "铁砧尚热。铁匠愿替你做最后一件活计。",
        {{"锻造", "选择一张牌升级", {{E::Upgrade}}}, {"熔解", "选择一张牌移除", {{E::Remove}}}}}},
      {"silent_bell",
       {Region::Grove, "断钟下的布包", "钟绳被割断了。守钟人把应急物资藏在钟架下面。",
        {{"带走绷带", "回复 8 生命", {{E::Hp, 8}}}, {"翻看巡防手记", "从三张牌中选一张", {{E::Draft}}}}}},
      {"meltwater_cache",
       {Region::Grove,
        "雪融水窖", "瀑口的石堆旁放着空水囊，岩缝里还压着过路人的补给。",
        {{"装满水囊", "回复 6 生命", {{E::Hp, 6}}}, {"拾取路费", "获得 18 金", {{E::Gold, 18}}}}}}};
  return events.at(key);
}
void LaunchValleyBattle(Run& r, const exploration::BattleLaunchContext& ctx) {
  r.encounter = &ValleyEncounter(ctx.encounter_id);
  r.actual = ctx.kind == exploration::NodeKind::kBoss    ? Room::Boss
             : ctx.kind == exploration::NodeKind::kElite ? Room::Elite
                                                         : Room::Battle;
  r.used_encounters.push_back(r.encounter->id);
  const auto map = r.exploration ? r.exploration->shared_config() : nullptr;
  const bool fixed = map && (map == exploration::FixedCanyonChapterMap() ||
                             map == exploration::FixedForgeChapterMap());
  r.fight = BeginFight(r.player, *r.encounter, r.rng.Next(), fixed);
  r.fight.vulnerable += ctx.global.player_vulnerable;
  for (auto& foe : r.fight.foes) {
    foe.block += ctx.boss.initial_block;
    foe.strength += ctx.global.enemy_strength + ctx.boss.strength;
    foe.chase_mode = ctx.chase_mode;
  }
  r.player.hp = r.fight.hp;
  r.player.flower_turns = r.fight.flower_turns;
  r.screen = r.fight.outcome == Outcome::Lost ? Screen::Lost : Screen::Fight;
  if (r.screen == Screen::Lost) r.exploration->ResolveBattle(false);
}
Run StartValley(std::uint64_t seed, int ascension,
               std::shared_ptr<const exploration::ChapterMapConfig> map, exploration::TravelMode mode) {
  if (mode == exploration::TravelMode::kCampaign && map == exploration::TownV5ChapterMap())
    return StartTownOnMap(seed, ascension, std::move(map));
  Run r = Start(seed, Region::Grove, ascension);
  r.exploration.emplace(map ? std::move(map) : CampaignMap(), seed,
                        std::vector<exploration::NodeRuntimePlan>{}, mode);
  r.boss = r.exploration->scenic_roam()
               ? nullptr
               : &ValleyEncounter(r.exploration->config().nodes[r.exploration->config().boss].content);
  r.screen = Screen::Map;
  const auto& config = r.exploration->config();
  r.last = (r.exploration->scenic_roam() ? "巡景 · " : "抵达") + config.nodes[config.start].name;
  return r;
}
}  // namespace act
