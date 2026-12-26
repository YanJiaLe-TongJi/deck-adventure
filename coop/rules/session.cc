#include "coop/rules/session.h"

#include <algorithm>
#include <array>
#include <stdexcept>

#include "chapter/combat_flow.h"
#include "chapter/valley.h"
#include "scene/chapter1/Source/runtime/chapter_journey.h"

namespace coop {
namespace {
using Screen = act::Screen;
using MapPhase = exploration::Phase;

act::Run Opening(int count, std::uint64_t seed, int chapter) {
  if (count < 2 || count > 4) throw std::invalid_argument("A party needs two to four players");
  const auto profile = market::Profile(static_cast<market::ChapterKind>(chapter));
  return act::StartValley(seed, 0, profile.Map());
}

bool Reject(std::string& error, const char* why) {
  error = why;
  return false;
}
}  // namespace

Session::Session(int count, std::uint64_t seed, int chapter)
    : Session(count, chapter, Opening(count, seed, chapter)) {}

Session::Session(int count, int chapter, const act::Run& opening)
    : chapter_(chapter), players_(count, Seat{opening}), map_(*opening.exploration) {
  // The topology is generated only once. Private shuffles, drops and drafts
  // need different streams even for identical starter decks.
  auto salts = opening.rng;
  for (int i = 1; i < count; ++i) players_[i].run.rng.state = salts.Next();
}

bool Session::Apply(int seat, const Command& cmd, std::string& error) {
  error.clear();
  if (!Valid(seat)) return Reject(error, "无效的队员席位");
  switch (phase_) {
    case Phase::Map:
      if (cmd.type == "move") return Move(seat, cmd.index, error);
      if (cmd.type == "interact") return Interact(cmd.index, error);
      return Reject(error, "请先选择下一站或与当前地点互动");
    case Phase::Choice:
      if (cmd.type != "choice") return Reject(error, "请等待全队处理完当前选项");
      return Choose(seat, cmd.index, error);
    case Phase::Fight:
      return Battle(seat, cmd, error);
    default:
      return Reject(error, "本次冒险已经结束");
  }
}

void Session::MirrorMap() {
  // The server consumes transitions synchronously. Never retain the client's
  // animation queue across rooms or across turns.
  map_.TakeEvents();
  for (auto& p : players_) p.run.exploration = map_;
}

bool Session::Move(int seat, int node, std::string& error) {
  const auto legal = map_.GetLegalMoves();
  if (std::find(legal.begin(), legal.end(), node) == legal.end())
    return Reject(error, "道路不可通行或守军尚未清除");
  if (vote(seat) == node) return Reject(error, "已投票给这个地点");
  players_[seat].vote = node;
  if (std::any_of(players_.begin(), players_.end(), [](const Seat& p) { return p.vote < 0; }))
    return true;

  // All ballots are present. Seat order breaks ties, independent of which
  // connection supplied the last packet. StepMove charges the shared AP once.
  int dest = -1, most = 0;
  for (const auto& voter : players_) {
    const auto n = std::count_if(players_.begin(), players_.end(),
                                 [&](const Seat& p) { return p.vote == voter.vote; });
    if (n > most) {
      dest = voter.vote;
      most = static_cast<int>(n);
    }
  }
  if (!map_.StepMove(dest)) throw std::logic_error("A legal vote failed to move the party");
  Arrive(true);
  return true;
}

std::vector<std::pair<int, std::string>> Session::interactions() const {
  if (phase_ != Phase::Map || map_.plans().empty()) return {};
  const auto& plan = map_.plans()[map_.current()];
  if (plan.Guarded()) return {{-1, "挑战守军 · " + act::ValleyEncounter(plan.encounter).name}};
  std::vector<std::pair<int, std::string>> result;
  for (int i = 0; i < static_cast<int>(plan.features.size()); ++i)
    if (!plan.features[i].consumed)
      result.emplace_back(i, act::ValleyEvent(plan.features[i].content).name);
  return result;
}

bool Session::Interact(int slot, std::string& error) {
  if (!(slot == -1 ? map_.StartGuard() : map_.StartFeature(slot)))
    return Reject(error, "该地点已处理或当前无法互动");
  Arrive(false);
  return true;
}

void Session::Arrive(bool moved) {
  MirrorMap();
  const int here = map_.current();
  const auto& node = map_.config().nodes[here];
  for (auto& p : players_) {
    p.vote = -1;
    p.ready = false;
    p.ended = false;
    auto& r = p.run;
    if (moved) {
      ++r.row;
      r.col = here;
      r.path.push_back(here);
    }
    r.loot = {};
    r.event = nullptr;
    r.encounter = nullptr;
    r.last = "抵达" + node.name;
  }
  if (map_.phase() == MapPhase::kBattle) {
    BeginFight();
  } else if (map_.phase() == MapPhase::kEvent) {
    const auto& key = map_.active_feature() < 0
                          ? map_.EventContent(here)
                          : map_.plans()[here].features[map_.active_feature()].content;
    const auto& event = act::ValleyEvent(key);
    phase_ = Phase::Choice;
    for (auto& p : players_) {
      auto& r = p.run;
      r.actual = act::Room::Unknown;
      r.event = &event;
      r.used_events.push_back(event.name);
      r.event_page = 0;
      r.screen = Screen::Event;
    }
  }
}

bool Session::Choose(int seat, int index, std::string& error) {
  auto& p = players_[seat];
  if (p.ready) return Reject(error, "你已确认本次选项");
  if (!act::Enabled(p.run, index)) return Reject(error, "选项已失效或条件不足");
  const auto chosen = act::Choices(p.run)[index];
  // Each player resolves their private effects (possibly a second card
  // selection). No one player's temporary map may advance the whole party.
  auto next = p.run;
  const bool final_reward = chapter_ == 3 && map_.phase() == MapPhase::kWon;
  if (final_reward) next.actual = act::Room::Unknown;  // No fourth chapter to generate.
  if (!act::Choose(next, index)) return Reject(error, "无法完成选择");
  if (final_reward) next.actual = act::Room::Boss;
  if (next.screen == Screen::Fight || next.screen == Screen::Lost)
    return Reject(error, "个人选择不能单独开始战斗");
  p.run = std::move(next);
  p.ready = p.run.screen == Screen::Map || p.run.screen == Screen::Neow;
  // A shared effect is credited once per seat that actually chose it, not
  // once per mirrored Run, and not overwritten by the last player's choice.
  for (const auto& change : chosen.changes) {
    if (change.type == act::Effect::ActionPoints) map_.AddActionPoints(change.n);
    if (change.type == act::Effect::Scout) map_.ScoutRadius(map_.current(), change.n);
  }
  if (std::all_of(players_.begin(), players_.end(), [](const Seat& x) { return x.ready; })) {
    if (map_.phase() == MapPhase::kEvent) map_.ResolveEvent();
    if (map_.phase() == MapPhase::kWon) {
      SwitchChapter();
    } else {
      phase_ = Phase::Map;
      for (auto& x : players_) x.ready = false;
    }
  }
  MirrorMap();
  return true;
}

void Session::SwitchChapter() {
  if (chapter_ == 3) {
    phase_ = Phase::Won;
    for (auto& p : players_) {
      p.run.screen = Screen::Won;
      p.run.last = "全队已完成三章冒险";
    }
    return;
  }
  ++chapter_;
  const auto profile = market::Profile(static_cast<market::ChapterKind>(chapter_));
  for (auto& p : players_) {
    p.run = market::EnterChapter(profile, p.run);
    p.ready = false;
  }
  map_ = *players_.front().run.exploration;
  phase_ = Phase::Map;
}

void Session::BeginFight() {
  phase_ = Phase::Fight;
  turn_ = 1;
  const auto& context = *map_.battle();
  for (auto& p : players_) {
    act::LaunchValleyBattle(p.run, context);
    // Opening damage can knock out one seat; only the team can lose the room.
    p.run.screen = Screen::Fight;
    p.run.exploration = map_;
  }
  // Seat zero provides one encounter roll. All other seats retain their
  // private draw order, energy, status effects, opening relics and inventory.
  auto& shared = players_.front().run.fight;
  for (auto& e : shared.foes) {
    e.hp = e.max_hp = act::PartyEnemyMaxHp(e.max_hp, count());
    e.strength += count() - 1;
    for (int i = 1; i < count(); ++i)
      if (run(i).player.Has(act::Relic::Marble)) {
        if (e.artifact > 0)
          --e.artifact;
        else
          ++e.vulnerable;
      }
  }
  PublishFoes(shared);
  CheckBattle();
}

// The server processes one action at a time. The acting seat mutates its
// current projection via act::Apply, then publishes *only* the shared foes.
void Session::PublishFoes(const act::Fight& source) {
  for (auto& p : players_)
    if (&p.run.fight != &source) p.run.fight.foes = source.foes;
}

int Session::enemy_target(int enemy) const {
  if (phase_ != Phase::Fight || enemy < 0 ||
      enemy >= static_cast<int>(run(0).fight.foes.size()) || !run(0).fight.foes[enemy].Alive())
    return -1;
  for (int j = 0; j < count(); ++j) {
    const int seat = ((turn_ - 1) % count() + enemy + j) % count();
    if (!down(seat)) return seat;
  }
  return -1;
}

bool Session::can_give(int seat, int index, int ally) const {
  if (phase_ != Phase::Fight || !Valid(seat) || !Valid(ally) || seat == ally || down(seat) ||
      down(ally) || ended(seat) || ended(ally))
    return false;
  const auto& belt = run(seat).fight.potions;
  if (index < 0 || index >= static_cast<int>(belt.size())) return false;
  const auto kind = belt[index];
  return kind == act::Potion::Block || kind == act::Potion::Strength ||
         kind == act::Potion::Energy || kind == act::Potion::Swift;
}

bool Session::Battle(int seat, const Command& cmd, std::string& error) {
  auto& p = players_[seat];
  auto& f = p.run.fight;
  if (down(seat)) return Reject(error, "已倒地，等待队友完成战斗");
  if (p.ended) return Reject(error, "你已结束本回合");
  if (cmd.type == "end") {
    p.ended = true;
  } else if (cmd.type == "potion" && cmd.ally >= 0) {
    if (cmd.target != -1 || !can_give(seat, cmd.index, cmd.ally))
      return Reject(error, "药水或队友目标不可用");
    // Apply the donor's potion on a private copy of the recipient. In
    // particular Swift must draw from that seat's deck and RNG, not ours.
    auto& recipient = players_[cmd.ally].run.fight;
    auto next = recipient;
    const int incoming = static_cast<int>(next.potions.size());
    next.potions.push_back(f.potions[cmd.index]);
    if (!act::Apply(next, {act::Action::Drink, incoming, -1}))
      return Reject(error, "队友当前无法接受药水");
    recipient = std::move(next);
    f.last = "向队友使用了" + std::string(act::Name(f.potions[cmd.index]));
    f.potions.erase(f.potions.begin() + cmd.index);
  } else {
    if (cmd.ally != -1 || (cmd.type != "play" && cmd.type != "potion"))
      return Reject(error, "无效的战斗指令");
    const auto kind = cmd.type == "play" ? act::Action::Play : act::Action::Drink;
    if (!act::Apply(f, {kind, cmd.index, cmd.target}))
      return Reject(error, "目标、手牌、药水或剩余能量不符合条件");
    PublishFoes(f);
  }
  if (!CheckBattle() && std::all_of(players_.begin(), players_.end(),
                                    [](const Seat& x) { return x.ended; }))
    FinishRound();
  return true;
}

void Session::FinishRound() {
  std::array<act::flow::HandEnd, 4> previous{};
  for (int i = 0; i < count(); ++i)
    if (!down(i)) previous[i] = act::flow::CloseHand(players_[i].run.fight);
  if (CheckBattle()) return;

  // Fixed initial length so a summoned enemy never acts in the same round.
  const int n = static_cast<int>(run(0).fight.foes.size());
  for (int enemy = 0; enemy < n; ++enemy) {
    const int seat = enemy_target(enemy);
    if (seat < 0) continue;
    auto& f = players_[seat].run.fight;
    act::flow::ResolveEnemy(f, enemy);
    PublishFoes(f);
    if (CheckBattle()) return;  // Thorns can also end combat.
  }

  ++turn_;
  int live = -1;
  for (int i = 0; i < count(); ++i) {
    auto& p = players_[i];
    if (!down(i)) {
      live = i;
      act::flow::OpenHand(p.run.fight, previous[i]);
      p.ended = false;
    } else {
      p.run.fight.turn = turn_;
    }
  }
  // OpenHand resets the foes' per-round caps. Keep downed spectators in sync.
  PublishFoes(run(live).fight);
  CheckBattle();
}

bool Session::CheckBattle() {
  bool alive = false;
  for (auto& p : players_) {
    auto& r = p.run;
    r.player.hp = r.fight.hp;
    r.player.flower_turns = r.fight.flower_turns;
    r.player.potions = r.fight.potions;
    if (r.player.hp <= 0) {
      p.ended = true;
      r.fight.outcome = act::Outcome::Lost;
    } else {
      alive = true;
    }
  }
  const auto& foes = run(0).fight.foes;
  if (alive && std::any_of(foes.begin(), foes.end(), [](const auto& e) { return e.Alive(); }))
    return false;

  // The phase transition is the grant barrier. Another queued combat command
  // subsequently reaches Choice/Lost and cannot issue the reward a second time.
  if (!map_.ResolveBattle(alive)) throw std::logic_error("No active encounter on the party map");
  MirrorMap();
  phase_ = alive ? Phase::Choice : Phase::Lost;
  for (auto& p : players_) {
    auto& r = p.run;
    p.ready = false;
    if (!alive) {
      r.screen = Screen::Lost;
      r.last = "全队倒下，本次冒险结束";
      continue;
    }
    p.ended = false;
    r.fight.outcome = act::Outcome::Won;
    // Blood heals a downed player from 0 to 6 HP, so they participate in
    // the same reward choice and next node as everyone else.
    act::flow::GrantVictory(r);
    if (chapter_ == 3 && map_.phase() == MapPhase::kWon)
      r.last = "终章首领已击败，全队选牌后完成冒险";
  }
  return true;
}

bool Session::Auto(int seat, std::string& error) {
  if (!Valid(seat)) return Reject(error, "无效的队员席位");
  if (phase_ == Phase::Map) {
    if (vote(seat) >= 0) return Reject(error, "该队员已投票");
    for (const auto& p : players_)
      if (p.vote >= 0) return Apply(seat, {"move", p.vote}, error);
    const auto local = interactions();
    if (!local.empty()) return Apply(seat, {"interact", local.front().first}, error);
    const auto path = map_.ShortestPath(map_.current(), map_.config().boss);
    if (path.size() < 2) return Reject(error, "没有可行路线");
    return Apply(seat, {"move", path[1]}, error);
  }
  if (phase_ == Phase::Choice) {
    if (ready(seat)) return Reject(error, "该队员已确认");
    const auto options = act::Choices(run(seat));
    for (int i = 0; i < static_cast<int>(options.size()); ++i)
      if (act::Enabled(run(seat), i)) return Apply(seat, {"choice", i}, error);
    return Reject(error, "没有可用选项");
  }
  if (phase_ == Phase::Fight) {
    if (ended(seat)) return Reject(error, "该队员无需行动");
    const auto a = act::Suggest(run(seat).fight);
    if (a.kind == act::Action::Play) return Apply(seat, {"play", a.index, a.target}, error);
    return Apply(seat, {"end"}, error);
  }
  return Reject(error, "本次冒险已经结束");
}
}  // namespace coop
