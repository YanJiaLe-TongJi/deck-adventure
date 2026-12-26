#pragma once

#include <chrono>
#include <functional>

#include "chapter/model.h"

namespace market::combat_ui {
enum class Pile { Closed, Draw, Discard };
struct PileSnapshot {
  explicit PileSnapshot(std::uint64_t seed = static_cast<std::uint64_t>(
                            std::chrono::steady_clock::now().time_since_epoch().count()))
      : presentation_{seed} {}
  static constexpr int kPage = 10;
  Pile kind = Pile::Closed;
  int page = 0;
  std::vector<act::Copy> cards;
  bool Open() const { return kind != Pile::Closed; }
  void Close() {
    kind = Pile::Closed;
    cards.clear();
    page = 0;
  }
  void Show(const act::Fight& f, Pile which) {
    Close();
    kind = which;
    if (which == Pile::Discard) cards = f.discard;  // push_back order, including generated cards.
    if (which == Pile::Draw) {
      cards = f.draw;
      presentation_.Shuffle(cards);
    }
  }
  int Pages() const { return std::max(1, (static_cast<int>(cards.size()) + kPage - 1) / kPage); }
  void Step(int direction) { page = std::clamp(page + direction, 0, Pages() - 1); }

 private:
  // Opening the inspector never advances the combat, campaign or replay RNG.
  act::Random presentation_;
};

enum class Recipient { Self, Enemy, AllEnemies, Ally };
struct PotionTarget {
  Recipient kind = Recipient::Self;
  int id = -1;
  std::string label;
};
struct PotionUse {
  int slot = -1;
  act::Potion potion = act::Potion::Count;
  int turn = 0;
  PotionTarget target;
};

// The party supplies stable player IDs and only currently eligible teammates.
// It owns the multiplayer transaction (including inventory) on confirmation.
// Failure or a disconnected teammate must never turn into a self-use.
struct PotionParty {
  struct Ally {
    int id;
    std::string name;
  };
  std::function<std::vector<Ally>(act::Potion)> eligible;
  std::function<bool(act::Run&, const PotionUse&)> use_on_ally;
};

class PotionPrompt {
 public:
  bool Open() const { return slot_ >= 0; }
  void Close() {
    slot_ = -1;
    targets_.clear();
    current_ = 0;
  }
  int Slot() const { return slot_; }
  int Count() const { return static_cast<int>(targets_.size()); }
  act::Potion Kind() const { return type_; }
  const PotionTarget& Target() const { return targets_.at(current_); }
  void Show(const act::Fight& f, int slot, int preferred, const PotionParty& party) {
    Close();
    if (slot < 0 || slot >= int(f.potions.size()) || f.outcome != act::Outcome::Active) return;
    type_ = f.potions[slot];
    turn_ = f.turn;
    if (type_ == act::Potion::Fire) {
      for (int i = 0; i < int(f.foes.size()); ++i) {
        if (!act::Legal(f, {act::Action::Drink, slot, i})) continue;
        targets_.push_back({Recipient::Enemy, i, f.foes[i].model->name});
        if (i == preferred) current_ = Count() - 1;
      }
    } else if (type_ == act::Potion::Explosive) {
      targets_.push_back({Recipient::AllEnemies, -1, "全体敌人"});
    } else if (type_ != act::Potion::Count) {
      targets_.push_back({Recipient::Self, -1, "自己"});
      if (party.eligible && party.use_on_ally) {
        for (const auto& ally : party.eligible(type_))
          targets_.push_back({Recipient::Ally, ally.id, ally.name});
      }
    }
    if (!targets_.empty()) slot_ = slot;
  }
  void Step(int delta) {
    if (Open()) current_ = (current_ + delta + Count()) % Count();
  }
  bool Select(Recipient side, int id) {
    for (int i = 0; i < Count(); ++i)
      if (targets_[i].kind == side && targets_[i].id == id) {
        current_ = i;
        return true;
      }
    return false;
  }
  // Consume the prompt before dispatch so two clicks cannot spend two bottles.
  std::optional<PotionUse> Confirm(const act::Fight& f, const PotionParty& party) {
    if (!Open()) return std::nullopt;
    const PotionUse use{slot_, type_, turn_, Target()};
    Close();
    if (f.turn != use.turn || use.slot >= int(f.potions.size()) ||
        f.potions[use.slot] != use.potion ||
        !act::Legal(f, {act::Action::Drink, use.slot,
                        use.target.kind == Recipient::Enemy ? use.target.id : -1}))
      return std::nullopt;
    if (use.target.kind == Recipient::Ally) {
      if (!party.eligible || !party.use_on_ally) return std::nullopt;
      const auto valid = party.eligible(use.potion);
      if (std::none_of(valid.begin(), valid.end(),
                       [&](const auto& peer) { return peer.id == use.target.id; }))
        return std::nullopt;
    }
    return use;
  }

 private:
  int slot_ = -1, current_ = 0, turn_ = 0;
  act::Potion type_ = act::Potion::Count;
  std::vector<PotionTarget> targets_;
};
}  // namespace market::combat_ui
