"""Generate the LAN bindings against the unmodified campaign battle headers.

The build fails on a changed binding point. No fork of a card, input, gesture,
animation, presentation constant, atlas or reward view lives in this package.
"""
from pathlib import Path
import sys

runtime = Path(__file__).resolve().parents[3] / "scene/chapter1/Source/runtime"


def load(name):
    return (runtime / name).read_text(encoding="utf-8-sig")


def bind(source, before, after):
    if source.count(before) != 1:
        raise RuntimeError("Review changed BattleStage binding: " + before)
    return source.replace(before, after)


def generate():
    # Add a LAN-only marker to the existing card node. It follows the original
    # fan poses and is removed before a flight begins. All animation code and
    # the upstream chapter headers remain unchanged.
    hand = load("battle_hand.h")
    hand = bind(hand, "  void ShowCards(bool on)", r'''
  Vec2 PressOrigin() const { return origin_; }
  void MarkQueued(bool show) {
    for (int i = 0; i < int(cards_.size()); ++i) {
      auto* parent = cards_[i].node;
      const auto n = show && lan::room.Reserved(i) ? lan::room.ranks[i] : 0;
      auto* old = parent->getChildByName("lan-order");
      if (old && old->getTag() == n) continue;
      if (old) old->removeFromParent();
      if (!n) continue;
      auto* layer = Node::create();
      layer->setName("lan-order");
      layer->setTag(n);
      parent->addChild(layer, 9);
      auto* b = Brush(layer);
      Cut(b,-80,-108,160,216,11,Color4F(.015f,.035f,.045f,.56f));
      Cut(b,-70,-16,140,40,8,gold);
      Cut(b,-68,-14,136,36,7,pine);
      Print(layer, "队列  " + std::to_string(n), 21, {0,4}, 126, cream);
    }
  }
  void ShowCards(bool on)''')
    hand = bind(hand, 'if (c.age < kDealSeconds ||', 'if (lan::room.Reserved(i) || c.age < kDealSeconds ||')
    hand = bind(hand, '    if (!active_ || cards_.size() != plan.before.size())',
                '    MarkQueued(false);\n    if (!active_ || cards_.size() != plan.before.size())')
    rewards = load("battle_rewards.h")
    rewards = bind(rewards, "run.exploration->remaining_ap()", "lan::room.ap")
    rewards = bind(rewards, "run.exploration->phase() == exploration::Phase::kEvent",
                   "lan::room.event")
    inspector = bind(load("battle_inspector.h"), '#include "battle_rewards.h"', rewards)
    stage = bind(load("encounter.h"), '#include "battle_rewards.h"', '')
    stage = bind(stage, '#include "battle_hand.h"', hand)
    stage = bind(stage, 'hand_.Open(run.fight, Target(run.fight));',
                 'hand_.Open(run.fight, Target(run.fight));\n        hand_.MarkQueued(true);')
    stage = bind(stage, '  void Play(act::Run& run, int i) {',
                 '  void Play(act::Run& run, int i) {\n    if (lan::room.Reserved(i)) return;')
    stage = bind(stage, '#include "battle_inspector.h"', inspector)
    stage = bind(stage, 'const auto launch = run.exploration->battle();',
                 'const bool chase = !f.foes.empty() && f.foes.front().chase_mode;')
    stage = bind(stage, "launch && launch->chase_mode", "chase")
    stage = bind(stage, "foe.model->name, {0, 25}",
                 "lan::room.Name(foe_panels_.size(), foe.model->name), {0, 25}")
    stage = bind(stage, "marks::Intents(fight, foe)",
                 "lan::room.Intents(foe_panels_.size(), fight, foe)")
    stage = bind(stage, '"结束回合", 13, {829, 61}', 'lan::room.end_label, 13, {829, 61}')
    stage = bind(stage, 'act::Choose(run, cmd - kChoice)', 'lan::room.Choose(cmd - kChoice)')
    # Commands request a decision without blocking the animation clock. The
    # original end of Resolve runs only when the owner publishes an accepted
    # action or a shared turn change. A local End can be only a ready signal.
    stage = bind(stage, 'void Resolve(act::Run& run, act::Action action) {', '''
  void Resolve(act::Run&, act::Action action) {
    if (lan::room.Send(action)) {
      selected_card_ = -1;
      hand_.Cancel();
      dirty_ = true;
    }
  }
 public:
  void RefreshRemote() { dirty_ = true; }
  bool HasSelection() const { return selected_card_ >= 0 || hand_.Pressed(); }

  // The owner may settle an earlier card in the middle of another gesture.
  // Preserve only the exact surviving copy, accounting for that one removal.
  int CommitQueued(act::Run& run, act::Action action, act::Run&& next) {
    const bool holding = hand_.Pressed();
    int i = holding ? hand_.PressIndex() : selected_card_;
    const auto start = hand_.PressOrigin();
    const auto pointer = hand_.Pointer();
    const auto& before = run.fight.hand;
    const auto& after = next.fight.hand;
    int to = i - (i > action.index);
    bool keep = i >= 0 && i < int(before.size()) && i != action.index &&
                before[action.index].kind != act::Card::FiendFire && to < int(after.size()) &&
                !lan::room.Reserved(to) && before[i].kind == after[to].kind &&
                before[i].plus == after[to].plus && before[i].acquired == after[to].acquired;
    CancelTarget();
    CommitRemote(run, action, std::move(next));
    if (!keep) return 0;
    if (!holding) {
      selected_card_ = to;
      return 0;
    }
    hand_.Begin(to, start);
    hand_.Hover(pointer);
    return kCard + to;
  }
  void CommitRemote(act::Run& run, act::Action action, act::Run&& next) {''')
    stage = bind(stage, 'if (!act::CombatAction(run, action)) return;', 'run = std::move(next);')
    stage = bind(stage, '  void Play(act::Run& run, int i) {',
                 ' private:\n  void Play(act::Run& run, int i) {')
    return '// Generated from scene/chapter1/Source/runtime by coop/lan/native/adapt.py\n' + stage


if __name__ == "__main__":
    (Path(sys.argv[1]) / "lan_encounter.h").write_text(generate(), encoding="utf-8")
