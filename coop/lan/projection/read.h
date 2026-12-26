#pragma once

#include <stdexcept>
#include <string>
#include <utility>

#include "chapter/valley.h"
#include "coop/lan/projection/fields.h"
#include "json/document.h"

namespace lan::projection {
using Value = rapidjson::Value;

inline void Require(bool valid) {
  if (!valid) throw std::invalid_argument("Malformed native game view");
}

inline const Value& At(const Value& object, const char* name) {
  Require(object.IsObject() && object.HasMember(name));
  return object[name];
}

inline const Value& List(const Value& object, const char* name, unsigned limit) {
  const auto& values = At(object, name);
  Require(values.IsArray() && values.Size() <= limit);
  return values;
}

inline int Number(const Value& object, const char* name, int lo = 0, int hi = 1000000) {
  const auto& value = At(object, name);
  Require(value.IsInt() && value.GetInt() >= lo && value.GetInt() <= hi);
  return value.GetInt();
}

inline bool Flag(const Value& object, const char* name) {
  const auto& value = At(object, name);
  Require(value.IsBool());
  return value.GetBool();
}

inline std::string Text(const Value& object, const char* name, unsigned limit = 2048) {
  const auto& value = At(object, name);
  Require(value.IsString() && value.GetStringLength() <= limit);
  std::string result(value.GetString(), value.GetStringLength());
  Require(result.find('\0') == std::string::npos);
  return result;
}

template <class E>
E Kind(const Value& item) {
  return static_cast<E>(Number(item, "kind", 0, static_cast<int>(E::Count) - 1));
}

template <class E>
void FinalItems(const Value& values, std::vector<E>& out) {
  for (unsigned i = 0; i < values.Size(); ++i) {
    const auto& item = values[i];
    Require(item.IsInt() && item.GetInt() >= 0 && item.GetInt() < static_cast<int>(E::Count));
    out.push_back(static_cast<E>(item.GetInt()));
  }
}

struct ReadFields {
  const Value& object;
  void operator()(const char* key, int& n, int lo = 0, int hi = 1000000) const {
    n = Number(object, key, lo, hi);
  }
  void operator()(const char* key, bool& b) const { b = Flag(object, key); }
};

inline void Cards(const Value& game, const char* name, unsigned limit, std::vector<act::Copy>& out) {
  const auto& list = List(game, name, limit);
  out.reserve(list.Size());
  for (unsigned i = 0; i < list.Size(); ++i) {
    const auto& item = list[i];
    Number(item, "id", i, i);
    act::Copy card{Kind<act::Card>(item), Flag(item, "upgraded")};
    CardFields(card, ReadFields{item});
    out.push_back(card);
  }
}

inline void Fight(const Value& game, const Value& view, act::Run& run, bool battle) {
  auto& f = run.fight;
  const auto& fields = At(view, "fight");
  FightFields(f, ReadFields{fields});
  Require(f.hp <= f.max_hp);
  f.ascension = run.player.ascension;
  f.last = Text(fields, "last");
  f.outcome = static_cast<act::Outcome>(Number(fields, "outcome", 0, int(act::Outcome::Lost)));
  if (battle) {
    f.relics = run.player.relics;
    f.potions = run.player.potions;
  } else {
    FinalItems(List(fields, "potions", run.player.PotionSlots()), f.potions);
    FinalItems(List(fields, "relics", 128), f.relics);
  }
  const auto& foes = List(fields, "foes", 10);
  const auto& enemies = List(game, "enemies", 10);
  Require(foes.Size() > 0 && (!battle || foes.Size() == enemies.Size()));
  for (unsigned i = 0; i < foes.Size(); ++i) {
    const auto& item = foes[i];
    act::Enemy e;
    EnemyFields(e, ReadFields{item});
    Require(e.hp <= e.max_hp);
    // Resolve IDs against the local immutable catalogs, never remote model data.
    e.model = &act::Species(Text(item, "key", 128), f.ascension);
    Require(!e.model->moves.empty() && !e.model->cycle.empty());
    if (battle) {
      Number(enemies[i], "id", i, i);
      Require(Text(enemies[i], "key", 128) == e.model->id);
      Number(enemies[i], "hp", e.hp, e.hp);
    }
    f.foes.push_back(e);
  }
  const auto& piles = battle ? game : fields;
  Cards(piles, "hand", 10, f.hand);
  Cards(piles, "draw", 512, f.draw);  // Display order only, never the draw order.
  Cards(piles, "discard", 512, f.discard);
}

inline void Decode(const Value& game, act::Run& run) {
  const auto& view = At(game, "native");
  Number(view, "version", kVersion, kVersion);
  Number(game, "chapter", 1, 3);
  const auto phase = Text(game, "phase", 16);
  const bool battle = phase == "battle";
  Require(battle || phase == "choice");
  Require(Text(game, "screen", 48) == (battle ? "战斗" : "战利品"));
  run.screen = battle ? act::Screen::Fight : act::Screen::Reward;
  run.actual = static_cast<act::Room>(Number(view, "actual", 0, int(act::Room::Boss)));
  run.region = static_cast<act::Region>(Number(view, "region", 0, int(act::Region::Glory)));
  run.last = Text(game, "last");

  const auto& players = List(game, "players", 4);
  Require(players.Size() >= 2);
  const int seat = Number(game, "seat", 0, int(players.Size()) - 1);
  const auto& me = players[static_cast<unsigned>(seat)];
  Number(me, "id", seat, seat);
  auto& player = run.player;
  player.ascension = Number(view, "ascension", 0, act::kMaxAscension);
  player.max_hp = Number(me, "max_hp", 1);
  player.hp = Number(me, "hp", 0, player.max_hp);
  player.gold = Number(me, "gold");
  player.flower_turns = Number(view, "flower_turns");
  player.last_acquired = Number(view, "last_acquired");
  Cards(game, "deck", 512, player.deck);
  player.relics.clear();
  const auto& relics = List(game, "relics", 128);
  for (unsigned i = 0; i < relics.Size(); ++i)
    player.relics.push_back(Kind<act::Relic>(relics[i]));
  const auto& potions = List(game, "potions", player.PotionSlots());
  for (unsigned i = 0; i < potions.Size(); ++i)
    player.potions.push_back(Kind<act::Potion>(potions[i]));

  const auto encounter = Text(view, "encounter", 128);
  if (!encounter.empty()) {
    run.encounter = &act::ValleyEncounter(encounter);
    Fight(game, view, run, battle);
  } else {
    Require(!battle);
    static const act::Encounter draft{"event_draft", "事件选牌", act::Region::Grove, act::Rank::Normal, {}};
    run.encounter = &draft;
  }
  if (battle) {
    Require(player.hp == run.fight.hp);
    Number(me, "handCount", int(run.fight.hand.size()), int(run.fight.hand.size()));
    return;
  }
  const auto& loot = At(game, "loot");
  run.loot.gold = Number(loot, "gold");
  run.loot.healed = Number(loot, "healed");
  run.loot.relic = static_cast<act::Relic>(Number(view, "relic", 0, int(act::Relic::Count)));
  run.loot.potion = static_cast<act::Potion>(Number(view, "potion", 0, int(act::Potion::Count)));
  const auto& offers = List(view, "offer", static_cast<unsigned>(run.upgrades.size()));
  Require(offers.Size() > 0 && List(game, "choices", 4).Size() == offers.Size() + 1);
  for (unsigned i = 0; i < offers.Size(); ++i) {
    run.offer.push_back(Kind<act::Card>(offers[i]));
    run.upgrades[i] = Flag(offers[i], "upgraded");
  }
}
}  // namespace lan::projection

namespace lan {
// Display only. AP, team targeting and the graph come directly from game.
// Keep the last valid frame on malformed data or a transition out of battle.
inline bool ReadRun(const rapidjson::Value& game, act::Run& run) {
  try {
    act::Run next;
    projection::Decode(game, next);
    run = std::move(next);
    return true;
  } catch (const std::logic_error&) {
    return false;
  }
}
}  // namespace lan
