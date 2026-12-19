#pragma once

#include "cocos2d.h"

namespace arena {
cocos2d::Color3B Ink(unsigned rgb);
void Box(cocos2d::DrawNode* pen, float x, float y, float w, float h, unsigned rgb);
void RoundRect(cocos2d::DrawNode* pen, float x, float y, float w, float h, float radius,
               cocos2d::Color4F color);
void Medallion(cocos2d::DrawNode* pen, float x, float y, float radius, unsigned color);
}  // namespace arena
