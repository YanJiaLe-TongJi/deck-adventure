#include "core/battle.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace deck {
namespace {

using Events = std::vector<std::string>;
constexpr int kStrikeDamage = 4;
constexpr int kGuardBlock = 4;
constexpr int kPoisonStacks = 3;

// PCG XSH-RR 64/32, fixed stream 54. Unsigned wraparound is intentional.
std::uint32_t NextRandom(State& state) {
  const std::uint64_t old = state.rng_state;
  state.rng_state = old * UINT64_C(6364136223846793005) + UINT64_C(109);
  const auto bits = static_cast<std::uint32_t>(((old >> 18) ^ old) >> 27);
  const auto rotation = static_cast<std::uint32_t>(old >> 59);
  return (bits >> rotation) | (bits << ((32u - rotation) & 31u));
}

std::uint32_t Uniform(State& state, std::uint32_t bound) {
  assert(bound > 0);
  const std::uint32_t threshold = (0u - bound) % bound;
  std::uint32_t value;
  do {
    value = NextRandom(state);
  } while (value < threshold);
  return value % bound;
}

void Shuffle(State& state) {
  for (std::size_t count = state.draw.size(); count > 1; --count) {
    const auto pick = Uniform(state, static_cast<std::uint32_t>(count));
    std::swap(state.draw[count - 1], state.draw[pick]);
  }
}

void DrawHand(State& state, Events& events) {
  for (int i = 0; i < kCardsPerTurn; ++i) {
    if (state.draw.empty()) {
      if (state.discard.empty()) break;
      state.draw.swap(state.discard);
      Shuffle(state);
      events.emplace_back("弃牌堆洗入抽牌堆");
    }
    state.hand.push_back(state.draw.back());
    state.draw.pop_back();
  }
}

void Hit(int damage, int& block, int& hp, const char* name, Events& events) {
  const int absorbed = std::min(damage, block);
  const int lost = std::min(damage - absorbed, hp);
  block -= absorbed;
  hp -= lost;
  events.push_back(std::string(name) + "抵挡 " + std::to_string(absorbed) +
                   "，失去 " + std::to_string(lost) + " 生命");
}

void SetIntent(State& state, Events& events) {
  const Intent next = state.enemy_poison > 0 ? Intent::kGuard : Intent::kAttack;
  const int amount = next == Intent::kGuard ? 4 : 5;
  if (next != state.intent || amount != state.intent_value) {
    events.emplace_back(next == Intent::kGuard ? "敌人意图变为防御 4" :
                                                  "敌人意图变为攻击 5");
  }
  state.intent = next;
  state.intent_value = amount;
}

void Strike(State& state, Events& events) {
  Hit(kStrikeDamage, state.enemy_block, state.enemy_hp, "敌人", events);
}

void Guard(State& state, Events& events) {
  state.player_block += kGuardBlock;
  events.emplace_back("获得 4 护盾");
}

void Venom(State& state, Events& events) {
  state.enemy_poison += kPoisonStacks;
  events.push_back("敌人中毒增至 " + std::to_string(state.enemy_poison) + " 层");
}

struct CardRule {
  const char* name;
  const char* text;
  int cost;
  int target;
  void (*resolve)(State&, Events&);
};

const CardRule& Rule(CardKind kind) {
  static constexpr std::array<CardRule, 3> kCards = {{
      {"打击", "造成 4 点伤害", 1, kEnemyId, Strike},
      {"防御", "获得 4 点护盾", 1, kPlayerId, Guard},
      {"施毒", "施加 3 层中毒", 1, kEnemyId, Venom},
  }};
  return kCards.at(static_cast<std::size_t>(kind));
}

void OnCardPlayed(State& state, CardKind card, Events& events) {
  // Equipment order is the stable tie-break for this one hook.
  for (RelicKind relic : state.relics) {
    if (relic == RelicKind::kVial && card == CardKind::kVenom) {
      ++state.player_block;
      events.emplace_back("试剂瓶触发，获得 1 护盾");
    }
  }
}

const char* Validate(const State& state, const Action& action) {
  if (state.phase == Phase::kWon || state.phase == Phase::kLost)
    return "战斗已经结束";
  if (action.actor != kPlayerId) return "无权操作此角色";
  if (action.kind == Action::Kind::kAdvanceEnemy) {
    if (state.phase != Phase::kEnemyPreview) return "当前没有待执行的敌人意图";
  } else if (state.phase != Phase::kPlayer) {
    return "当前不是玩家行动阶段";
  }
  if (action.kind != Action::Kind::kPlay) {
    if (action.kind != Action::Kind::kAdvanceEnemy &&
        action.kind != Action::Kind::kEndTurn)
      return "未知动作";
    if (action.card_id != 0 || action.target != 0) return "此动作不接收卡牌或目标";
    return nullptr;
  }
  const auto card = std::find_if(state.hand.begin(), state.hand.end(),
      [&](const Card& item) { return item.id == action.card_id; });
  if (card == state.hand.end()) return "卡牌不在当前角色的手牌中";
  const CardRule& rule = Rule(card->kind);
  if (action.target != rule.target) return "目标不合法";
  if (state.energy < rule.cost) return "能量不足";
  return nullptr;
}

void Play(State& state, int id, Events& events) {
  const auto it = std::find_if(state.hand.begin(), state.hand.end(),
                               [&](const Card& card) { return card.id == id; });
  const Card card = *it;
  const CardRule& rule = Rule(card.kind);
  state.hand.erase(it);
  state.energy -= rule.cost;
  events.push_back(std::string("打出") + rule.name + " #" + std::to_string(id));
  rule.resolve(state, events);
  state.discard.push_back(card);
  if (state.enemy_hp == 0) {
    state.phase = Phase::kWon;
    events.emplace_back("战斗胜利");
  } else {
    OnCardPlayed(state, card.kind, events);
    SetIntent(state, events);
  }
}

void EndTurn(State& state, Events& events) {
  events.emplace_back("玩家结束回合");
  state.discard.insert(state.discard.end(), state.hand.begin(), state.hand.end());
  state.hand.clear();
  // The first start preserves any shield granted at battle start.
  if (state.turn > 1 && state.enemy_block > 0) {
    state.enemy_block = 0;
    events.emplace_back("敌方回合开始，敌人护盾清除");
  }
  if (state.enemy_poison > 0) {
    const int lost = std::min(state.enemy_poison, state.enemy_hp);
    state.enemy_hp -= lost;
    --state.enemy_poison;
    events.push_back("毒发失去 " + std::to_string(lost) + " 生命，剩余 " +
                     std::to_string(state.enemy_poison) + " 层中毒");
  }
  if (state.enemy_hp == 0) {
    state.phase = Phase::kWon;
    events.emplace_back("战斗胜利");
    return;
  }
  SetIntent(state, events);
  state.phase = Phase::kEnemyPreview;
}

void AdvanceEnemy(State& state, Events& events) {
  if (state.intent == Intent::kAttack) {
    Hit(state.intent_value, state.player_block, state.player_hp, "玩家", events);
  } else {
    state.enemy_block += state.intent_value;
    events.push_back("敌人获得 " + std::to_string(state.intent_value) + " 护盾");
  }
  if (state.player_hp == 0) {
    state.phase = Phase::kLost;
    events.emplace_back("战斗失败");
    return;
  }
  ++state.turn;
  state.player_block = 0;
  state.energy = state.max_energy;
  DrawHand(state, events);
  SetIntent(state, events);
  state.phase = Phase::kPlayer;
  events.push_back("第 " + std::to_string(state.turn) + " 回合开始");
}

}  // namespace

