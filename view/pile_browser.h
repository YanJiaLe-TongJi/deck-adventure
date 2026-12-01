#pragma once
#include <map>
#include <tuple>
#include <vector>

#include "view/adventure_art.h"
#include "view/ui.h"

namespace arena {
enum class Pile { Draw, Discard };

// Only display properties enter this snapshot. Neither card IDs nor pile positions are retained.
using PileFace = std::tuple<std::string, int, int>;  // name, artwork, energy cost
class PileBrowser {
 public:
  template <class Cards, class Describe>
  void Open(cocos2d::Node* scene, Pile pile, const Cards& draw, const Cards& discard,
            Describe describe) {
    auto collect = [&](const Cards& cards) {
      std::map<PileFace, int> counts;
      for (const auto& card : cards) ++counts[describe(card)];
      return List{int(cards.size()), {counts.begin(), counts.end()}};
    };
    draw_ = collect(draw);
    discard_ = collect(discard);
    current_ = pile;
    page_ = 0;
    layer_ = cocos2d::Node::create();
    scene->addChild(layer_, 80);
    Paint();
  }
  bool Visible() const { return layer_ != nullptr; }
  bool ShowingDraw() const { return current_ == Pile::Draw; }
  int Total() const { return Current().total; }
  void Click(cocos2d::Vec2 point) {
    if (back_.containsPoint(point)) Close();
    else if (draw_tab_.containsPoint(point)) Select(Pile::Draw);
    else if (discard_tab_.containsPoint(point)) Select(Pile::Discard);
    else if (prev_.containsPoint(point)) Turn(-1);
    else if (next_.containsPoint(point)) Turn(1);
  }
  void Key(cocos2d::EventKeyboard::KeyCode key) {
    using K = cocos2d::EventKeyboard::KeyCode;
    if (key == K::KEY_ESCAPE) Close();
    else if (key == K::KEY_LEFT_ARROW) Turn(-1);
    else if (key == K::KEY_RIGHT_ARROW) Turn(1);
  }

 private:
  struct List {
    int total = 0;
    std::vector<std::pair<PileFace, int>> faces;
  };
  const List& Current() const { return ShowingDraw() ? draw_ : discard_; }
  int Pages() const { return std::max(1, (int(Current().faces.size()) + 7) / 8); }
  void Close() {
    layer_->removeFromParent();
    layer_ = nullptr;
  }
  void Select(Pile pile) {
    if (pile == current_) return;
    current_ = pile;
    page_ = 0;
    Paint();
  }
  void Turn(int delta) {
    int next = std::clamp(page_ + delta, 0, Pages() - 1);
    if (next == page_) return;
    page_ = next;
    Paint();
  }
  void Paint() {
    using namespace ui;
    layer_->removeAllChildren();
    auto* ink = DrawNode::create();
    layer_->addChild(ink);
    ink->drawSolidRect({0, 0}, {640, 360}, {.03f, .045f, .06f, .82f});
    Panel(ink, 40, 22, 560, 316, 0x20282a, 0xa98b5e);
    auto button = [&](const Rect& rect, const string& name, bool active) {
      Button(layer_, ink, rect, name, active ? 0x554433 : 0x2a3436,
             active ? 0xc19a62 : 0x576260, active ? 0xffdd99 : 0xd8d8c5);
    };
    button(draw_tab_, "抽牌堆  " + std::to_string(draw_.total), ShowingDraw());
    button(discard_tab_, "弃牌堆  " + std::to_string(discard_.total), !ShowingDraw());
    button(back_, "返回战斗  Esc", false);
    Text(layer_, ShowingDraw() ? "按牌名归类 · 展示顺序与实际抽取顺序无关"
                               : "按牌名归类 · 数字表示该牌在弃牌堆中的张数",
         58, 277, 11, 0xc9c3b1);
    const auto& faces = Current().faces;
    if (faces.empty())
      Text(layer_, ShowingDraw() ? "抽牌堆已空" : "弃牌堆已空", 320, 167, 16, 0xb5baae,
           Align::kCenter);
    for (int j = 0; j < 8 && page_ * 8 + j < int(faces.size()); ++j) {
      const auto& [face, count] = faces[page_ * 8 + j];
      const auto& [name, picture, cost] = face;
      int x = 58 + (j % 4) * 132, y = 172 - (j / 4) * 96;
      Panel(ink, x, y, 124, 88, 0x342e2d, 0x877359);
      CardPicture(ink, picture, x + 2, y + 22, 120, 64);
      Panel(ink, x + 4, y + 66, 21, 18, 0x50322d, 0xb98d66);
      Text(layer_, cost == 99 ? "—" : cost < 0 ? "X" : std::to_string(cost), x + 14, y + 75,
           11, 0xffe9c5, Align::kCenter);
      Text(layer_, name, x + 5, y + 11, 11, 0xf2e8cd);
      Text(layer_, "×" + std::to_string(count), x + 119, y + 11, 11, 0xf1bd78, Align::kRight);
    }
    if (Pages() > 1) {
      if (page_ > 0) button(prev_, "上一页", false);
      if (page_ + 1 < Pages()) button(next_, "下一页", false);
      Text(layer_, std::to_string(page_ + 1) + " / " + std::to_string(Pages()), 320, 48, 11,
           0xd8d8c5, Align::kCenter);
    }
  }
  cocos2d::Node* layer_ = nullptr;
  List draw_, discard_;
  Pile current_ = Pile::Draw;
  int page_ = 0;
  const cocos2d::Rect draw_tab_{56, 294, 106, 29}, discard_tab_{168, 294, 106, 29},
      back_{477, 296, 106, 25}, prev_{201, 36, 78, 24}, next_{361, 36, 78, 24};
};
}  // namespace arena
