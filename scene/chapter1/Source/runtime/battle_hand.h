#pragma once

#include "battle_aim.h"
#include "battle_trail.h"

namespace market::hand {
// The visual hand outlives HUD redraws. Only a successful rules action changes
// the sequence of cards. No animation callback ever modifies the run.
class Hand {
 public:
  void Init(Node* owner) {
    layer_ = Node::create();
    owner->addChild(layer_, 4);
    effects_ = Brush(layer_, 80);
    wakes_ = Brush(layer_, 30);
    arrow_ = Brush(owner, 1);  // Pass behind names, health and shield counters.
  }
  void Clear() {
    Cancel();
    for (auto& c : cards_) c.node->removeFromParent();
    for (auto& f : flights_) f.node->removeFromParent();
    cards_.clear();
    flights_.clear();
    fading_.clear();
    wakes_->clear();
    draw_pulse_ = discard_pulse_ = 0;
    active_ = false;
  }
  void Cancel() {
    pressed_ = hover_ = -1;
    dragging_ = false;
    effects_->clear();
    arrow_->clear();
  }
  void ShowCards(bool on) { layer_->setVisible(on); }
  void ReserveActors(float foot) { ceiling_ = Ceiling(foot); }
  bool Ready() const {
    return active_ && std::all_of(cards_.begin(), cards_.end(),
                                  [](const auto& c) { return c.age >= kDealSeconds; });
  }
  bool Pressed() const { return pressed_ >= 0; }
  int PressIndex() const { return pressed_; }
  bool Dragging() const { return dragging_; }
  Vec2 Pointer() const { return pointer_; }
  bool ReleasedOutside() const {
    return dragging_ && Selectable(pressed_) &&
           SelfRelease(cards_[pressed_].aim, origin_.y, pointer_.y);
  }
  void Begin(int i, Vec2 p) {
    if (i < 0 || i >= int(cards_.size())) return;
    pressed_ = hover_ = i;
    origin_ = pointer_ = p;
    dragging_ = false;
  }
  int Hit(Vec2 point) const {
    int best = -1, depth = -1;
    for (int i = 0; i < int(cards_.size()); ++i) {
      const auto& c = cards_[i];
      if (c.age < kDealSeconds || c.node->getLocalZOrder() <= depth) continue;
      const auto p = c.node->convertToNodeSpace(point);
      if (std::abs(p.x) > 80 || std::abs(p.y) > 108) continue;
      best = i;
      depth = c.node->getLocalZOrder();
    }
    return best;
  }
  bool Selectable(int i) const { return i >= 0 && i < int(cards_.size()) && cards_[i].selectable; }
  void Hover(Vec2 p) {
    pointer_ = p;
    if (Pressed()) {
      if (p.distanceSquared(origin_) > 36) dragging_ = true;
    } else {
      hover_ = Hit(p);
    }
  }
  void Open(const act::Fight& f, int target) {
    if (active_) return;
    active_ = true;
    Deal(f, target, 0, -1);
  }
  void Transition(const Change& plan, const act::Fight& f, act::Action action, int target,
                  bool finished) {
    Cancel();
    if (!active_ || cards_.size() != plan.before.size()) {
      Clear();
      return;
    }
    std::vector<CardView> keep;
    const bool end = action.kind == act::Action::End;
    float pause = 0;
    int order = 0;
    for (int i = 0; i < int(cards_.size()); ++i) {
      auto c = cards_[i];
      if (plan.before[i] == Move::Stay) {
        if (finished)
          c.node->removeFromParent();
        else
          keep.push_back(c);
        continue;
      }
      if (c.age < kDealSeconds) c.pose = Fan(i, int(cards_.size()));
      const bool exhaust = plan.before[i] == Move::Exhaust;
      c.face->setVisible(true);
      c.back->setVisible(false);
      c.node->setVisible(true);
      c.node->setLocalZOrder(50 + order);
      Place(c.node, c.pose);
      const auto kind = exhaust ? FlightKind::Exhaust : end ? FlightKind::Sweep : FlightKind::Play;
      // EndTurn appends cards from the first hand slot to the last.
      const float delay = order * .040f;
      const float duration = kind == FlightKind::Play ? kPlayedSeconds : kDiscardSeconds;
      ++order;
      flights_.push_back({c.node, c.pose, -delay, duration, kind, c.face, c.back});
      if (end) pause = std::max(pause, delay + duration);
    }
    cards_ = std::move(keep);
    if (finished) {
      active_ = false;
      return;
    }
    for (int i = 0; i < int(cards_.size()); ++i) Refresh(cards_[i], f, i, target);
    Deal(f, target, pause, plan.redraw_at);
  }
  // Rules resolve instantly. Delay the displayed counts until each card
  // leaves the draw pile or reaches discard, including a mid-draw reshuffle.
  void UpdatePiles(const act::Fight& f, PileView draw, PileView discard) const {
    int left = int(f.draw.size()), right = int(f.discard.size());
    for (const auto& card : cards_)
      if (card.age < 0) ++left;
    for (const auto& flight : flights_) {
      if (flight.reshuffled) {
        left -= flight.reshuffled;
        if (flight.age < 0) right += flight.reshuffled;
      } else if (flight.kind == FlightKind::Play || flight.kind == FlightKind::Sweep) {
        --right;
      }
    }
    draw.SetCount(left, draw_pulse_);
    discard.SetCount(right, discard_pulse_);
  }
  void Advance(float dt, int selected) {
    effects_->clear();
    arrow_->clear();
    wakes_->clear();
    for (auto it = fading_.begin(); it != fading_.end();) {
      it->age += dt;
      if (it->Expired())
        it = fading_.erase(it);
      else {
        it->Paint(wakes_);
        ++it;
      }
    }
    draw_pulse_ = std::max(0.f, draw_pulse_ - dt * 6);
    discard_pulse_ = std::max(0.f, discard_pulse_ - dt * 5);
    for (auto it = flights_.begin(); it != flights_.end();) {
      it->age += dt;
      Trail({it->start, it->kind, it->age, it->duration, ceiling_, false});
      if (it->age >= it->duration) {
        if (it->kind == FlightKind::Shuffle)
          draw_pulse_ = 1;
        else if (it->kind != FlightKind::Exhaust)
          discard_pulse_ = 1;
        it->node->removeFromParent();
        it = flights_.erase(it);
      } else {
        if (it->age >= 0) Animate(*it);
        ++it;
      }
    }
    for (auto pile : {kDraw, kDiscard}) {
      const float pulse = pile.x == kDraw.x ? draw_pulse_ : discard_pulse_;
      if (pulse <= 0) continue;
      for (int k = 0; k < 6; ++k) {
        auto at = Vec2(pile.x, pile.y) + Vec2::forAngle(k * 1.0472f + .18f) * (43 - 18 * pulse);
        Gem(wakes_, at.x, at.y, 2.2f * pulse, light);
      }
    }
    const int n = int(cards_.size());
    const int focus = hover_ >= 0 ? hover_ : selected;
    for (int i = 0; i < n; ++i) {
      auto& card = cards_[i];
      const bool dealing = card.age < kDealSeconds;
      card.age += dt;
      if (card.age < 0) continue;
      auto dest = Fan(i, n, focus);
      card.node->setVisible(true);
      card.node->setLocalZOrder(dealing ? 31 + i : i == focus ? 45 : i + 1);
      if (dealing) {
        const float t = std::min(1.f, card.age / kDealSeconds);
        if (card.age < dt + .0001f) draw_pulse_ = 1;
        card.pose = DealPose(dest, t, ceiling_);
        card.back->setVisible(t < kDealTurn);
        card.face->setVisible(t >= kDealTurn);
        Trail({dest, FlightKind::Sweep, card.age, kDealSeconds, ceiling_, true});
        Place(card.node, card.pose, Flip(t, kDealTurn));
      } else {
        if (i == focus) dest = Inspect(dest, ceiling_);
        if (i == pressed_ && dragging_) {
          if (card.aim == act::Aim::Enemy) {
            dest.x += std::clamp((pointer_.x - dest.x) * .22f, -18.f, 18.f);
            dest = Inspect({dest.x, 102, .68f, 0}, ceiling_);
          } else if (card.selectable) {
            // Non-targeted cards stay in the user's hand until mouse-up.
            dest = {std::clamp(pointer_.x, 62.f, 898.f), std::clamp(pointer_.y - 16.f, 83.f, 450.f),
                    .68f, std::clamp((pointer_.x - card.pose.x) * .055f, -6.f, 6.f)};
          }
        }
        card.pose = Blend(card.pose, dest, 1 - std::exp(-23.f * dt));
        Place(card.node, card.pose);
      }
      if (i == focus && !dealing) {
        const float x = card.pose.x, y = card.pose.y + 108 * card.pose.scale + 5;
        const auto color = card.playable ? light : Color4F(1.f, .37f, .24f, 1);
        if (i == pressed_ &&
            (ReleasedOutside() || (dragging_ && card.aim == act::Aim::All && pointer_.y >= 165))) {
          for (int corner : {-1, 1}) {
            const Vec2 a(x + corner * 54, y - 7);
            effects_->drawSegment(a, a - Vec2(0, 11), 1.3f, color);
            effects_->drawSegment(a, a - Vec2(corner * 11.f, 0), 1.3f, color);
          }
        }
        Gem(effects_, x, y, 4, color);
        effects_->drawSegment({x - 28, y}, {x - 7, y}, .7f, color);
        effects_->drawSegment({x + 7, y}, {x + 28, y}, .7f, color);
      }
    }
  }
  void Aim(int slot, Vec2 destination, float radius, float seconds, Vec2 meter) {
    arrow_->clear();
    if (!Selectable(slot) || cards_[slot].aim != act::Aim::Enemy) return;
    const auto& pose = cards_[slot].pose;
    const Vec2 start(pose.x, pose.y + 108 * pose.scale + 8);
    if (radius == 0 && pointer_.y < start.y + 6) return;
    EnemyAim(arrow_, start, destination, radius, seconds, meter);
  }

