// Emit UTF-8 JSON lines for the offline field guide. Each entry owns the following fields and
// links.
#include <iostream>
#include <map>
#include <set>

#include "chapter/valley.h"
#include "core/battle.h"

namespace {
using namespace act;
using std::to_string;
void Row(std::initializer_list<string> parts) {
  std::cout << '[';
  bool first = true;
  for (const auto& part : parts) {
    if (!first) std::cout << ',';
    first = false;
    std::cout << '"';
    for (char c : part) switch (c) {
        case '"':
        case '\\':
          std::cout << '\\' << c;
          break;
        case '\n':
          std::cout << "\\n";
          break;
        case '\r':
          std::cout << "\\r";
          break;
        case '\t':
          std::cout << "\\t";
          break;
        default:
          std::cout << c;
      }
    std::cout << '"';
  }
  std::cout << "]\n";
}
void Entry(string group, string id, string name, string tag, string summary) {
  Row({"entry", group, id, name, tag, summary});
}
void Field(string label, string detail) { Row({"field", label, detail}); }
void Link(string id) { Row({"link", id}); }
string CardId(Card c) { return "card-" + string(Def(c).name); }
string RelicId(Relic r) { return "relic-" + string(Name(r)); }
string PotionId(Potion p) { return "potion-" + string(Name(p)); }
string Join(const vector<string>& parts, const string& sep) {
  string out;
  for (auto& p : parts) {
    if (!out.empty()) out += sep;
    out += p;
  }
  return out;
}
void Items() {
  auto pool = RewardPool();
  for (int i = 0; i < int(Card::Count); ++i) {
    Card c = Card(i);
    auto& def = Def(c);
    Entry("cards", CardId(c), def.name, Name(Grade(c)), def.base);
    Field("费用", def.cost == 99 ? "无法主动打出"
                  : def.cost < 0 ? "X · 消耗当前全部能量"
                                 : to_string(def.cost));
    Field("作用目标", def.aim == Aim::All     ? "全部敌人"
                      : def.aim == Aim::Enemy ? "一名敌人"
                                              : "无需选择敌方目标");
    if (c == Card::AscendersBane) Field("获取", "进阶 5 起加入铁甲战士的初始牌组。");
    if (Upgradeable({c})) Field("升级效果", def.upgraded);
    if (std::find(pool.begin(), pool.end(), c) != pool.end())
      Field("获取", "铁甲职业奖励池；亦可在符合类型的商店货位中出现。");
    else if (c == Card::Finesse || c == Card::Flash || c == Card::Strategy || c == Card::Scrawl)
      Field("获取", "商店无色牌货位");
  }
  for (int i = 0; i < int(Relic::Count); ++i) {
    Relic r = Relic(i);
    string origin = r == Relic::Blood                              ? "初始遗物"
                    : r == Relic::Membership || r == Relic::Waffle ? "商店专属"
                    : r >= Relic::FakeAnchor                       ? "事件遗物"
                                                                   : "常规遗物";
    Entry("relics", RelicId(r), Name(r), origin, Description(r));
    if (origin == "常规遗物") Field("获取", "精英战、宝箱、商店和提供随机遗物的赠礼或事件。");
  }
  for (int i = 0; i < int(Potion::Count); ++i) {
    Potion p = Potion(i);
    Entry("potions", PotionId(p), Name(p), "战斗消耗品", Description(p));
    Field("使用", p == Potion::Fire ? "选择一名有效的敌方目标后饮用。" : "在战斗中直接饮用。");
    Field("获取", "战斗掉落、商店与部分事件。药水栏共有 " + to_string(kPotionSlots) +
                      " 格，进阶 4 起为两格。");
  }
}
string Powers(const vector<Power>& powers) {
  static const std::map<string, string> names{{"STRENGTH", "力量"},
                                              {"WEAK", "虚弱"},
                                              {"VULNERABLE", "易伤"},
                                              {"FRAIL", "脆弱"},
                                              {"INTANGIBLE", "无实体"},
                                              {"ARTIFACT", "人工制品"},
                                              {"THORNS", "反伤"},
                                              {"ASLEEP", "沉睡"},
                                              {"SLIPPERY", "滑溜"},
                                              {"RITUAL", "仪式"},
                                              {"VIGOR", "活力"},
                                              {"CONSTRICT", "缠绕伤害"},
                                              {"CHAINS_OF_BINDING", "魂缚"},
                                              {"CRAB_RAGE", "蟹怒"},
                                              {"SLOW", "迟缓"},
                                              {"SMOGGY", "烟雾"},
                                              {"PLATING", "护甲"}};
  vector<string> list;
  for (auto& p : powers) {
    auto it = names.find(p.id);
    list.push_back((it == names.end() ? p.id : it->second) + " " + to_string(p.amount));
  }
  return Join(list, "、");
}
const char* CampaignArea(const string& id) {
  if (id.rfind("ice_", 0) == 0) return "雪岭冰关";
  if (id.rfind("forge_", 0) == 0) return "矮人熔炉";
  return "河谷镇";
}
void Enemies() {
  auto monsters = Bestiary();
  monsters.insert(monsters.end(), ValleyMonsters().begin(), ValleyMonsters().end());
  auto encounters = Encounters();
  const auto legacy_count = encounters.size();
  encounters.insert(encounters.end(), ValleyEncounters().begin(), ValleyEncounters().end());
  encounters.insert(encounters.end(), TownEncounters().begin(), TownEncounters().end());
  for (auto& m : monsters) {
    std::set<string> regions;
    bool boss = false, elite = false;
    for (size_t i = 0; i < encounters.size(); ++i) {
      const auto& e = encounters[i];
      for (auto& slot : e.formation)
        if (std::find(slot.begin(), slot.end(), m.id) != slot.end()) {
          regions.insert(i < legacy_count ? Name(e.region) : CampaignArea(e.id));
          boss |= e.rank == Rank::Boss;
          elite |= e.rank == Rank::Elite;
        }
    }
    string tag = boss ? "首领战" : elite ? "精英战" : regions.empty() ? "特殊出场" : "普通战";
    string hp =
        to_string(m.hp_min) + (m.hp_min == m.hp_max ? "" : "–" + to_string(m.hp_max)) + " 生命";
    Entry(
        "enemies", "enemy-" + m.id, m.name, tag,
        hp + " · " +
            (regions.empty() ? "事件或战斗内出现" : Join({regions.begin(), regions.end()}, "、")));
    Field("档案标识", m.id);
    if (m.id == "THE_INSATIABLE") Link(CardId(Card::Escape));
    if (m.id == "KNOWLEDGE_DEMON") Link(CardId(Card::Disintegrate));
    if (m.id == "TEST_SUBJECT") Link(CardId(Card::Wound));
    if (m.id == "PHROG_PARASITE") Link("enemy-WRIGGLER");
    if (m.id == "GREMLIN_MERC") {
      Link("enemy-SNEAKY_GREMLIN");
      Link("enemy-FAT_GREMLIN");
    }
    if (*MonsterTip(m.id)) Field("战斗提示", MonsterTip(m.id));
    if (m.id == "VALLEY_BARLOK") Field("追击战", "破门冲锋 → 集结 → 烬印追击 → 裂甲斧。");
    if (m.id == "VALLEY_GUARD") Field("动态意图", "半血及以下，列盾回合改为负伤反击。");
    if (m.id == "VALLEY_HORN") Field("动态意图", "半血及以下改为绝境连刺。");
    if (!m.innate.empty()) Field("模型初始标记", Powers(m.innate));
    if (m.id == "BIG_DUMMY") Field("训练生命", "事件选择覆盖模型生命，三档分别为 75、150、300。");
    for (auto& move : m.moves) {
      vector<string> effects;
      if (move.damage)
        effects.push_back("基础伤害 " + to_string(move.damage) + " × " + to_string(move.hits));
      if (move.block) effects.push_back("格挡 " + to_string(move.block));
      if (move.heal) effects.push_back("回复 " + to_string(move.heal));
      if (!move.powers.empty()) effects.push_back("模型标记 " + Powers(move.powers));
      Field(move.name, effects.empty() ? "特殊行动，数值依战斗状态结算。" : Join(effects, "；"));
    }
    vector<string> cycle;
    for (int i : m.cycle) cycle.push_back(m.moves.at(i).name);
    Field("基础行动表", Join(cycle, " → ") + "。专属阶段、受击、睡眠或复活可覆盖基础顺序。");
  }
  for (size_t j = 0; j < encounters.size(); ++j) {
    const auto& e = encounters[j];
    const char* ranks[]{"初期普通战", "普通战", "精英战", "首领战"};
    Entry("encounters", "enc-" + e.id, e.name, ranks[int(e.rank)],
          string(j < legacy_count ? Name(e.region) : CampaignArea(e.id)) + " · " +
              to_string(e.formation.size()) + " 个出场位置");
    int i = 0;
    for (auto& slot : e.formation) {
      vector<string> names;
      for (auto& id : slot) {
        names.push_back(Species(id).name);
        Link("enemy-" + id);
      }
      Field("位置 " + to_string(++i), Join(names, " 或 "));
    }
    Field("档案标识", e.id);
  }
}
void EventPages(const Event& e) {
  Run r;
  r.event = &e;
  r.screen = Screen::Event;
  std::set<int> visited;
  vector<std::pair<int, string>> pages{{0, ""}};
  for (size_t i = 0; i < pages.size(); ++i) {
    auto [page, prefix] = pages[i];
    if (!visited.insert(page).second) continue;
    r.event_page = page;
    for (auto& choice : Choices(r)) {
      Field(prefix + choice.title, choice.detail);
      for (auto change : choice.changes) switch (change.type) {
          case Effect::Card:
            Link(CardId(Card(change.n % 100)));
            break;
          case Effect::Fuse:
            Link(CardId(Card(change.n)));
            Link(CardId(change.n == 0 ? Card::UltimateStrike : Card::UltimateDefend));
            break;
          case Effect::SpecificRelic:
            Link(RelicId(Relic(change.n)));
            break;
          case Effect::Potion:
            Link(PotionId(Potion(change.n)));
            break;
          case Effect::Train:
            Link("enemy-BIG_DUMMY");
            break;
          case Effect::Deeper:
            pages.push_back({change.n, prefix + choice.title + " / "});
            break;
          default:
            break;
        }
    }
  }
}
void World() {
  auto r = Start(42, Region::Grove);
  Entry("people", "ironclad", "铁甲战士", "可玩角色",
        "携带燃烧之血，从密林或暗港出发，经巢穴进入荣耀。");
  Field("开局", to_string(r.player.hp) + " 生命 · " + to_string(r.player.gold) + " 金 · " +
                    to_string(r.player.deck.size()) + " 张牌");
  std::map<Card, int> counts;
  for (auto c : r.player.deck) ++counts[c.kind];
  for (auto [c, n] : counts) {
    Field("初始牌组", Name({c}) + " × " + to_string(n));
    Link(CardId(c));
  }
  for (auto item : r.player.relics) Link(RelicId(item));
  for (int stage = 1; stage <= 3; ++stage)
    for (int i = 0; i < (stage == 1 ? 1 : 3); ++i) {
      auto name = AncientName(stage, i);
      r.stage = stage;
      Entry("people", "ancient-" + string(name), name, "古神",
            "第 " + to_string(stage) + " 章入口赠礼，三项任选一项。");
      for (auto& c : Choices(r)) {
        Field(c.title,
              c.changes.front().type == Effect::Relic ? "从本局可用遗物池抽取一件。" : c.detail);
        for (auto v : c.changes)
          if (v.type == Effect::Card) Link(CardId(Card(v.n)));
      }
    }
  for (auto& e : Events()) {
    Entry("events", "event-" + e.name, e.name, e.shared ? "各章共享" : Name(e.region), e.story);
    vector<string> requirements;
    if (e.requires_entry.stage > 1)
      requirements.push_back("第 " + to_string(e.requires_entry.stage) + " 章起");
    if (e.requires_entry.hp)
      requirements.push_back("至少 " + to_string(e.requires_entry.hp) + " 生命");
    if (e.requires_entry.gold)
      requirements.push_back("至少 " + to_string(e.requires_entry.gold) + " 金");
    if (!requirements.empty()) Field("出现条件", Join(requirements, "，"));
    EventPages(e);
  }
  for (const auto& [key, event] : TownEvents()) {
    Entry("events", "river-event-" + key, event.name, "河谷镇", event.story);
    EventPages(event);
  }
  for (const auto& [key, event] : MountainEvents()) {
    Entry("events", "mountain-event-" + key, event.name, CampaignArea(key), event.story);
    EventPages(event);
  }
}
void Training() {
  auto s = deck::NewBattle();
  Entry("training", "training-traveler", "旅人", "训练角色",
        to_string(s.player_hp) + " 生命 · 每回合 " + to_string(s.max_energy) + " 能量");
  Field("起手", "每回合抽 " + to_string(deck::kCardsPerTurn) + " 张。");
  Link("training-vial");
  Entry("training", "training-guard", "守卫", "训练敌人",
        to_string(s.enemy_hp) + " 生命。身上有中毒时准备防御 4，否则准备攻击 5。");
  Field("毒发", "结束玩家回合后先毒发，再确认守卫行动。");
  Entry("training", "training-vial", "试剂瓶", "训练遗物", "施毒后，旅人获得 1 护盾。");
  for (auto k : {deck::CardKind::kStrike, deck::CardKind::kGuard, deck::CardKind::kVenom}) {
    string name = deck::CardName(k);
    Entry("training", "training-card-" + name, name, "训练卡牌", deck::CardText(k));
    Field("费用", to_string(deck::CardCost(k)));
    Field("目标", deck::CardTarget(k) == deck::kEnemyId ? "守卫" : "旅人");
    Link("training-traveler");
  }
}
}  // namespace
int main() {
  Items();
  Enemies();
  World();
  Training();
  return std::cout ? 0 : 1;
}
