#ifndef DECK_VIEW_PIXEL_ART_H_
#define DECK_VIEW_PIXEL_ART_H_

#include "cocos2d.h"

namespace arena {
enum class Icon { kStrike, kGuard, kPoison };
cocos2d::Color3B Ink(unsigned int rgb);
void Box(cocos2d::DrawNode* canvas, float x, float y, float w, float h,
         unsigned int rgb);
void DrawStage(cocos2d::DrawNode* canvas);
void DrawFighter(cocos2d::DrawNode* canvas, bool enemy, int x, int y);
void DrawIcon(cocos2d::DrawNode* canvas, Icon icon, int x, int y, int scale);
}  // namespace arena

#endif  // DECK_VIEW_PIXEL_ART_H_
