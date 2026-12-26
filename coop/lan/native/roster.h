#pragma once

#include <array>
#include "bridge.h"

// The visible row and the host's offline-player shortcut have the same bounds.
namespace lan {
class Roster {
 public:
  explicit Roster(cocos2d::Scene* parent) {
    root_ = cocos2d::Node::create();
    parent->addChild(root_, 13);
  }
  void Show(bool visible) { root_->setVisible(visible); }
  bool Visible() const { return root_->isVisible(); }
  static cocos2d::Rect Slot(int id) { return {10, 507.f - id * 29.f, 182, 25}; }
  void Draw(const std::string& notice) {
    using namespace cocos2d;
    using namespace market::hand;
    root_->removeAllChildren();
    auto* b = Brush(root_);
    for (int i = 0; room.battle && i < int(room.people.size()); ++i) {
      const auto& p = room.people[i];
      const auto box = Slot(i);
      const float x = box.getMinX(), y = box.getMinY(), cy = y + 12.5f;
      const bool local = i == room.seat;
      const bool offer = room.CanCover(i);
      const Color3B tint = Palette(i);
      const Color4F edge = local || offer ? Color4F(tint) : Color4F(.10f,.11f,.13f,.94f);
      const Color4F body = offer ? Color4F(.33f,.14f,.08f,1) :
                           local ? Color4F(.065f,.195f,.20f,.95f) : Color4F(.058f,.074f,.094f,.93f);
      Cut(b,x,y-1,182,25,5,Color4F(.02f,.016f,.02f,.50f));
      Cut(b,x,y,182,25,5,edge);
      Cut(b,x+1,y+1,180,23,4,body);
      Cut(b,x+3,y+3,26,19,3,Color4F(tint));
      Print(root_, "P" + std::to_string(i + 1), 11, {x+16,cy},23,{20,26,30});
      if (i == room.host) {
        const auto crown = Color4F(1.f,.82f,.43f,1.f);
        const auto a=x+38;
        b->drawSolidRect({a-4,cy-3},{a+4,cy},crown);
        b->drawTriangle({a-5,cy+3.8f},{a-4,cy-2},{a-1,cy-1},crown);
        b->drawTriangle({a-3,cy-1},{a,cy+4.8f},{a+3,cy-1},crown);
        b->drawTriangle({a+1,cy-1},{a+4,cy-2},{a+5,cy+3.8f},crown);
        b->drawSegment({a-3,cy-5},{a+3,cy-5},.55f,crown);
      }
      const auto left = x + (i == room.host ? 46.f : 34.f);
      const auto name = (local ? "我 · " : "") + ShortName(p.name);
      Print(root_, name, 11.5f, {left,cy}, x+98-left, local ? tint : cream, 0);
      if (!p.online || p.down) {
        Print(root_, !p.online ? offer ? "代打一步" : "离线" : "已倒地",11,
              {x+140,cy},72,offer ? ochre : Color3B(197,177,167));
        continue;
      }
      const float hx=x+105;
      const Color4F red(.94f,.34f,.28f,1.f);
      b->drawSolidCircle({hx-2,cy+1.5f},2.55f,0,12,red);
      b->drawSolidCircle({hx+2,cy+1.5f},2.55f,0,12,red);
      b->drawTriangle({hx-4.5f,cy+1.5f},{hx,cy-4.5f},{hx+4.5f,cy+1.5f},red);
      Print(root_, std::to_string(p.hp), 11.5f, {hx+16,cy},21,cream);
      if (p.ended) {
        Print(root_, "已结束",10.5f,{x+156,cy},43,{153,215,197});
      } else if (p.block) {
        const auto bx = x+136;
        Vec2 shield[]{{bx-4,cy+4},{bx+4,cy+4},{bx+3,cy-2},{bx,cy-5},{bx-3,cy-2}};
        b->drawSolidPoly(shield,5,Color4F(.47f,.77f,.97f,1));
        Print(root_,std::to_string(p.block),10.5f,{bx+13,cy},16,{175,222,255});
        Energy(b,x+163,cy,p.energy);
      } else {
        Energy(b,x+154,cy,p.energy);
      }
    }
    if (!notice.empty()) {
      Cut(b,205,458,310,25,5,ink);
      Print(root_,notice,12,{360,471},300,ochre);
    }
  }

 private:
  static cocos2d::Color3B Palette(int id) {
    static const std::array<cocos2d::Color3B,4> colors{
      {{255,209,112},{120,201,255},{255,132,127},{200,159,255}}};
    return colors.at(id);
  }
  static std::string ShortName(const std::string& s) {
    size_t i=0;
    for (int n=0; i<s.size() && n<4; ++n) {
      ++i;
      while (i<s.size() && (s[i] & 0xc0) == 0x80) ++i;
    }
    return i<s.size() ? s.substr(0,i)+"…" : s;
  }
  void Energy(cocos2d::DrawNode* b, float x, float y, int amount) {
    using namespace market::hand;
    b->drawTriangle({x-4,y-1},{x+1,y+6},{x+1,y-1},light);
    b->drawTriangle({x-1,y+1},{x+4,y+1},{x-1,y-6},gold);
    Print(root_,std::to_string(amount),11.5f,{x+10,y},14,ochre);
  }
  cocos2d::Node* root_;
};
}  // namespace lan
