#pragma once

// Included after lan_encounter.h. This layer has no input handlers, timers or
// game commands. A card starts to resolve only on the room owner's receipt.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "json/document.h"

namespace lan {
class Ribbon final {
  using Node = cocos2d::Node;
  using Pen = cocos2d::DrawNode;
  using Point = cocos2d::Vec2;
  using Color = cocos2d::Color4F;
  using Ink = cocos2d::Color3B;
  using Value = rapidjson::Value;
  using Pose = market::hand::Pose;
  static constexpr int kCount = 8;
  static constexpr float kLeave = .225f;

  struct Card {
    int id = 0, seat = 0, cost = 0, target = -1;
    act::Copy copy{};
  };
  struct Tile {
    int id, cost;
    Node* face;
    float depth, start, goal, time, age;
    void MoveTo(float slot) {
      if (goal == slot) return;
      start = depth;
      goal = slot;
      time = 0;
    }
  };
  struct Outgoing {
    Node* face;
    bool ok;
    float age = 0;
  };

 public:
  explicit Ribbon(cocos2d::Scene* scene) {
    layer_ = Node::create();
    // Below the original hand, arrow, aim targets, enemy vitals and popovers.
    scene->addChild(layer_, 11);
    flare_ = market::hand::Brush(layer_, 0);
    sparks_ = market::hand::Brush(layer_, 32);
    layer_->setCameraMask(market::kUI, true);
    layer_->setVisible(false);
  }

  void Sync(const Value& game) {
    if (!game.IsObject()) return;
    const Value* list = game.HasMember("queue") && game["queue"].IsArray()
                            ? &game["queue"] : nullptr;
    const Value* receipt = game.HasMember("resolved") && game["resolved"].IsObject()
                               ? &game["resolved"] : nullptr;
    Card solved;
    const bool has_result = receipt && Read(*receipt, solved) &&
                            receipt->HasMember("ok") && (*receipt)["ok"].IsBool();
    if (has_result && solved.id > seen_) {
      seen_ = solved.id;
      if (primed_) {
        // Short-lived entries may resolve between two network polls.
        auto found = Find(solved.id);
        auto* face = found != waiting_.end() ? found->face : Build(solved);
        if (found != waiting_.end()) waiting_.erase(found);
        face->setLocalZOrder(25);
        face->setVisible(true);
        face->setColor(Ink::WHITE);
        leaving_.push_back({face, (*receipt)["ok"].GetBool()});
      }
    }
    primed_ = true;

    std::vector<Tile> ordered;
    ordered.reserve(kCount);
    int added = 0;
    const auto count = list ? list->Size() : 0u;
    for (unsigned i = 0; i < count && ordered.size() < kCount; ++i) {
      Card card;
      if (!Read((*list)[i], card) || card.id <= seen_) continue;
      const int slot = static_cast<int>(ordered.size());
      auto found = Find(card.id);
      if (found == waiting_.end()) {
        // Stagger a burst of several arriving clients even if one packet
        // brought all eight. Normal pushes never restart an existing tween.
        ordered.push_back({card.id, card.cost, Build(card), float(slot), float(slot), float(slot),
                           1, -.031f * added++});
      } else {
        if (found->cost != card.cost) {
          // Playing one card can alter the cost of the following cards.
          // Retain their animation age and slot throughout that change.
          found->face->removeFromParent();
          found->face = Build(card);
          found->cost = card.cost;
        }
        found->MoveTo(float(slot));
        ordered.push_back(*found);
        waiting_.erase(found);
      }
      ordered.back().face->setLocalZOrder(16 - slot);
    }
    // Pruned, disconnected and skipped entries must not invent a local play.
    for (auto& old : waiting_) old.face->removeFromParent();
    waiting_.swap(ordered);
    if (count > kCount) {
      if (!overflow_)
        overflow_ = market::hand::Print(layer_, "", 12, {}, 35, market::hand::ochre);
      overflow_->setString("+" + std::to_string(count - kCount));
      overflow_->setVisible(true);
    } else if (overflow_) {
      overflow_->setVisible(false);
    }
  }

