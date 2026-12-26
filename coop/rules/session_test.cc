#include "coop/rules/session.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>

#include "chapter/advisor.h"
#include "chapter/valley.h"

namespace {
using coop::Command;
using coop::Phase;
using coop::Session;
using act::Potion;
using act::Screen;

void Need(bool ok, const std::string& why) {
  if (!ok) throw std::runtime_error(why);
}

void Consistent(const Session& s) {
  const auto& map = s.map();
  for (int i = 0; i < s.count(); ++i) {
    const auto& r = s.run(i);
    const auto& other = r.exploration.value();
    Need(other.current() == map.current() && other.phase() == map.phase() &&
             other.remaining_ap() == map.remaining_ap() &&
             other.overtime_steps() == map.overtime_steps() &&
             other.shared_config() == map.shared_config() &&
             other.states() == map.states() && other.blocked_nodes() == map.blocked_nodes(),
         "a private action forked the party map");
    if (s.phase() != Phase::Fight) continue;
    const auto& f = r.fight;
    const auto& first = s.run(0).fight;
    Need(r.screen == Screen::Fight && f.hp == r.player.hp && f.potions == r.player.potions &&
             f.turn == first.turn && f.foes.size() == first.foes.size() &&
             f.hand.size() <= 10 && f.energy >= 0,
         "player state diverged");
    for (size_t j = 0; j < first.foes.size(); ++j) {
      const auto& a = first.foes[j];
      const auto& b = f.foes[j];
      Need(a.model == b.model && a.hp == b.hp && a.max_hp == b.max_hp &&
               a.cursor == b.cursor && a.block == b.block && a.weak == b.weak &&
               a.strength == b.strength && a.vulnerable == b.vulnerable &&
               a.hit_this_turn == b.hit_this_turn && a.lost_this_turn == b.lost_this_turn,
           "player has a stale enemy projection");
    }
  }
}

void Send(Session& s, int seat, Command cmd) {
  std::string error;
  if (!s.Apply(seat, cmd, error))
    throw std::runtime_error("P" + std::to_string(seat) + ": " + cmd.type + " " + error);
  Need(error.empty(), "success returned a stale error");
  Consistent(s);
}

void Reject(Session& s, int seat, Command cmd) {
  auto before = s;
  std::string error;
  Need(!s.Apply(seat, cmd, error) && !error.empty(), "illegal command accepted: " + cmd.type);
  for (int i = 0; i < s.count(); ++i)
    Need(s.phase() == before.phase() && s.vote(i) == before.vote(i) &&
             s.ready(i) == before.ready(i) && s.ended(i) == before.ended(i) &&
             act::Fingerprint(s.run(i)) == act::Fingerprint(before.run(i)),
         "rejection mutated state");
  Consistent(s);
}

void Step(Session& s) {
  for (int i = 0; i < s.count(); ++i) {
    if (s.phase() == Phase::Fight ? s.ended(i) :
        s.phase() == Phase::Choice ? s.ready(i) : s.vote(i) >= 0)
      continue;
    std::string error;
    if (!s.Auto(i, error)) throw std::runtime_error("Auto failed: " + error);
    Consistent(s);
    return;
  }
  throw std::runtime_error("no seat can advance the game");
}

void Walk(Session& s, int dest) {
  const auto from = s.map().current(), ap = s.map().remaining_ap();
  for (int seat = s.count() - 1; seat >= 0; --seat) {
    Need(s.map().current() == from && s.map().remaining_ap() == ap, "premature travel");
    Send(s, seat, {"move", dest});
  }
  Need(s.map().current() == dest && s.map().remaining_ap() == std::max(0, ap - 1),
       "travel did not charge exactly one AP");
  for (int i = 0; i < s.count(); ++i) Need(s.vote(i) == -1, "old ballot retained");
}

Session FirstFight(int count) {
  Session s(count, 42);
  Walk(s, 5);
  Need(s.interactions().size() == 1 && s.interactions().front().first == -1, "guard");
  Reject(s, 1, {"move", 0});
  Reject(s, 1, {"interact", 0});
  Send(s, count - 1, {"interact", -1});
  Need(s.phase() == Phase::Fight && s.run(0).fight.foes.size() == 2, "opening fight");
  return s;
}

void Votes() {
  for (const auto& bad : {std::pair<int, int>{1, 1}, {5, 1}, {-1, 1}, {2, 0}, {2, 4}}) {
    bool thrown = false;
    try {
      Session invalid(bad.first, 0, bad.second);
    } catch (const std::invalid_argument&) {
      thrown = true;
    }
    Need(thrown, "invalid party or chapter accepted");
  }

  for (int c = 1; c <= 3; ++c) {
    Session tie(4, 42, c);
    const auto moves = tie.map().GetLegalMoves();
    Need(moves.size() >= 2, "opening has fewer than two exits");
    const int a = moves[0], b = moves[1], start = tie.map().current();
    Reject(tie, -1, {"move", a});
    Reject(tie, 4, {"move", b});
    Reject(tie, 0, {"move", -1});
    Reject(tie, 0, {"move", std::numeric_limits<int>::max()});
    Reject(tie, 0, {"interact", std::numeric_limits<int>::max()});
    Send(tie, 3, {"move", a});
    Reject(tie, 3, {"move", a});
    Send(tie, 3, {"move", b});  // Revise a ballot, not an additional vote.
    Send(tie, 1, {"move", b});
    Send(tie, 2, {"move", a});
    Need(tie.map().current() == start && tie.map().remaining_ap() == 10, "early travel");
    Send(tie, 0, {"move", a});
    Need(tie.map().current() == a && tie.map().remaining_ap() == 9, "tie order");

    Session majority(3, 42, c);
    Send(majority, 2, {"move", b});
    Send(majority, 1, {"move", b});
    Need(majority.map().current() == start, "majority skipped last voter");
    Send(majority, 0, {"move", a});
    Need(majority.map().current() == b, "majority rule");

    Session split(4, 42, c);
    Send(split, 3, {"move", b});
    Send(split, 0, {"move", a});
    std::string error;
    Need(split.Auto(1, error) && split.vote(1) == a && split.map().current() == start &&
             !split.Auto(1, error) && split.Auto(2, error) && split.map().current() == a &&
             split.map().remaining_ap() == 9,
         "substitute ballot repeated, ignored the party or charged extra AP");
    Consistent(split);
  }
}

void TurnsAndScaling() {
  auto base = act::StartValley(42, 0, exploration::TownV5ChapterMap());
  Need(act::Travel(base, 5) && act::Interact(base, -1), "single-player control");
  for (int count = 2; count <= 4; ++count) {
    auto s = FirstFight(count);
    const auto& foes = s.run(0).fight.foes;
    std::array<int, 4> damage{};
    for (int j = 0; j < 2; ++j) {
      const auto& normal = base.fight.foes[j];
      Need(foes[j].model == normal.model &&
               foes[j].max_hp == (normal.max_hp * (100 + 80 * (count - 1)) + 99) / 100 &&
               foes[j].strength == normal.strength + count - 1,
           "difficulty is not scaled against the same encounter");
      Need(s.enemy_target(j) == j, "unannounced enemy target");
      damage[j] += act::Threat(s.run(j).fight, foes[j]);
    }
    for (int i = 0; i < count; ++i) {
      Need(s.run(0).fight.turn == 1 && foes.front().cursor == 0, "enemy acted early");
      Send(s, i, {"end"});
      if (i + 1 < count) {
        Reject(s, i, {"end"});
        Reject(s, i, {"play", 0, 0});
        Reject(s, i, {"potion", 0, 0});
        Need(s.ended(i) && s.run(0).player.hp == 80, "end barrier");
      }
    }
    for (int i = 0; i < count; ++i) {
      const auto& f = s.run(i).fight;
      Need(!s.ended(i) && f.turn == 2 && f.energy == 3 && f.hand.size() == 5 &&
               f.hp == 80 - damage[i],
           "one action per enemy and one refill per player required");
    }
    Need(foes[0].cursor == 1 && foes[1].cursor == 1 && s.enemy_target(0) == 1,
         "foe advanced more than once or did not rotate target");
  }
}

void BossCounters(int seats, int chapter) {
  Session s(seats, 42, chapter);
  for (int step = 0; step < 1000; ++step) {
    if (s.phase() == Phase::Fight && s.run(0).encounter->rank == act::Rank::Boss) break;
    Step(s);
  }
  const bool ice = chapter == 2;
  const auto& f = s.run(0).fight;
  Need(s.phase() == Phase::Fight && f.foes.size() == 1 &&
           f.foes.front().model->id == (ice ? "ICE_WARDEN" : "FORGE_DRAGON"),
       "failed to enter the mountain boss fight");
  const int threshold = 12 * seats;
  const auto number = std::to_string(threshold);
  auto end_round = [&] {
    for (int i = 0; i < seats; ++i) Send(s, i, {"end"});
  };
  end_round();
  const auto& boss = f.foes.front();
  Need(std::string(act::BossCounterHint(boss)).find(number) != std::string::npos,
       "party warning does not show the shared counter requirement");
  if (ice)
    Need(act::NextMove(boss).block == threshold &&
             act::IntentText(f, boss).find(number) != std::string::npos,
         "projected ice shield does not match party size");
  end_round();
  const auto attack = ice ? "WARDEN_CHARGE" : "DRAGON_BREATH";
  const auto cancelled = ice ? "WARDEN_STUMBLE" : "DRAGON_CHOKE";
  for (int seat = 0; seat < seats; ++seat) {
    const auto& local = s.run(seat).fight;
    const auto& e = local.foes.front();
    Need(act::NextMove(e).id == attack && act::Threat(local, e) > 0 &&
             std::string(act::BossCounterHint(e)).find(number) != std::string::npos &&
             (ice ? e.block == threshold
                  : act::IntentText(local, e).find("0/" + number) != std::string::npos),
         "party counter was not armed on every seat");
  }
  // Check the exact boundary without depending on the party's randomized hands.
  auto edge = f.foes.front();
  edge.hp = 1;  // Party size must not depend on remaining life.
  edge.block = ice ? 1 : 0;
  edge.lost_this_turn = ice ? 0 : threshold - 1;
  Need(act::NextMove(edge).id == attack, "boss interrupted one point too early");
  if (ice)
    --edge.block;
  else
    ++edge.lost_this_turn;
  Need(act::NextMove(edge).id == cancelled && act::Threat(f, edge) == 0,
       "exact party threshold did not cancel attack");
  end_round();
  Need(!*act::BossCounterHint(f.foes.front()) && f.foes.front().block == 0 &&
           f.foes.front().lost_this_turn == 0,
       "old guard or counter leaked into the next round");
}

int AttackSlot(const Session& s, int who, int target) {
  const auto& f = s.run(who).fight;
  for (int i = 0; i < static_cast<int>(f.hand.size()); ++i)
    if (act::Def(f.hand[i].kind).aim == act::Aim::Enemy &&
        act::Legal(f, {act::Action::Play, i, target}))
      return i;
  return -1;
}

void InterleavingAndLoot() {
  auto s = FirstFight(4);
  Reject(s, 1, {"play", 0, -1, 2});
  Reject(s, 3, {"play", std::numeric_limits<int>::max(), 0});
  Reject(s, 0, {"choice", 0});
  bool checked_stale = false;
  for (int turn = 1; turn < 8 && s.phase() == Phase::Fight; ++turn) {
    for (int wave = 0; wave < 4 && s.phase() == Phase::Fight; ++wave)
      for (int seat : {2, 1, 0, 3}) {
        if (s.phase() != Phase::Fight) break;
        const int target = s.run(0).fight.foes[0].Alive() ? 0 : 1;
        const int slot = AttackSlot(s, seat, target);
        if (slot < 0) continue;
        if (target == 1) {
          Reject(s, seat, {"play", slot, 0});  // Another seat killed that foe first.
          checked_stale = true;
        }
        Reject(s, seat, {"play", slot, 9});
        const auto old = s.run(seat).fight;
        const int other = (seat + 1) % 4;
        const auto teammate = s.run(other).fight;
        Send(s, seat, {"play", slot, target});
        const auto& now = s.run(seat).fight;
        const auto& untouched = s.run(other).fight;
        Need(now.energy == old.energy - act::Cost(old, old.hand[slot]) &&
                 now.hand.size() + 1 == old.hand.size() &&
                 now.discard.size() == old.discard.size() + 1 &&
                 now.foes[target].hp < old.foes[target].hp &&
                 teammate.energy == untouched.energy && teammate.hand.size() == untouched.hand.size() &&
                 teammate.discard.size() == untouched.discard.size() &&
                 teammate.rng.state == untouched.rng.state,
             "acting player consumed another player's resources");
      }
    for (int i = 0; i < 4 && s.phase() == Phase::Fight; ++i) Send(s, i, {"end"});
  }
  Need(checked_stale && s.phase() == Phase::Choice, "failed to kill both foes");
  Reject(s, 1, {"play", 0, 0});
  Reject(s, 0, {"move", 0});
  Reject(s, 2, {"choice", 999});
  for (int i = 0; i < 4; ++i) {
    const auto& r = s.run(i);
    Need(!s.ready(i) && r.screen == Screen::Reward && r.player.gold == 99 + r.loot.gold &&
             r.loot.gold >= 10 && act::Choices(r).size() == 4,
         "missing personal reward");
  }
  for (int i : {3, 0, 2, 1}) {
    const auto& r = s.run(i);
    const auto reward = r.offer;
    const auto before = r.player.deck.size();
    Send(s, i, {"choice", i});
    Need(r.player.deck.size() == before + (i == 3 ? 0 : 1) &&
             (i == 3 || r.player.deck.back().kind == reward[i]),
         "someone received another player's choice");
    Reject(s, i, {"choice", i});
    if (i != 1) Need(s.ready(i) && s.phase() == Phase::Choice, "left reward while pending");
  }
  Need(s.phase() == Phase::Map && s.map().current() == 5 &&
           !s.map().plans()[5].Guarded(), "guard survived victory");
  Reject(s, 0, {"interact", -1});
  Send(s, 0, {"interact", 0});
  for (int i = 0; i < 4; ++i) {
    int before = s.run(i).player.gold;
    Send(s, i, {"choice", i % 2});
    Need(s.run(i).player.gold == before + (i % 2 ? 24 : 0), "event inventory was shared");
  }
  Reject(s, 3, {"interact", 0});
  // Traverse the cleared edge until AP runs out. The boss must intercept
  // the whole party on the third overtime step, not on the third ballot.
  for (int n = 0; n < 12; ++n) Walk(s, n % 2 ? 5 : 0);
  Need(s.phase() == Phase::Fight && s.map().overtime_steps() == 3 &&
           s.map().battle()->chase_mode && s.run(0).encounter->rank == act::Rank::Boss,
       "shared overtime clock failed");
}

void Knockout() {
  auto s = FirstFight(2);
  for (int rounds = 0; rounds < 80 && !s.down(0); ++rounds) {
    // Only seat one guards. Seat zero will eventually be down for this fight.
    const auto& f = s.run(1).fight;
    for (int i = static_cast<int>(f.hand.size()) - 1; i >= 0 && f.energy; --i)
      if (f.hand[i].kind == act::Card::Defend) Send(s, 1, {"play", i});
    Send(s, 1, {"end"});
    Send(s, 0, {"end"});
  }
  Need(s.phase() == Phase::Fight && s.down(0) && !s.down(1) && s.ended(0) &&
           s.enemy_target(0) == 1 && s.enemy_target(1) == 1,
       "knocked-out seat blocked live players");
  Reject(s, 0, {"play", 0, 0});
  Reject(s, 0, {"end"});
  for (int i = 0; i < 100 && s.phase() == Phase::Fight; ++i) Step(s);
  Need(s.phase() == Phase::Choice && s.run(0).player.hp == 6 && !s.down(0),
       "downed ally did not recover after victory");
  Send(s, 0, {"choice", 0});
  Send(s, 1, {"choice", 0});
  Need(s.phase() == Phase::Map, "revival stranded the party");

  auto wipe = FirstFight(4);
  for (int step = 0; step < 500 && wipe.phase() == Phase::Fight; ++step)
    for (int i = 0; i < 4 && wipe.phase() == Phase::Fight; ++i)
      if (!wipe.ended(i)) Send(wipe, i, {"end"});
  Need(wipe.phase() == Phase::Lost && wipe.map().phase() == exploration::Phase::kLost,
       "total defeat did not close the game");
  Reject(wipe, 2, {"end"});
  Reject(wipe, 0, {"choice", 0});
}

void TestPotion(Session s, int seat, int index) {
  const int ally = (seat + 1) % s.count();
  const auto item = s.run(seat).fight.potions.at(index);
  const auto donor = s.run(seat).fight, recipient = s.run(ally).fight;
  Reject(s, seat, {"potion", index, -1, 99});
  Reject(s, seat, {"potion", index, -1, seat});
  if (item == Potion::Fire || item == Potion::Explosive) {
    Need(!s.can_give(seat, index, ally), "hostile potion can hit ally");
    Reject(s, seat, {"potion", index, -1, ally});
    Send(s, seat, {"potion", index, item == Potion::Fire ? 0 : -1});
    Need(s.run(ally).fight.foes[0].hp < recipient.foes[0].hp, "enemy damage not published");
  } else {
    auto late = s;
    Send(late, ally, {"end"});
    Need(!late.can_give(seat, index, ally), "expired potion target");
    Reject(late, seat, {"potion", index, -1, ally});
    Need(s.can_give(seat, index, ally), "ally target unavailable");
    Send(s, seat, {"potion", index, -1, ally});
    const auto& result = s.run(ally).fight;
    Need(result.potions == recipient.potions &&
             result.block == recipient.block + (item == Potion::Block ? 12 : 0) &&
             result.strength == recipient.strength + (item == Potion::Strength ? 2 : 0) &&
             result.energy == recipient.energy + (item == Potion::Energy ? 2 : 0) &&
             result.hand.size() == std::min<size_t>(10, recipient.hand.size() +
                                                       (item == Potion::Swift ? 3 : 0)) &&
             s.run(seat).fight.hand.size() == donor.hand.size(),
         "potion affected the wrong player");
  }
  Need(s.run(seat).fight.potions.size() + 1 == donor.potions.size(), "potion not consumed");
}

void BossRewards(const Session& before) {
  auto s = before;
  const bool last = before.chapter() == 3;
  std::string error;
  // Alternate skipping and selecting from each seat's own offer, in reverse
  // order. The last disconnected voter still gets exactly one personal pick.
  for (int i = s.count() - 1; i > 0; --i) {
    const auto n = static_cast<int>(s.run(i).offer.size());
    Need(n > 0 && s.run(i).screen == Screen::Reward, "missing boss draft");
    Send(s, i, {"choice", i % 2 ? n : i % n});
    Need(s.ready(i) && s.chapter() == before.chapter() && s.phase() == Phase::Choice &&
             !s.Auto(i, error),
         "boss draft committed early or substitute duplicated a reward");
  }
  Need(s.Auto(0, error) && (last ? s.phase() == Phase::Won :
           s.phase() == Phase::Map && s.chapter() == before.chapter() + 1),
       "last substitute did not complete boss rewards");
  Consistent(s);
  for (int i = 0; i < s.count(); ++i) {
    const auto& prev = before.run(i);
    const auto& p = s.run(i).player;
    const auto& old = prev.player;
    const bool skipped = i % 2 != 0;
    Need(p.gold == old.gold && p.relics == old.relics && p.potions == old.potions &&
             p.max_hp == old.max_hp && p.hp == (last ? old.hp : old.max_hp) &&
             p.deck.size() == old.deck.size() + (skipped ? 0 : 1) &&
             (skipped || p.deck.back().kind == prev.offer.at(i % prev.offer.size())),
         "boss rewards crossed seats or disappeared at chapter transition");
    for (size_t j = 0; j < old.deck.size(); ++j)
      Need(p.deck[j].kind == old.deck[j].kind && p.deck[j].plus == old.deck[j].plus &&
               p.deck[j].acquired == old.deck[j].acquired, "personal deck replaced");
  }
}

// Use real roads and the authoritative vote/choice path. A seat's private
// rewards or a reconnect must not redraw an event picked by the host.
void MountainEvents(int chapter, int seats) {
  std::set<std::pair<std::string, int>> chosen;
  int revisits = 0;
  for (int seed = 0; seed < 256 && chosen.size() < 44; ++seed) {
    const Session start(seats, seed, chapter);
    const auto& map = start.map();
    for (int i = 0; i < int(map.config().nodes.size()); ++i) {
      if (map.config().nodes[i].kind != exploration::NodeKind::kEvent) continue;
      const auto& key = map.EventContent(i);
      if (chosen.count({key, 0}) && chosen.count({key, 1})) continue;
      const auto route = map.ShortestPath(map.current(), i);
      if (route.size() < 2 || route.size() > size_t(map.remaining_ap() + 1)) continue;
      auto s = start;
      for (size_t j = 1; j < route.size(); ++j) {
        if (s.phase() != Phase::Map || s.chapter() != chapter) break;
        Walk(s, route[j]);
        if (route[j] == i) break;
        for (int step = 0; step < 600 &&
             (s.phase() == Phase::Fight || s.phase() == Phase::Choice); ++step) Step(s);
      }
      if (s.chapter() != chapter || s.map().current() != i) continue;
      Need(s.phase() == Phase::Choice, "expected a party landmark event");
      int ap = s.map().remaining_ap();
      for (int p = seats - 1; p >= 0; --p) {
        const auto& run = s.run(p);
        Need(run.screen == Screen::Event && run.event == &act::ValleyEvent(key) &&
                 run.exploration->EventContent(i) == key, "private event draw diverged");
        const int pick = p % 2;
        if (!act::Enabled(run, pick)) {
          Send(s, p, {"choice", 2});  // Leave if out of gold, life or potion slots.
          continue;
        }
        for (const auto& effect : run.event->choices[pick].changes)
          if (effect.type == act::Effect::ActionPoints) ap += effect.n;
        Send(s, p, {"choice", pick});
        chosen.emplace(key, pick);
        if (s.ready(p)) Reject(s, p, {"choice", pick});
      }
      for (int n = 0; n < 2 * seats && s.phase() == Phase::Choice; ++n) Step(s);
      Need(s.phase() == Phase::Map && s.map().remaining_ap() == ap &&
               s.map().states()[i] == exploration::NodeState::kCleared,
           "party event reward or nested selection was lost");
      const auto previous = route[route.size() - 2];
      const auto moves = s.map().GetLegalMoves();
      if (ap >= 2 && std::find(moves.begin(), moves.end(), previous) != moves.end()) {
        const auto n = s.run(0).used_events.size();
        Walk(s, previous);
        Walk(s, i);
        Need(s.phase() == Phase::Map && s.run(0).used_events.size() == n,
             "a cleared party event could be farmed on return");
        ++revisits;
      }
    }
  }
  Need(chosen.size() == 44 && revisits > 0, "incomplete party event coverage");
}

void Campaign(int count) {
  Session s(count, 42);
  std::array<bool, static_cast<size_t>(Potion::Count)> tested{};
  bool ap_tested = false, selection_tested = false;
  int crossed = 0;
  for (int n = 0; n < 1500 && s.phase() != Phase::Won; ++n) {
    Need(s.phase() != Phase::Lost, "campaign unexpectedly lost");
    const auto& lead = s.run(0);
    if (count == 4 && s.phase() == Phase::Fight && lead.fight.turn == 1 && !lead.fight.played) {
      for (int i = 0; i < count; ++i) {
        const auto& belt = s.run(i).fight.potions;
        for (int j = 0; j < static_cast<int>(belt.size()); ++j) {
          const size_t kind = static_cast<size_t>(belt[j]);
          if (!tested[kind]) {
            TestPotion(s, i, j);
            tested[kind] = true;
          }
        }
      }
    }
    if (s.phase() == Phase::Choice && lead.screen == Screen::Event &&
        lead.event == &act::ValleyEvent("signal_orders") && !ap_tested) {
      auto split = s;
      const int ap = split.map().remaining_ap();
      Send(split, 0, {"choice", 0});
      Reject(split, 0, {"choice", 0});
      for (int i = 1; i < count; ++i) Send(split, i, {"choice", 1});
      Need(split.map().remaining_ap() == ap + 1 && split.phase() == Phase::Map,
           "party AP reward overwritten or multiplied");
      ap_tested = true;
    }
    if (s.phase() == Phase::Choice && lead.screen == Screen::SelectCard && !selection_tested) {
      auto nested = s;
      for (int i = 1; i < count; ++i) {
        const int leave = static_cast<int>(act::Choices(nested.run(i)).size()) - 1;
        Send(nested, i, {"choice", leave});
      }
      Need(nested.phase() == Phase::Choice && !nested.ready(0), "lost second selection");
      Step(nested);
      Need(nested.phase() == Phase::Map && nested.run(0).player.deck.front().plus,
           "nested card upgrade failed");
      selection_tested = true;
    }
    const int chapter = s.chapter();
    if (s.phase() == Phase::Choice && s.map().phase() == exploration::Phase::kWon &&
        !s.ready(0))
      BossRewards(s);
    const auto gold = lead.player.gold;
    const auto cards = lead.player.deck.size();
    Step(s);
    if (chapter != s.chapter()) {
      ++crossed;
      Need(s.chapter() == chapter + 1 && s.map().remaining_ap() == 10 &&
               s.phase() == Phase::Map && s.map().current() == s.map().config().start &&
               s.run(0).player.gold == gold && s.run(0).player.deck.size() == cards,
           "chapter state did not carry over");
    }
  }
  Need(crossed == 2 && s.phase() == Phase::Won && ap_tested && selection_tested,
       "missing event, nested selection or chapter transition");
  if (count == 4)
    Need(std::all_of(tested.begin(), tested.end(), [](bool v) { return v; }),
         "not all six potion types were exercised");
  Reject(s, 0, {"move", 0});
  Reject(s, 1, {"choice", 0});
}
}  // namespace

int main() {
  try {
    Votes();
    TurnsAndScaling();
    InterleavingAndLoot();
    Knockout();
    for (int seats = 2; seats <= 4; ++seats) {
      Campaign(seats);
      for (int chapter : {2, 3}) BossCounters(seats, chapter);
      for (int chapter : {2, 3}) MountainEvents(chapter, seats);
    }
    std::cout << "PASS votes, shared AP, simultaneous play, round barrier, loot, revival, "
                 "potions, 44 events and 88 choices per party size, overtime and full 2/3/4-player campaigns\n";
  } catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
  }
}
