#pragma once
#include <algorithm>
#include <vector>

#include "view/adventure_art.h"
#include "view/ui.h"

namespace arena {
enum class Pile { Draw, Discard, Deck };

struct PileFace {
  int acquired, picture, cost;
  std::string name, type, rules;
  unsigned rim;
};
class PileBrowser {
 public:
  template <class Cards, class Describe>
  void Open(cocos2d::Node* scene, Pile pile, const Cards& draw, const Cards& discard,
            Describe describe) {
    auto collect = [&](const Cards& cards) {
      List faces;
      faces.reserve(cards.size());
      for (const auto& card : cards) faces.push_back(describe(card));
      return faces;
    };
    draw_ = collect(draw);
    std::sort(draw_.begin(), draw_.end(),
              [](const PileFace& a, const PileFace& b) { return a.acquired < b.acquired; });
    discard_ = collect(discard);  // Combat appends these in discard order.
    current_ = pile;
    page_ = 0;
    layer_ = cocos2d::Node::create();
    scene->addChild(layer_, 80);
    Paint();
  }
  bool Visible() const { return layer_ != nullptr; }
  bool ShowingDeck() const { return current_ == Pile::Deck; }
  bool ShowingDraw() const { return current_ == Pile::Draw; }
  int Total() const { return int(Current().size()); }
  void Click(cocos2d::Vec2 point) {
    if (back_.containsPoint(point))
      Close();
    else if (!ShowingDeck() && draw_tab_.containsPoint(point))
      Select(Pile::Draw);
    else if (!ShowingDeck() && discard_tab_.containsPoint(point))
      Select(Pile::Discard);
    else if (prev_.containsPoint(point))
      Turn(-1);
    else if (next_.containsPoint(point))
      Turn(1);
  }
  void Key(cocos2d::EventKeyboard::KeyCode key) {
    using K = cocos2d::EventKeyboard::KeyCode;
    if (key == K::KEY_ESCAPE || (ShowingDeck() && key == K::KEY_D))
      Close();
    else if (key == K::KEY_LEFT_ARROW)
      Turn(-1);
    else if (key == K::KEY_RIGHT_ARROW)
      Turn(1);
  }

 private:
  using List = std::vector<PileFace>;
  static constexpr int columns = 5, per_page = columns * 2;
  const List& Current() const { return current_ == Pile::Discard ? discard_ : draw_; }
  int Pages() const { return std::max(1, (Total() + per_page - 1) / per_page); }

  void Card(cocos2d::DrawNode*& ink, const PileFace& face, int x, int y) {
    using namespace ui;
    constexpr int width = 104, height = 132;
    Panel(ink, x + 2, y - 2, width, height, 0x151419, 0x151419);
    Panel(ink, x, y, width, height, 0x393431, face.rim);
    Panel(ink, x + 3, y + 3, width - 6, height - 6, 0x393431, 0x655a4a);
    CardPicture(ink, face.picture, x + 5, y + 55, width - 10, 57);
    Panel(ink, x + 2, y + 112, width - 4, 17, 0x513a36, face.rim);
    Text(layer_, face.name, x + 56, y + 121, 11, 0xffedd0, Align::kCenter);
    ink->drawSolidCircle({float(x + 6), float(y + 124)}, 10, 0, 8,
                         cocos2d::Color4F(.91f, .71f, .39f, 1));
    ink->drawSolidCircle({float(x + 6), float(y + 124)}, 8, 0, 8,
                         cocos2d::Color4F(.40f, .22f, .15f, 1));
    Text(layer_,
         face.cost == 99 ? "—"
         : face.cost < 0 ? "X"
                         : std::to_string(face.cost),
         x + 6, y + 124, 11, 0xffebbe, Align::kCenter);
    Box(ink, x + 4, y + 54, width - 8, 2, face.rim);
    const int label_width = face.type.size() > 6 ? 52 : 30;
    Panel(ink, x + (width - label_width) / 2, y + 48, label_width, 13, 0x453f39, face.rim);
    Text(layer_, face.type, x + width / 2, y + 55, 9, 0xf6dfb9, Align::kCenter);
    auto lines = Wrapped(face.rules, width - 12, 9);
    int baseline = y + 25 + 6 * (int(lines.size()) - 1);
    for (const auto& line : lines) {
      Text(layer_, line, x + width / 2, baseline, 9, 0xf2e7cf, Align::kCenter);
      baseline -= 12;
    }
  }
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
    ink->drawSolidRect({0, 0}, {640, 360}, {.03f, .045f, .06f, .91f});
    auto button = [&](const Rect& rect, const string& name, bool active) {
      Button(layer_, ink, rect, name, active ? 0x554433 : 0x2a3436, active ? 0xc19a62 : 0x576260,
             active ? 0xffdd99 : 0xd8d8c5);
    };
    if (ShowingDeck()) {
      Text(layer_, "卡组  " + std::to_string(draw_.size()), 35, 312, 17, 0xffdd99);
    } else {
      button(draw_tab_, "抽牌堆  " + std::to_string(draw_.size()), ShowingDraw());
      button(discard_tab_, "弃牌堆  " + std::to_string(discard_.size()), !ShowingDraw());
    }
    button(back_, "返回战斗  Esc", false);
    const auto& faces = Current();
    for (int i = 0; i < per_page && page_ * per_page + i < Total(); ++i)
      Card(ink, faces[page_ * per_page + i], 31 + (i % columns) * 119, 159 - (i / columns) * 138);
    if (Pages() > 1) {
      if (page_ > 0) button(prev_, "上一页", false);
      if (page_ + 1 < Pages()) button(next_, "下一页", false);
      Text(layer_, std::to_string(page_ + 1) + " / " + std::to_string(Pages()), 320, 10, 10,
           0xd8d8c5, Align::kCenter);
    }
  }
  cocos2d::Node* layer_ = nullptr;
  List draw_, discard_;
  Pile current_ = Pile::Draw;
  int page_ = 0;
  const cocos2d::Rect draw_tab_{56, 294, 106, 29}, discard_tab_{168, 294, 106, 29},
      back_{477, 296, 106, 25}, prev_{201, 1, 78, 17}, next_{361, 1, 78, 17};
};
}  // namespace arena
