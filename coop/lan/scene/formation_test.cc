#include <iostream>
#include <set>
#include <stdexcept>

#include "scene/battle2d/animation.h"
#include "scene/battle2d/slots.h"

namespace {
void Check(bool ok) {
  if (!ok) throw std::logic_error("Invalid 2D battle layout or motion");
}
void Formation() {
  for (int n = 1; n <= 4; ++n) {
    for (int local = 0; local < n; ++local) {
      const auto front = duel::Player(n, local, local);
      std::set<int> order;
      for (int i = 0; i < n; ++i) {
        const auto p = duel::Player(n, local, i);
        Check(order.insert(int(p.x)).second);
        Check(p.x - p.width / 2 > 0 && p.x + p.width / 2 < 420 && p.y > 160);
        if (i != local) Check(p.x < front.x && p.y > front.y && p.height < front.height);
      }
    }
  }
  for (int n = 1; n <= 3; ++n) {
    float edge = 540;
    for (int i = 0; i < n; ++i) {
      auto foe = duel::Foe(n, i);
      Check(foe.x - foe.width / 2 > edge && foe.y + foe.height < 410);
      edge = foe.x + foe.width / 2;
      Check(edge < 960);
    }
  }
}
void Motion() {
  using duel::Clip;
  for (auto clip : {Clip::Idle, Clip::Attack, Clip::Hurt}) {
    duel::Track t;
    t.Cue(clip);
    const float frame = clip == Clip::Idle ? .15f : clip == Clip::Attack ? .05f : .04f;
    for (int i = 0; i < 8; ++i) Check(t.Step(i == 0 ? frame / 2 : frame) == 8 * int(clip) + i);
    Check(t.Step(frame) < 8 && !t.Busy());
  }
  duel::Track strike, target;
  strike.Cue(Clip::Attack);
  target.Cue(Clip::Hurt, .435f);
  target.Cue(Clip::Hurt, .135f);
  Check(target.Busy() && target.Step(.12f) < 8);
  Check(strike.Step(.18f) == 11 && target.Step(.06f) == 17);
  Check(target.Step(.30f) == 17);
  Check(target.Step(.30f) < 8 && !target.Busy());
  Check(strike.Step(.28f) < 8 && !strike.Busy());

  for (const float hold : {duel::kHitStop, duel::kHeavyStop}) {
    duel::Track blade, defender;
    blade.Cue(Clip::Attack, 0, hold);
    defender.Cue(Clip::Hurt, duel::kContact, hold, true);
    Check(blade.Step(.14f) == 10 && defender.Step(.14f) < 8);
    Check(blade.Step(.012f) == 11 && defender.Step(.012f) == 17 && defender.Blocked());
    Check(blade.Step(hold - .003f) == 11 && defender.Step(hold - .003f) == 17);
    Check(blade.Step(.058f) == 12 && defender.Step(.058f) == 18);
    Check(blade.Step(.30f) < 8 && defender.Step(.30f) < 8);
    Check(!blade.Busy() && !defender.Busy() && !defender.Blocked());
  }
}
}  // namespace
int main() {
  Formation();
  Motion();
  std::cout << "PASS solo, LAN formation and contact frames\n";
}
