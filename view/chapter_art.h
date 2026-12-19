#pragma once
#include "chapter/model.h"
#include "view/ui_geometry.h"

namespace arena {
void RoomIcon(cocos2d::DrawNode*, act::Room, int center_x, int center_y, int scale,
              unsigned int tint);
}  // namespace arena
