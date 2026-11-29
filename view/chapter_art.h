#pragma once
#include "chapter/model.h"
#include "view/pixel_art.h"

namespace arena {
void ChapterLandscape(cocos2d::DrawNode*, int x, int y, int w, int h, act::Region);
void IroncladArt(cocos2d::DrawNode*, int center, int ground, int scale);
void MonsterArt(cocos2d::DrawNode*, const act::Monster&, int center, int ground, int scale);
void RoomIcon(cocos2d::DrawNode*, act::Room, int center_x, int center_y, int scale,
              unsigned int tint);
}  // namespace arena
