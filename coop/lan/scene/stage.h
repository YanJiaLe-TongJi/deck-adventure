#pragma once

#include "coop/lan/projection/read.h"
#include "scene/battle2d/arena.h"

namespace lan {
class Stage {
 public:
  Stage(cocos2d::Scene* scene, const std::filesystem::path& checks) : arena_(scene, checks) {}
  void VolumeKey() { arena_.VolumeKey(); }
  void SetClock(double t) { arena_.SetClock(t); }
  void Action(act::Card kind, int seat, const act::Fight& next, const rapidjson::Value& game) {
    const auto& list = projection::List(game, "players", 4);
    projection::Require(seat >= 0 && seat < int(list.Size()));
    arena_.Action(kind, hand_[seat], energy_[seat], next, seat,
                  projection::Number(list[seat], "block"));
  }
  void Draw(const act::Run& run, const rapidjson::Value& game, market::BattleStage& battle,
            float dt) {
    const int chapter = projection::Number(game, "chapter", 1, 3);
    const int node = projection::Number(game, "current", 0, chapter == 3 ? 25 : 24);
    const auto& players = projection::List(game, "players", 4);
    const int count = int(players.Size());
    projection::Require(count >= 2);
    const int local = projection::Number(game, "seat", 0, count - 1);
    std::array<int, 4> hp{}, guard{};
    for (unsigned i = 0; i < players.Size(); ++i) {
      hp[i] = projection::Number(players[i], "hp");
      guard[i] = projection::Number(players[i], "block");
      hand_[i] = projection::Number(players[i], "handCount");
      energy_[i] = projection::Number(players[i], "energy");
    }
    const auto& foes = projection::List(game, "enemies", 32);
    std::vector<duel::Intent> intents;
    for (unsigned i = 0; i < foes.Size(); ++i)
      intents.push_back({projection::Number(foes[i], "target", -1, count - 1),
                         projection::Number(foes[i], "attack", -1)});
    if (run.fight.tangled) --energy_[local];
    arena_.Draw(run, chapter, node, battle, dt, count, local, hp, intents, guard);
  }

 private:
  std::array<int, 4> hand_{}, energy_{};
  duel::Arena arena_;
};
}  // namespace lan