  void Advance(float dt, bool visible) {
    dt = std::clamp(dt, 0.f, .1f);
    layer_->setVisible(visible && (!waiting_.empty() || !leaving_.empty()));
    flare_->clear();
    sparks_->clear();
    if (waiting_.empty() && leaving_.empty()) return;
    Layout();
    if (overflow_ && overflow_->isVisible()) {
      const auto& tail = path_.back();
      const Point at(tail.x + tail.scale * 80 + 23, tail.y + tail.scale * 71);
      market::hand::Cut(flare_, at.x - 17, at.y - 10, 34, 20, 5, market::hand::ink);
      overflow_->setPosition(at);
    }
    clock_ += dt;
    for (auto& tile : waiting_) {
      tile.time += dt;
      tile.age += dt;
      tile.face->setVisible(tile.age > 0);
      if (tile.age <= 0) continue;
      const float slide = market::hand::Smooth((tile.time - .135f) / .172f);
      tile.depth = tile.start + (tile.goal - tile.start) * slide;
      auto p = At(tile.depth);
      const float entry = market::hand::Unit(tile.age / .18f);
      const float approach = 1 - market::hand::Smooth(entry);
      // The far edge stays visible as a newly admitted card comes forward.
      // Keep the entire entrance on the same optical axis as the front card.
      p.y += 22.f * p.scale * approach;
      p.scale *= 1 - .16f * approach;
      const float opacity = market::hand::Unit(entry * 2.1f);
      market::hand::Place(tile.face, p);
      tile.face->setOpacity(static_cast<GLubyte>(255 * opacity));
      const auto shade = static_cast<GLubyte>(255 - 9 * tile.depth);
      tile.face->setColor({shade, shade, shade});
      if (tile.goal == 0 && tile.depth < .25f)
        Focus(p, opacity * (1 - tile.depth * 4));
    }
    for (auto& flight : leaving_) Animate(flight, dt);
    leaving_.erase(std::remove_if(leaving_.begin(), leaving_.end(), [](const auto& flight) {
      if (flight.age < kLeave) return false;
      flight.face->removeFromParent();
      return true;
    }), leaving_.end());
  }

 private:
  std::vector<Tile>::iterator Find(int id) {
    return std::find_if(waiting_.begin(), waiting_.end(), [id](const Tile& t) { return t.id == id; });
  }

  static bool Read(const Value& v, Card& c) {
    if (!v.IsObject()) return false;
    for (auto key : {"id", "seat", "kind", "target", "cost"})
      if (!v.HasMember(key) || !v[key].IsInt()) return false;
    c.id = v["id"].GetInt();
    c.seat = v["seat"].GetInt();
    c.target = v["target"].GetInt();
    c.cost = v["cost"].GetInt();
    const int kind = v["kind"].GetInt();
    if (c.id < 0 || c.seat < 0 || c.seat > 3 || kind < 0 || kind >= int(act::Card::Count) ||
        c.target < -1 || c.target > 64 || !v.HasMember("upgraded") || !v["upgraded"].IsBool())
      return false;
    c.copy = {act::Card(kind), v["upgraded"].GetBool()};
    return true;
  }

  // Centre all faces, including during entry, advance and exit. Expose the
  // top of the next real card, with inverse-depth scaling towards the horizon.
  void Layout() {
    const float center = market::kWidth * .5f;
    constexpr float near_scale = .70f, front_y = 300.f;
    float edge = front_y + near_scale * 108.f;
    for (int i = 0; i < kCount; ++i) {
      const float scale = near_scale / (1 + .35f * i);
      if (i) edge += 47.5f * scale;
      path_[i] = {center, edge - 108.f * scale, scale, 0.f};
    }
  }
  Pose At(float depth) const {
    const int left = std::clamp(int(depth), 0, kCount - 2);
    const auto& a = path_[left];
    const auto& b = path_[left + 1];
    const float t = depth - left;
    return {market::kWidth * .5f, a.y + t * (b.y - a.y), a.scale + t * (b.scale - a.scale), 0};
  }