State NewBattle(std::uint64_t seed) {
  State state;
  state.seed = seed;
  NextRandom(state);
  state.rng_state += seed;
  NextRandom(state);
  state.draw = {{1, CardKind::kStrike}, {2, CardKind::kStrike},
                {3, CardKind::kGuard},  {4, CardKind::kVenom},
                {5, CardKind::kGuard},  {6, CardKind::kVenom}};
  Shuffle(state);
  Events ignored;
  DrawHand(state, ignored);
  return state;
}

std::vector<Action> LegalActions(const State& state) {
  std::vector<Action> actions;
  auto add = [&](Action action) {
    if (!Validate(state, action)) actions.push_back(action);
  };
  for (const Card& card : state.hand) {
    add({Action::Kind::kPlay, card.id, Rule(card.kind).target});
  }
  add({Action::Kind::kEndTurn});
  add({Action::Kind::kAdvanceEnemy});
  return actions;
}

StepResult Apply(State& state, Action action) {
  if (const char* error = Validate(state, action)) return {false, error, {}};
  StepResult result{true, {}, {}};
  switch (action.kind) {
    case Action::Kind::kPlay: Play(state, action.card_id, result.events); break;
    case Action::Kind::kEndTurn: EndTurn(state, result.events); break;
    case Action::Kind::kAdvanceEnemy: AdvanceEnemy(state, result.events); break;
  }
  return result;
}

std::string CanonicalStateKey(const State& state) {
  // v1: fixed-width little-endian fields. Container lengths delimit each pile.
  std::string key;
  auto append = [&](std::uint64_t value) {
    unsigned char bytes[8];
    for (auto& byte : bytes) {
      byte = static_cast<unsigned char>(value & 0xffu);
      value >>= 8;
    }
    key.append(reinterpret_cast<const char*>(bytes), sizeof(bytes));
  };
  append(1);
  append(state.seed);
  append(state.rng_state);
  for (int value : {state.turn, state.player_hp, state.player_max_hp,
                    state.player_block, state.enemy_hp, state.enemy_max_hp,
                    state.enemy_block, state.enemy_poison, state.energy,
                    state.max_energy, static_cast<int>(state.intent),
                    state.intent_value, static_cast<int>(state.phase)}) {
    append(static_cast<std::uint64_t>(value));
  }
  for (const auto* pile : {&state.hand, &state.draw, &state.discard}) {
    append(pile->size());
    for (const Card& card : *pile) {
      append(card.id);
      append(static_cast<std::uint64_t>(card.kind));
    }
  }
  append(state.relics.size());
  for (RelicKind relic : state.relics) append(static_cast<std::uint64_t>(relic));
  return key;
}

std::string Fingerprint(const State& state) {
  std::uint64_t hash = UINT64_C(14695981039346656037);
  for (unsigned char byte : CanonicalStateKey(state)) {
    hash ^= byte;
    hash *= UINT64_C(1099511628211);
  }
  constexpr char kHex[] = "0123456789abcdef";
  std::string result(16, '0');
  for (std::size_t i = result.size(); i > 0; --i) {
    result[i - 1] = kHex[hash & 15u];
    hash >>= 4;
  }
  return result;
}

int CardCost(CardKind kind) { return Rule(kind).cost; }
int CardTarget(CardKind kind) { return Rule(kind).target; }
const char* CardName(CardKind kind) { return Rule(kind).name; }
const char* CardText(CardKind kind) { return Rule(kind).text; }

}  // namespace deck