 private:
  struct CardView {
    Node* node;
    Node* back;
    Node* face = nullptr;
    Pose pose = kDraw;
    float age = 0;
    int slot = -1, cost = 0;
    bool playable = false, selectable = false;
    act::Aim aim = act::Aim::None;
    std::string title, description;
  };
  struct Flight {
    Node* node;
    Pose start;
    float age, duration;
    FlightKind kind;
    Node *face, *back;
    int reshuffled = 0;
  };
  void Trail(const Ribbon& trail) {
    trail.Paint(wakes_);
    if (trail.age >= trail.duration && trail.kind != FlightKind::Exhaust) fading_.push_back(trail);
  }
  void Animate(Flight& f) {
    const float t = f.age / f.duration;
    const auto at = Outgoing(f.start, f.kind, t, ceiling_);
    f.node->setVisible(true);
    if (f.kind == FlightKind::Exhaust) {
      for (int i = 0; i < 11; ++i) {
        float x = at.x + 58 * std::sin(i * 17.f) * t;
        float y = at.y + t * (18 + 63 * std::abs(std::cos(i * 5.f)));
        Gem(effects_, x, y, 3.8f * (1 - t), i % 2 ? gold : Color4F(1, .28f, .09f, 1));
      }
      Place(f.node, at);
      return;
    }
    if (f.kind == FlightKind::Shuffle) {
      Place(f.node, at);
      return;
    }
    const float flip = ReturnTurn(f.kind);
    f.face->setVisible(t < flip);
    f.back->setVisible(t >= flip);
    Place(f.node, at, Flip(t, flip));
  }
  void Refresh(CardView& c, const act::Fight& f, int i, int target) {
    const auto& copy = f.hand[i];
    c.aim = act::Def(copy.kind).aim;
    const int cost = act::Cost(f, copy);
    const act::Action action{act::Action::Play, i, c.aim == act::Aim::Enemy ? target : -1};
    const bool selectable = act::CanSelect(f, action);
    const bool playable = act::Legal(f, action);
    if (c.face && c.slot == i && c.cost == cost && c.playable == playable &&
        c.selectable == selectable && c.title == act::Name(copy) &&
        c.description == act::Description(copy))
      return;
    if (c.face) c.face->removeFromParent();
    c.face = Front(c.node, copy, i, cost, playable, selectable);
    c.face->setVisible(!c.back->isVisible());
    c.slot = i;
    c.cost = cost;
    c.playable = playable;
    c.selectable = selectable;
    c.title = act::Name(copy);
    c.description = act::Description(copy);
  }
  void Deal(const act::Fight& f, int target, float pause, int reshuffle) {
    while (cards_.size() < f.hand.size()) {
      const int i = int(cards_.size());
      if (i == reshuffle) {
        auto* back = Node::create();
        layer_->addChild(back);
        for (int card = -1; card <= 1; ++card) {
          auto* sheet = Back(back);
          sheet->setRotation(card * 12.f);
          sheet->setPositionX(card * 19.f);
        }
        back->setVisible(false);
        back->setLocalZOrder(46);
        const int count = int(f.draw.size() + f.hand.size()) - i;
        flights_.push_back(
            {back, kDiscard, -pause, .39f, FlightKind::Shuffle, nullptr, nullptr, count});
        pause += .39f;
      }
      auto* node = Node::create();
      layer_->addChild(node, i + 1);
      node->setVisible(false);
      CardView card{node, Back(node)};
      card.age = -pause;
      Refresh(card, f, i, target);
      cards_.push_back(std::move(card));
      pause += kStagger;
    }
  }
  Node* layer_ = nullptr;
  DrawNode* effects_ = nullptr;
  DrawNode* wakes_ = nullptr;
  float draw_pulse_ = 0, discard_pulse_ = 0;
  DrawNode* arrow_ = nullptr;
  std::vector<CardView> cards_;
  std::vector<Flight> flights_;
  std::vector<Ribbon> fading_;
  int hover_ = -1, pressed_ = -1;
  bool dragging_ = false, active_ = false;
  float ceiling_ = 540;
  Vec2 origin_, pointer_;
};
}  // namespace market::hand
