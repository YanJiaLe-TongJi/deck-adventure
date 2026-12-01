#pragma once
#include "view/pixel_art.h"

namespace arena {
enum class HudIcon { Heart, Coin, Bottle, Map, Deck, Gear };
inline void CombatIcon(cocos2d::DrawNode* pen, HudIcon icon, int x, int y, unsigned light,
                       unsigned shade) {
  // Two-tone pixel silhouettes, anchored at the bottom left.
  static constexpr const char* glyphs[][11] = {
      {"...........", ".sss...sss.", "sllls.sllls", "slllsllllls", "sllllllllls", ".sllllllls.",
       "..sllllls..", "...sllls...", "....sls....", ".....s.....", "..........."},
      {"...sssss...", "..sllllls..", ".sllllllls.", "slllsssllls", "sllsllsllls", "slllslsllls",
       "sllsllsllls", "slllsssllls", ".sllllllls.", "..sllllls..", "...sssss..."},
      {"...sssss...", "...sllls...", "....sls....", "....sls....", "...sllls...", "..sllllls..",
       ".sllllllls.", ".sllllllls.", ".sllllllls.", "..sssssss..", "..........."},
      {"...ssssssss", "..sllllllls", "..sllssllss", "..slllllls.", "..sllsllls.", ".sllsllls..",
       ".slllssls..", ".sllsllls..", "sllllllls..", "slllllls...", ".sssssss..."},
      {"....ssssss.", "...slllllls", "..sllllllls", ".slllssllls", "slllssllls.", "sllllllls.s",
       ".sllllls.ss", "..sssss.ssl", "...slllsls.", "....sssls..", ".....sss..."},
      {"....sss....", ".ss.sls.ss.", ".sllllllls.", "..sllllls..", "ssllsssllss", "sllls.sllls",
       "ssllsssllss", "..sllllls..", ".sllllllls.", ".ss.sls.ss.", "....sss...."}};
  for (int row = 0; row < 11; ++row)
    for (int col = 0; col < 11; ++col) {
      char c = glyphs[int(icon)][row][col];
      if (c == 'l' || c == 's')
        Box(pen, x + 1.5f * col, y + 1.5f * (10 - row), 1.5f, 1.5f, c == 'l' ? light : shade);
    }
}
}  // namespace arena