  Node* Build(const Card& card) {
    using namespace market::hand;
    static const Ink seats[] = {{255, 209, 112}, {120, 201, 255},
                                 {255, 132, 127}, {200, 159, 255}};
    const auto seat = Color(seats[card.seat]);
    auto* face = Node::create();
    face->setCascadeOpacityEnabled(true);
    face->setCascadeColorEnabled(true);
    layer_->addChild(face, 1);
    // Same illustration, text and typography as the hand. The seat is visible
    // on the exposed corner. Cost and target replace the keyboard shortcut.
    auto* original = Front(face, card.copy, 0, card.cost, true, true);
    original->setCascadeOpacityEnabled(true);
    original->setCascadeColorEnabled(true);
    auto* band = Brush(face, 2);
    Disk(band, {-63,86}, 21.5f, ink);
    Disk(band, {-63,86}, 18.5f, seat);
    Print(face, "P" + std::to_string(card.seat + 1), 21, {-63,87}, 34, {21,25,30});
    const auto aim = act::Def(card.copy.kind).aim;
    const std::string effect = card.target >= 0 ? "目标 " + std::to_string(card.target + 1)
                               : aim == act::Aim::All ? "全体" : "自身";
    const auto cost = card.cost < 0 ? "X" : std::to_string(card.cost);
    Cut(band,-59,-108,118,26,6,ink);
    Print(face, cost + "费 · " + effect, 16, {0,-95}, 111, ochre);
    face->setCameraMask(market::kUI, true);
    return face;
  }

  void Focus(Pose p, float alpha) {
    using namespace market::hand;
    const float pulse = (.8f + .2f * std::cos(clock_ * 5.f)) * alpha;
    for (float side : {-1.f, 1.f}) {
      const float x = p.x + side * p.scale * (91 + 3 * pulse);
      Gem(flare_, x, p.y, 6*p.scale, {1,.70f,.23f,pulse});
      Gem(flare_, x, p.y, 3*p.scale, {1,1,.73f,pulse});
    }
  }

  void Animate(Outgoing& card, float dt) {
    using namespace market::hand;
    card.age += dt;
    const float t = Unit(card.age / kLeave);
    const float fade = 1 - Smooth((t - .2f) / .76f);
    auto p = At(0);
    // A short stationary dissolve on the hit, then the next card moves
    // forward from depth. Never sweep the queued card sideways over a player.
    const float beat = std::sin(Unit(t / .8f) * 3.141593f);
    p.scale *= card.ok ? 1 + .042f * beat : 1 - .14f*t;
    Place(card.face, p);
    card.face->setOpacity(static_cast<GLubyte>(255 * fade));
    const Point origin(p.x, p.y);
    if (card.ok) {
      for (float side : {-1.f,1.f}) {
        const auto at = origin + Point(side * (89 + 18*t) * p.scale, 0);
        Gem(sparks_, at.x, at.y, (5 + beat * 4) * p.scale, {1,.76f,.31f,fade});
        Gem(sparks_, at.x, at.y, 3 * p.scale, {1,1,.84f,fade});
      }
    } else {
      for (float s : {-1.f,1.f}) {
        const Point d(s * 38 * p.scale, 38 * p.scale);
        sparks_->drawSegment(origin - d, origin + d, 5.2f, {.22f,.02f,.034f,fade});
        sparks_->drawSegment(origin - d, origin + d, 3.f, {1,.26f,.21f,fade});
      }
    }
  }

  Node* layer_;
  cocos2d::Label* overflow_ = nullptr;
  std::array<Pose, kCount> path_{};
  Pen* flare_;
  Pen* sparks_;
  float clock_ = 0;
  bool primed_ = false;
  int seen_ = -1;
  std::vector<Tile> waiting_;
  std::vector<Outgoing> leaving_;
};
}  // namespace lan
