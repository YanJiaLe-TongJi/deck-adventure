#pragma once
#include "chapter_nav.h"

namespace market {
inline Label* PlaceLabel(Node* owner, const std::string& text, float size, Vec2 position,
                         Vec2 anchor = {0, .5f}, Color3B color = Color3B(236, 226, 204)) {
  auto* label = Label::createWithSystemFont(text, "Microsoft YaHei", size);
  label->setAnchorPoint(anchor);
  label->setPosition(position);
  label->setColor(color);
  label->enableOutline(Color4B(22, 25, 30, 230), 1);
  owner->addChild(label, 2);
  return label;
}
class Overview {
 public:
  Overview(Node* parent, const Chapter& chapter) : chapter_(chapter) {
    root_ = Node::create();
    parent->addChild(root_, 21);
    paper_ = DrawNode::create();
    root_->addChild(paper_);
    paper_->drawSolidRect({0, 0}, {960, 540}, Color4F(.043f, .061f, .087f, .98f));
    auto* picture = Sprite::createWithTexture(PixelTexture("overview"));
    picture->setAnchorPoint(Vec2::ZERO);
    picture->setPosition(14, 30);
    picture->setScaleX(693.f / picture->getContentSize().width);
    picture->setScaleY(462.f / picture->getContentSize().height);
    root_->addChild(picture);
    lines_ = DrawNode::create();
    root_->addChild(lines_, 1);
    labels_ = Node::create();
    root_->addChild(labels_, 3);
    PlaceLabel(root_, "第一章　沦陷的河谷镇", 22, {22, 515});
    PlaceLabel(root_, "M   返回探索", 13, {738, 39});
    root_->setCameraMask(kUI, true);
    root_->setVisible(false);
  }
  bool Visible() const { return root_->isVisible(); }
  void Close() { root_->setVisible(false); }
  void Open(const Place& place) {
    root_->setVisible(true);
    lines_->clear();
    labels_->removeAllChildren();
    choices_.clear();
    pins_.clear();
    auto mapPoint = [](Vec2 pin) {
      return Vec2(14 + 693 * pin.x / 1536.f, 30 + 462 * (1 - pin.y / 1024.f));
    };
    auto adjacent = [&](const std::string& key) {
      return std::any_of(place.exits.begin(), place.exits.end(),
                         [&](const Passage& p) { return p.to == key; });
    };
    for (const auto& e : chapter_.roads) {
      bool active = e.a == place.id || e.b == place.id;
      for (size_t i = 1; i < e.line.size(); ++i)
        lines_->drawSegment(mapPoint(e.line[i - 1]), mapPoint(e.line[i]), active ? 1.15f : .57f,
                            active ? Color4F(.98f, .72f, .33f, .90f) : Color4F(.81f, .78f, .67f, .32f));
    }
    for (const auto& key : chapter_.order) {
      const auto& n = chapter_.places.at(key);
      Vec2 pos = mapPoint(n.pin);
      bool here = key == place.id, is_neighbor = adjacent(key);
      lines_->drawDot(pos, here ? 6.4f : (is_neighbor ? 4.9f : 3.8f), Color4F(.08f, .1f, .12f, .98f));
      lines_->drawDot(pos, here ? 4.8f : (is_neighbor ? 3.55f : 2.2f),
                      here          ? Color4F(1, .76f, .39f, 1)
                      : is_neighbor ? Color4F(.81f, .93f, .83f, 1)
                                    : Color4F(.70f, .73f, .72f, .96f));
      if (is_neighbor) pins_.push_back({key, pos});
    }
    PlaceLabel(labels_, "当前位置", 12, {736, 449}, Vec2(0, .5f), Color3B(181, 160, 119));
    PlaceLabel(labels_, place.name, 21, {736, 416});
    PlaceLabel(labels_, "相邻地点", 14, {736, 333});
    PlaceLabel(labels_, "点地点可沿路前往", 11, {736, 310}, Vec2(0, .5f), Color3B(182, 192, 191));
    float y = 266;
    for (const auto& e : place.exits) {
      Rect rect(732, y - 16, 209, 33);
      choices_.emplace_back(e.to, rect);
      lines_->drawSolidRect({732, y - 16}, {938, y + 16}, Color4F(.12f, .16f, .18f, .99f));
      PlaceLabel(labels_, chapter_.places.at(e.to).name, 15, {745, y});
      y -= 41;
    }
    labels_->setCameraMask(kUI, true);
  }
  std::string Hit(Vec2 p) const {
    for (const auto& c : choices_)
      if (c.second.containsPoint(p)) return c.first;
    for (const auto& c : pins_)
      if (c.second.distanceSquared(p) < 110) return c.first;
    if (Rect(724, 13, 203, 51).containsPoint(p)) return "@close";
    return "";
  }

 private:
  const Chapter& chapter_;
  Node *root_ = nullptr, *labels_ = nullptr;
  DrawNode *paper_ = nullptr, *lines_ = nullptr;
  std::vector<std::pair<std::string, Rect>> choices_;
  std::vector<std::pair<std::string, Vec2>> pins_;
};
}  // namespace market
