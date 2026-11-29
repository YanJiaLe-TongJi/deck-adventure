#include "view/pixel_art.h"

#include <array>
#include <string_view>

namespace arena {
cocos2d::Color3B Ink(unsigned int rgb) {
  return cocos2d::Color3B(static_cast<unsigned char>(rgb >> 16),
                         static_cast<unsigned char>(rgb >> 8),
                         static_cast<unsigned char>(rgb));
}

void Box(cocos2d::DrawNode* canvas, float x, float y, float w, float h,
         unsigned int rgb) {
  if (w <= 0 || h <= 0) return;
  const auto color = Ink(rgb);
  canvas->drawSolidRect({x, y}, {x + w, y + h},
                        cocos2d::Color4F(color.r / 255.f, color.g / 255.f,
                                         color.b / 255.f, 1.f));
}

namespace {
using Colors = std::array<unsigned int, 10>;

// Rows are stored top to bottom; (x,y) anchors the sprite to the floor.
template <size_t N>
void Stamp(cocos2d::DrawNode* c, int x, int y, int scale,
           const std::array<std::string_view, N>& rows, const Colors& colors) {
  for (size_t row = 0; row < N; ++row) {
    const auto line = rows[row];
    for (size_t i = 0; i < line.size();) {
      const char value = line[i];
      size_t end = i + 1;
      while (end < line.size() && line[end] == value) ++end;
      if (value >= '0' && value <= '9') {
        Box(c, x + static_cast<int>(i) * scale,
            y + static_cast<int>(N - row - 1) * scale,
            static_cast<int>(end - i) * scale, scale, colors[value - '0']);
      }
      i = end;
    }
  }
}

constexpr Colors kTraveler = {0x131d28, 0x233c4c, 0x36616c, 0x53978c,
                              0x8bcaac, 0xcdd1ab, 0xaa634e, 0xebad7c,
                              0xe4ddb6, 0x694c51};
constexpr std::array<std::string_view, 25> kScout = {
  "........11111.........", ".......1334311........", "......133443211.......",
  ".....12344333211......", ".....13332111221......", ".....13217770121......",
  ".....1221767011.......", "......11166711........", ".....133141111......8.",
  "....12334332111....85.", "....121243321111..85..", "...1211244321167185...",
  "...121223332106785....", "..121222313211.96.....", "..11223333321..9......",
  ".1112221222221........", ".1122311223221........", "112231122222211.......",
  "111111111111111.......", "....1991.1191.........", "....1991..191.........",
  "...11991..1991........", "...10991..1091........", "..110001..10011.......",
  "..111111..11111......."};
constexpr Colors kStone = {0x211d2b, 0x3a3040, 0x5e4150, 0x846055,
                           0xaa7960, 0xd69d69, 0xf8c97d, 0xe18b70,
                           0xffdfa1, 0x79566a};
constexpr std::array<std::string_view, 25> kSentinel = {
  "..........1111111.........", ".........123445431........",
  ".......112344544321.......", "......12334544443221......",
  "......13333222233321......", "......12211888112221......",
  ".......1231777113221......", "...11111233222333211111...",
  "..1234433211111122344321..", ".123454333324432233344321.",
  ".134434233344443332344321.", ".123322213345543311223321.",
  "11233211123354322111224311", "1234321.123343321..1234421",
  "1344321..12333221..1234321", "1233221..12222211..1233211",
  "112211..1223333211..112211", ".1111..123344433221..1111.",
  ".......122333322221.......", ".......123321123321.......",
  "......1233321.123321......", "......1233211.123321......",
  ".....1233321..1233321.....", "....12333321..12333321....",
  "....11111111..11111111...."};
constexpr Colors kIcons = {0x1e2730, 0x614d48, 0xb78158, 0xe8ae74,
                           0xffdea4, 0x538c8e, 0x9ae0c0, 0x567b65,
                           0x91ab68, 0xbfe09a};
constexpr std::array<std::string_view, 10> kSword = {
  "........34",".......344","......343.",".....343..","....343...",
  ".2.343....","..232.....","..1222....",".21..2....","21........"};
constexpr std::array<std::string_view, 10> kShield = {
  ".55555555.",".56666665.",".56555565.",".56566565.",".56566565.",
  ".55566555.","..556655..","...5555...","....55....",".........."};
constexpr std::array<std::string_view, 10> kPoison = {
  "...4444...","....77....","....77....","...7997...","..788887..",
  ".78998887.",".78888887.",".78898887.","..777777..",".........."};

void Column(cocos2d::DrawNode* c, int x) {
  Box(c, x, 177, 14, 95, 0x262e3d);
  Box(c, x - 3, 263, 20, 8, 0x303746);
  Box(c, x + 1, 186, 2, 72, 0x363b47);
  Box(c, x - 3, 176, 20, 8, 0x222c38);
  for (int y = 198; y < 256; y += 18) Box(c, x + 4, y, 10, 2, 0x222b39);
}
}  // namespace

void DrawStage(cocos2d::DrawNode* c) {
  Box(c, 13, 140, 456, 137, 0x222b38);
  Box(c, 13, 208, 456, 69, 0x202837);
  for (int x : {28, 123, 240, 337, 434}) Column(c, x);
  for (int x : {56, 168, 274, 373}) {
    Box(c, x, 193, 37, 42, 0x182332);
    Box(c, x + 4, 235, 29, 6, 0x182332);
    Box(c, x + 10, 241, 17, 5, 0x182332);
    Box(c, x + 15, 246, 8, 3, 0x182332);
    Box(c, x + 24, 210, 2, 21, 0x243241);
  }
  Box(c, 13, 178, 456, 4, 0x39404a);
  Box(c, 13, 162, 456, 16, 0x303642);
  for (int x = 19; x < 453; x += 31) {
    Box(c, x, 164, 1, 7, 0x252d3a);
    Box(c, x + 5, 172, 19, 1, 0x45454c);
  }
  Box(c, 13, 141, 456, 21, 0x292e39);
  Box(c, 13, 159, 456, 2, 0x44414a);
  for (int x : {42, 411}) {
    Box(c, x + 3, 183, 3, 17, 0x191f2a);
    Box(c, x, 199, 9, 3, 0x996b55);
    Box(c, x + 1, 202, 7, 7, 0xa96851);
    Box(c, x + 3, 207, 4, 5, 0xc27f56);
    Box(c, x + 4, 210, 2, 4, 0xd69b64);
    Box(c, x + 3, 202, 3, 6, 0xfbd18a);
  }
}
void DrawFighter(cocos2d::DrawNode* c, bool enemy, int x, int y) {
  Box(c, x - 3, y - 1, enemy ? 55 : 44, 3, 0x191f29);
  if (enemy) Stamp(c, x, y, 2, kSentinel, kStone);
  else Stamp(c, x, y, 2, kScout, kTraveler);
}
void DrawIcon(cocos2d::DrawNode* c, Icon icon, int x, int y, int scale) {
  switch (icon) {
    case Icon::kStrike: Stamp(c, x, y, scale, kSword, kIcons); break;
    case Icon::kGuard: Stamp(c, x, y, scale, kShield, kIcons); break;
    case Icon::kPoison: Stamp(c, x, y, scale, kPoison, kIcons); break;
  }
}
}  // namespace arena
