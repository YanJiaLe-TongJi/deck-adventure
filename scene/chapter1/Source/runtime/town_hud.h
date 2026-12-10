#pragma once

#include "core/exploration/exploration.h"
#include "market_render.h"

namespace market {
inline const char* AlertName(exploration::OvertimeLevel tier) {
  using T = exploration::OvertimeLevel;
  switch (tier) {
    case T::kTier1Alert:
      return "一级 · 北关增援";
    case T::kTier2Lockdown:
      return "二级 · 全镇戒严";
    case T::kTier3BossChase:
      return "三级 · 督军追击";
    default:
      return "未触发";
  }
}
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
}  // namespace market
