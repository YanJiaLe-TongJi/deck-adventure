#include "chapter/advisor.h"

#include <cmath>
#include <limits>

namespace act {
namespace {
// Score only visible resources and telegraphed intents. Each candidate itself
// is a normal action on a copy of the very same fight used by the client.
double Value(const Fight& f) {
  if (f.outcome == Outcome::Lost) return -1e6;
  if (f.outcome == Outcome::Won) return 1e6 + f.hp * 5;
  int incoming = f.constrict, alive = 0, max_hp = 0;
  double value = 0;
  const bool kin = f.foes.front().model->id == "KIN_PRIEST";
  for (const auto& e : f.foes) {
    if (!e.Alive()) continue;
    ++alive;
    max_hp = std::max(max_hp, e.hp);
    const double target_value = kin && &e != &f.foes.front() ? 0.47 : 1.0;
    value -= target_value * (e.hp + 0.35 * e.block + 8);
    value -= e.slippery * 1.5;
    value += target_value * (std::min(3, e.vulnerable) * 2.4 + std::min(2, e.weak) * 2.0);
    incoming += Threat(f, e);
    if (Threat(f, e) > 0) value += f.thorns * 0.8;
  }
  const int loss = std::max(0, incoming - f.block);
  if (loss >= f.hp) value -= 700;
  double hp_weight = f.hp < 24 ? 3.2 : 2.15;
  value += f.hp * hp_weight;  // Loss is scored below against the same opening health.
  // Continuous HP utility around the low-health boundary.
  if (f.hp >= 24) value += 24 * (3.2 - 2.15);
  value -= loss * (max_hp <= 16 && alive == 1 ? 1.25 : hp_weight);
  value += (f.strength * 3.5 + f.demon * 7.5) * std::min(4.0, 0.6 + max_hp / 33.0);
  if (f.sand > 0) value -= f.sand == 1 ? 250 : f.sand == 2 ? 60 : 0;
  value += f.hand.size() * 0.09 + f.energy * 0.04;
  // 毒层是延迟伤害：每回合结算「当前层数」的伤害，然后层数衰减 1，
  // 所以 n 层的总伤害是 n + (n-1) + ... + 1 = n(n+1)/2，不是 n。
  // 之前按每层 0.85 估，4 层只值 3.4 分（真实 10 分），求解器自然把淬毒当空过。
  // 护盾会吃掉一部分，所以打完折 0.9；同时不能超过敌人剩余血量（溢出伤害无意义）。
  double poison_damage = 0;
  for (const auto& e : f.foes) {
    if (!e.Alive()) continue;
    const int n = e.poison;
    const double total = 0.9 * n * (n + 1) / 2.0;
    const double capped = std::min(total, double(e.hp + e.block));
    poison_damage += capped;
    // 瘟疫让毒死的敌人把层数传给同伴，残局里价值更高。
    if (f.pandemic > 0) poison_damage += 0.4 * capped;
  }
  value += poison_damage * (max_hp <= 16 && alive == 1 ? 1.25 : 1.0);
  // 自身毒层同样是三角和，穿透护盾、每回合固定掉血；不死瘴能抵掉一部分。
  {
    const int n = std::min(f.poison, 20);
    value -= 0.9 * n * (n + 1) / 2.0 * (f.undying > 0 ? 0.55 : 1.0);
  }
  // 持续型能力按「还剩几回合能吃到」估，粗略折算成固定分。
  value += f.venom * 6.0 + f.symbiosis * 5.0 + f.undying * 7.0 + f.pandemic * 9.0;
  value += std::min(f.poison_attackers, 6) * 1.2;
  return value;
}
struct Candidate {
  Fight f;
  Action first;
  double score;
};
int CardValue(Card c) {
  switch (c) {
    case Card::Impervious:
      return 91;
    case Card::FiendFire:
      return 79;
    case Card::Offering:
      return 88;
    case Card::Strategy:
    case Card::Scrawl:
      return 82;
    case Card::Inflame:
      return 91;
    case Card::DemonForm:
      return 85;
    case Card::Pommel:
      return 83;
    case Card::Shrug:
      return 84;
    case Card::IronWave:
      return 81;
    case Card::Barrier:
      return 87;
    case Card::Whirlwind:
      return 86;
    case Card::Anger:
      return 79;
    case Card::Twin:
      return 79;
    case Card::Thunderclap:
      return 77;
    case Card::Uppercut:
      return 75;
    case Card::Bludgeon:
      return 78;
    case Card::Breakthrough:
      return 74;
    case Card::BloodWall:
      return 68;
    case Card::Trance:
      return 80;
    case Card::Bloodletting:
      return 59;
    case Card::Bash:
      return 72;
    case Card::Strike:
      return 34;
    case Card::Defend:
      return 38;
    // 瘴医牌池。估值口径和铁甲牌对齐（34~91），按「这张牌自己造成多少分」折算：
    // 毒卡的价值来自毒层三角和（n(n+1)/2），1 费 4 层 = 10 分伤害，对标打击 6 伤。
    case Card::Quench:
      return 62;  // 淬毒：1 费 4 层
    case Card::VenomBlade:
      return 70;  // 毒刃：5 伤 + 2 层
    case Card::Miasma:
      return 66;  // 瘴气：1 费全体 2 层
    case Card::Corrode:
      return 69;  // 腐蚀：3 层，已中毒再 +2
    case Card::Distill:
      return 54;  // 蒸馏：3 层换 5 格挡
    case Card::MiasmicWard:
      return 72;  // 毒雾护体：1 费 8 格挡 + 攻击者 2 层
    case Card::Catalyze:
      return 79;  // 催化：毒层翻倍
    case Card::Detonate:
      return 77;  // 引爆：一次结算 3 回合
    case Card::VenomSpray:
      return 74;  // 毒液喷溅：全体 6 伤 + 3 层
    case Card::Plague:
      return 71;  // 瘴疠：全体 2 层 + 每敌格挡
    case Card::ToxicBlood:
      return 56;  // 毒血：自毒 2 抽 2
    case Card::Symbiosis:
      return 73;  // 共生：失 4 血换永久加成
    case Card::Pandemic:
      return 86;  // 瘟疫：毒死传染
    case Card::VenomMastery:
      return 84;  // 万毒归宗：所有施毒 +1
    case Card::UndyingMiasma:
      return 82;  // 不死瘴：回合末随机施毒
    case Card::PoisonBoil:
      return -20;  // 毒疮是诅咒，拿到就是负资产
    default:
      return -10;
  }
}
int Copies(const Player& p, Card c) {
  return static_cast<int>(
      std::count_if(p.deck.begin(), p.deck.end(), [c](Copy d) { return d.kind == c; }));
}
int DraftValue(const Player& p, Card c) {
  int n = Copies(p, c);
  int penalty = c == Card::DemonForm || c == Card::Inflame ? 32 : 14;
  return CardValue(c) - n * penalty;
}
double RoomValue(const Run& r, Room room, int strategy) {
  const double health = double(r.player.hp) / r.player.max_hp;
  switch (room) {
    case Room::Treasure:
      return 10;
    case Room::Shop:
      return r.player.gold >= 95 ? 8 : 1;
    case Room::Rest:
      return health < 0.76 ? 12 : 6;
    case Room::Elite:
      return health > 0.78 && strategy % 3 == 1 ? 11 : 1;
    case Room::Unknown:
      return strategy % 3 == 2 ? 5 : 8;
    case Room::Battle:
      return r.battles < 3 ? 7 : 4;
    default:
      return 0;
  }
}
double RouteValue(const Run& r, int row, int col, int depth, int strategy) {
  if (row >= Rows(r.region)) return 0;
  const auto& node = r.map[row][col];
  double future = 0;
  if (depth > 0)
    for (int x : node.next)
      future = std::max(future, RouteValue(r, row + 1, x, depth - 1, strategy));
  return RoomValue(r, node.room, strategy) + 0.56 * future;
}
}  // namespace

Action Suggest(const Fight& f) {
  const Action end{Action::End};
  Action best = end;
  double top = Value(f);
  vector<Candidate> layer{{f, end, top}};
  for (int depth = 0; depth < 7 && !layer.empty(); ++depth) {
    vector<Candidate> next;
    for (const auto& n : layer) {
      if (n.f.outcome != Outcome::Active) continue;
      vector<int> seen;
      for (int i = 0; i < int(n.f.hand.size()); ++i) {
        const auto card = n.f.hand[i];
        int id = int(card.kind) * 2 + card.plus;
        if (std::find(seen.begin(), seen.end(), id) != seen.end()) continue;
        seen.push_back(id);
        const bool targeted = Def(card.kind).aim == Aim::Enemy;
        for (int j = 0; j < (targeted ? int(n.f.foes.size()) : 1); ++j) {
          Action a{Action::Play, i, targeted ? j : -1};
          if (!Legal(n.f, a)) continue;
          Fight copy = n.f;
          Apply(copy, a);
          const double score = Value(copy);
          Action first = depth == 0 ? a : n.first;
          if (score > top + 0.00001) {
            top = score;
            best = first;
          }
          if (copy.outcome == Outcome::Active) next.push_back({std::move(copy), first, score});
        }
      }
    }
    // Stable ties preserve hand/target order in both the client and replay CLI.
    std::stable_sort(next.begin(), next.end(),
                     [](const auto& a, const auto& b) { return a.score > b.score; });
    if (next.size() > 10) next.resize(10);
    layer = std::move(next);
  }
  return best;
}
bool Execute(Run& r, Input in, vector<int>* enemy_damage) {
  switch (in.type) {
    case Input::Route:
      return Travel(r, in.index);
    case Input::Option:
      return Choose(r, in.index);
    case Input::Cast:
      return CombatAction(r, {Action::Play, in.index, in.target}, enemy_damage);
    case Input::Drink:
      return CombatAction(r, {Action::Drink, in.index, in.target}, enemy_damage);
    case Input::EndTurn:
      return CombatAction(r, {Action::End}, enemy_damage);
  }
  return false;
}
Input Recommend(const Run& r, int strategy) {
  if (r.screen == Screen::Fight) {
    const auto& f = r.fight;
    int incoming = 0, target = -1;
    for (int i = 0; i < int(f.foes.size()); ++i)
      if (f.foes[i].Alive()) {
        incoming += Threat(f, f.foes[i]);
        if (!f.foes[i].bursting && (target < 0 || f.foes[i].hp < f.foes[target].hp)) target = i;
      }
    for (int i = 0; i < int(f.potions.size()); ++i) {
      auto p = f.potions[i];
      bool boss = r.encounter->rank == Rank::Boss;
      if (p == Potion::Strength && (boss || r.encounter->rank == Rank::Elite))
        return {Input::Drink, i};
      if (p == Potion::Block && incoming - f.block >= 12 && f.energy <= 1) return {Input::Drink, i};
      if (p == Potion::Fire && target >= 0 && (boss || (incoming >= 10 && f.foes[target].hp <= 20)))
        return {Input::Drink, i, target};
      if (p == Potion::Explosive && (boss || (incoming >= 14 && f.foes.size() >= 2)))
        return {Input::Drink, i};
      if (p == Potion::Energy && f.energy == 0 && f.hand.size() > 1 && incoming >= 8)
        return {Input::Drink, i};
      if (p == Potion::Swift && f.energy > 0 && f.hand.size() <= 1 && !f.draw_locked)
        return {Input::Drink, i};
    }
    auto a = Suggest(r.fight);
    return {a.kind == Action::Play ? Input::Cast : Input::EndTurn, a.index, a.target};
  }
  if (r.screen == Screen::Map) {
    int pick = 0;
    double best = -1;
    for (int x : Reachable(r)) {
      double s = RouteValue(r, r.row + 1, x, 4, strategy) + (strategy % 2 ? x : 6 - x) * 0.01;
      if (strategy >= 4) {
        // Explore alternate legal branches when the first route falls short.
        Random mix{r.seed ^ (std::uint64_t(strategy) << 40) ^ (std::uint64_t(Floor(r)) << 24) ^
                   std::uint64_t(x)};
        s += mix.Below(24);
      }
      if (s > best) {
        best = s;
        pick = x;
      }
    }
    return {Input::Route, pick};
  }
  auto list = Choices(r);
  int pick = 0;
  double best = -1e9;
  for (int i = 0; i < int(list.size()); ++i) {
    if (!Enabled(r, i)) continue;
    const auto& c = list[i];
    double score = 0;
    if (r.screen == Screen::Neow) score = i == (strategy % 4 == 3 ? 0 : 1) ? 10 : 0;
    if (r.screen == Screen::SelectCard) {
      auto card = r.player.deck[i];
      score = CardValue(card.kind);
      if (r.selection != Effect::Upgrade) score = -score;
    }
    if (r.screen == Screen::Rest)
      score = i == 0 ? (r.player.hp < r.player.max_hp * 0.74 ? 100 : -1) : 50;
    if (r.screen == Screen::Reward || r.screen == Screen::Shop) {
      if (i < int(r.offer.size()))
        score = DraftValue(r.player, r.offer[i]) - (r.screen == Screen::Shop ? 25 : 0);
      else if (r.screen == Screen::Reward)
        score = r.player.deck.size() > 16 ? 71 : 51;
      else if (i >= 7 && i <= 9)
        score = 58;
      else if (i == 13)
        score = r.player.gold > 125 ? 52 : 24;
      else
        score = 45;
    }
    if (r.screen == Screen::Treasure) score = i == 0 ? 1 : 0;
    if (r.screen == Screen::Event) {
      for (auto change : c.changes) switch (change.type) {
          case Effect::Hp:
            score += (change.n < 0 ? 2 : 1) * std::min(change.n, r.player.max_hp - r.player.hp);
            break;
          case Effect::MaxHp:
            score += change.n * 2;
            break;
          case Effect::HealFull:
            score += r.player.max_hp - r.player.hp;
            break;
          case Effect::Gold:
            score += change.n * 0.12;
            break;
          case Effect::Relic:
            score += 25;
            break;
          case Effect::Card:
            score += (CardValue(Card(change.n % 100)) - 55) * 0.35;
            break;
          case Effect::Upgrade:
          case Effect::RandomUpgrade:
            score += 12;
            break;
          case Effect::Remove:
          case Effect::Transform:
            score += 11;
            break;
          case Effect::Potion:
            score += 12;
            break;
          case Effect::SellPotion:
            score -= 7;
            break;
          case Effect::Battle:
            score -= 10;
            break;
        }
    }
    if (score > best) {
      best = score;
      pick = i;
    }
  }
  return {Input::Option, pick};
}
}  // namespace act
