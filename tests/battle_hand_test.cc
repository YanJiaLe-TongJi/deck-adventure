#include <iostream>
#include <stdexcept>

#include "scene/chapter1/Source/runtime/battle_actions.h"
#include "scene/chapter1/Source/runtime/hand_motion.h"
#include "scene/chapter1/Source/runtime/intent_symbols.h"

using namespace market::hand;

namespace {
void Need(bool value, const char* why) {
  if (!value) throw std::runtime_error(why);
}
void DragThreshold() {
  using A = act::Aim;
  Need(!SelfRelease(A::None, 66, 125), "drag still inside hand");
  Need(SelfRelease(A::None, 66, 139), "drag clear of fan");
  Need(!SelfRelease(A::None, 169, 171), "raised card jitter");
  Need(!SelfRelease(A::None, 162, 148), "drag back into hand");
  Need(SelfRelease(A::None, 162, 181), "outward drag from raised card");
  Need(!SelfRelease(A::Enemy, 60, 292) && !SelfRelease(A::All, 60, 292), "attack cast as self");
}
void PilePreview() {
  using namespace market::combat_ui;
  using C = act::Card;
  act::Fight f;
  f.rng.state = 211;
  for (int i = 0; i < 24; ++i) {
    act::Copy card{C::Strike, i % 2 == 0};
    card.acquired = i + 1;
    card.turn_cost = i % 3;
    f.draw.push_back(card);
  }
  f.discard = {f.draw[5], f.draw[1], f.draw[23], f.draw[5]};
  PileSnapshot view(37);
  view.Show(f, Pile::Draw);
  Need(view.cards.size() == 24 && view.Pages() == 3, "paged draw snapshot");
  const auto original = view.cards;
  view.Step(1);
  view.Step(1);
  view.Step(1);
  Need(view.page == 2, "last page limit");
  auto sorted = view.cards;
  std::sort(sorted.begin(), sorted.end(), [](auto& a, auto& b) { return a.acquired < b.acquired; });
  bool moved = false;
  for (int i = 0; i < 24; ++i) {
    Need(view.cards[i].acquired == original[i].acquired, "pagination rerolled preview");
    moved |= view.cards[i].acquired != i + 1;
    Need(sorted[i].acquired == i + 1 && sorted[i].turn_cost == i % 3 &&
             sorted[i].plus == (i % 2 == 0),
         "preview changed a card");
    Need(f.draw[i].acquired == i + 1, "preview reshuffled real deck");
  }
  Need(moved && f.rng.state == 211, "presentation shuffle isolation");
  view.Show(f, Pile::Discard);
  Need(view.cards.size() == 4 && view.page == 0, "discard snapshot");
  for (int i = 0; i < 4; ++i)
    Need(view.cards[i].acquired == f.discard[i].acquired, "discard order/deduplication");
  f.discard.clear();
  view.Show(f, Pile::Discard);
  Need(view.Open() && view.cards.empty() && view.Pages() == 1, "empty pile");
  view.Close();
  Need(!view.Open(), "close pile");
}
void PotionSelection() {
  using namespace market::combat_ui;
  using P = act::Potion;
  const act::Encounter battle{
      "p", "p", act::Region::Grove, act::Rank::Normal, {{"VALLEY_GUARD"}, {"VALLEY_PATROL"}}};
  auto f = act::BeginFight(act::Player{}, battle, 3);
  f.potions = {P::Fire, P::Block, P::Explosive};
  PotionParty party;
  bool connected = true;
  party.eligible = [&](P) {
    return connected ? std::vector<PotionParty::Ally>{{50, "A"}, {7, "B"}}
                     : std::vector<PotionParty::Ally>{};
  };
  party.use_on_ally = [](act::Run&, const PotionUse&) { return true; };
  PotionPrompt p;
  p.Show(f, 0, 0, party);
  Need(p.Count() == 2 && !p.Select(Recipient::Ally, 7) && p.Select(Recipient::Enemy, 1),
       "enemy filter");
  f.foes[1].bursting = true;
  Need(!p.Confirm(f, party), "target changed before confirm");
  p.Show(f, 2, 0, party);
  Need(p.Count() == 1 && p.Target().kind == Recipient::AllEnemies, "explosive target");
  p.Close();
  Need(!p.Confirm(f, party), "cancelled potion committed");
  p.Show(f, 1, -1, party);
  Need(p.Count() == 3 && p.Target().kind == Recipient::Self, "self default");
  p.Step(-1);
  Need(p.Target().id == 7, "ally cycle");
  connected = false;
  Need(!p.Confirm(f, party) && !p.Open(), "disconnected ally redirected");
  connected = true;
  p.Show(f, 1, -1, party);
  Need(p.Select(Recipient::Ally, 50), "select stable ally id");
  auto use = p.Confirm(f, party);
  Need(use && use->target.kind == Recipient::Ally && use->target.id == 50 && use->slot == 1 &&
           use->potion == P::Block && !p.Confirm(f, party),
       "confirmed once");
  p.Show(f, 1, -1, party);
  f.potions[1] = P::Swift;
  Need(!p.Confirm(f, party), "stale slot");
  p.Show(f, 1, -1, party);
  ++f.turn;
  Need(!p.Confirm(f, party) && f.potions.size() == 3, "stale turn");
  for (auto type : {P::Energy, P::Block, P::Strength, P::Swift}) {
    f.potions[1] = type;
    p.Show(f, 1, -1, {});
    Need(p.Count() == 1 && p.Target().kind == Recipient::Self, "no party installed");
    p.Close();
  }
}
void EnergyPreview() {
  using A = act::Action;
  using C = act::Card;
  auto f = act::BeginFight(act::Player{}, act::Encounters().front(), 3);
  f.hand = {{C::Strike}, {C::Defend}, {C::Wound}, {C::Bloodletting}, {C::Whirlwind}};
  f.energy = 0;
  const auto hp = f.foes[0].hp;
  for (auto play : {A{A::Play, 0, 0}, A{A::Play, 1, -1}}) {
    Need(act::CanSelect(f, play), "zero energy blocked selection");
    Need(!act::Legal(f, play) && !act::Apply(f, play), "zero energy allowed a paid card");
  }
  Need(f.foes[0].hp == hp && f.block == 0 && !f.played && f.energy == 0 && f.hand.size() == 5,
       "preview changed state");
  Need(!act::CanSelect(f, {A::Play, 0, -1}), "invalid target accepted");
  Need(!act::CanSelect(f, {A::Play, 2}), "status card selectable");
  Need(act::Legal(f, {A::Play, 3}) && act::Legal(f, {A::Play, 4}), "free or X card blocked");
  f.foes[0].hp = 0;
  Need(!act::CanSelect(f, {A::Play, 0, 0}), "dead target selectable");
}
void Layout() {
  for (int count = 1; count <= 10; ++count) {
    for (int focus = -1; focus < count; ++focus) {
      float previous = 0;
      for (int i = 0; i < count; ++i) {
        const auto p = Fan(i, count, focus);
        Need(p.x - previous >= 50 && p.x >= 194 && p.x <= 741, "fan order or controls");
        Need(p.y + p.scale * 108 <= (focus == i ? 191 : 120), "hand too high");
        if (focus == i) Need(p.angle == 0 && p.y > 90, "inspect pose");
        const float r = std::abs(p.angle) * .017453293f;
        const float halfWidth = p.scale * (80 * std::cos(r) + 108 * std::sin(r));
        const float halfHeight = p.scale * (108 * std::cos(r) + 80 * std::sin(r));
        Need(p.y - halfHeight > 2, "bottom clipped");
        Need(p.x - halfWidth > 148 && p.x + halfWidth < 786, "card covers control");
        previous = p.x;
      }
    }
  }
  for (float foot : {85.f, 155.f, 183.f, 224.f, 295.f}) {
    const auto limit = Ceiling(foot);
    const auto inspect = Inspect(Fan(2, 5, 2), limit);
    Need(inspect.y + HalfHeight(inspect) + 9 <= limit + .01f, "inspection overlaps actor");
    Need(inspect.y - HalfHeight(inspect) >= 5.9f, "inspection clips bottom");
    for (int k = 0; k <= 60; ++k) {
      const float t = k / 60.f;
      for (auto p :
           {DealPose(Fan(9, 10), t, limit), Outgoing(inspect, FlightKind::Play, t, limit),
            Outgoing(Fan(0, 5), FlightKind::Sweep, t, limit),
            Outgoing(kDiscard, FlightKind::Shuffle, t, limit), Arc(kDraw, Fan(0, 10), t, 58, limit),
            Arc(inspect, kDiscard, t, 86, limit), Arc(kDiscard, kDraw, t, 72, limit)})
        Need(p.y + HalfHeight(p) <= limit + .01f, "flight overlaps reserved area");
    }
  }
  auto end = Fan(2, 5);
  Need(DealPose(end, .46f, 190).scale <= .15f &&
           Outgoing(end, FlightKind::Play, .6f, 190).scale <= .15f &&
           Outgoing(end, FlightKind::Sweep, .5f, 190).scale <= .15f,
       "full sized cards in flight");
  Need(DealPose(end, 0, 200).x == kDraw.x && DealPose(end, 1, 200).x == end.x, "deal endpoints");
  Pose high{430, 260, .67f, 1};
  Need(Outgoing(high, FlightKind::Play, 0, 150).y == high.y &&
           Outgoing(high, FlightKind::Play, 1, 150).x == kDiscard.x,
       "release pose and return");
  Need(Flip(kDealTurn, kDealTurn) < .05f && Flip(1, kDealTurn) > .99f, "flip face swap");
  Need(Arc(kDraw, end, 0, 55).x == kDraw.x && Arc(kDraw, end, 1, 55).x == end.x, "draw endpoints");
  Need(Arc(end, kDiscard, .5f, 70).y > end.y + 65, "played card must clear hand");
}
Change Play(act::Fight& f, act::Action action) {
  const auto hand = f.hand;
  const int count = int(f.draw.size());
  Need(act::Apply(f, action), "fixture action rejected");
  return Resolve(hand, count, action, f);
}
void IntentMarks() {
  using namespace market::marks;
  const act::Encounter fight{"hud",
                             "hud",
                             act::Region::Grove,
                             act::Rank::Normal,
                             {{"VALLEY_GUARD"}, {"VALLEY_PATROL"}, {"VALLEY_SPIDER"}}};
  auto f = act::BeginFight(act::Player{}, fight, 3);
  auto& guard = f.foes[0];
  auto& patrol = f.foes[1];
  auto& spider = f.foes[2];
  auto marks = Intents(f, guard);
  Need(guard.block == 3 && marks.size() == 1 && marks[0].icon == Icon::Guard && marks[0].value == 7,
       "current shield mixed with next intent");
  Need(Intents(f, patrol).front().icon == Icon::Knife, "light attack icon");
  patrol.cursor = 1;
  marks = Intents(f, patrol);
  Need(marks.size() == 2 && marks[0].value == 3 && marks[1].icon == Icon::Vulnerable &&
           marks[1].value == 1,
       "attack and debuff should coexist");
  spider.cursor = 1;
  marks = Intents(f, spider);
  Need(marks.size() == 2 && marks[0].icon == Icon::Guard && marks[1].icon == Icon::Weak,
       "guard and weakness should coexist");
  guard.cursor = 1;
  Need(Intents(f, guard).front().icon == Icon::Sword, "medium attack icon");
  guard.hp = guard.max_hp / 2;
  guard.cursor = 0;
  auto multi = Intents(f, guard).front();
  Need(multi.value == 5 && multi.hits == 2 && multi.icon == Icon::Axe, "conditional multi-hit");
  guard.strength = 3;
  Need(Intents(f, guard).front().icon == Icon::Scythe, "modified attack tier");
  guard.stunned = 1;
  Need(Intents(f, guard).front().icon == Icon::Wait, "stunned attack");
  guard.hp = 0;
  Need(Intents(f, guard).empty(), "dead enemy still has intent");
}
void Cards() {
  using C = act::Card;
  using A = act::Action;
  act::Player player;
  for (int i = 0; i < 5; ++i) player.AddCard({C::Defend});
  const auto initial = act::BeginFight(player, act::Encounters().front(), 3);
  auto f = initial;
  auto c = Play(f, {A::Play, 2, 0});
  Need(c.kept == 4 && c.before[2] == Move::Discard && c.redraw_at < 0, "duplicate cards");
  f.hand[0].kind = C::Shrug;
  c = Play(f, {A::Play, 0, 0});
  Need(c.kept == 3 && c.redraw_at == 3 && f.hand.size() == 4, "draw after reshuffle");
  f = initial;
  f.hand[1].kind = C::AscendersBane;
  c = Play(f, {A::End});
  Need(c.kept == 0 && c.before[1] == Move::Exhaust && c.redraw_at == 0, "turn-end cleanup");
  f = initial;
  f.hand[2].kind = C::FiendFire;
  c = Play(f, {A::Play, 2, 0});
  Need(c.kept == 0 && std::count(c.before.begin(), c.before.end(), Move::Exhaust) == 5,
       "exhaust all");
  f = initial;
  f.potions.push_back(act::Potion::Swift);
  f.draw = f.hand;
  c = Play(f, {A::Drink, 0});
  Need(c.kept == 5 && c.redraw_at == -1 && f.hand.size() > 5, "draw potion");
}
}  // namespace

int main() {
  try {
    DragThreshold();
    PilePreview();
    PotionSelection();
    EnergyPreview();
    Layout();
    IntentMarks();
    Cards();
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
