#include "view/chapter_art.h"

#include <array>
#include <string_view>

namespace arena {
namespace {
using cocos2d::DrawNode;
using SpriteRows = std::vector<std::string_view>;
using Palette = std::array<unsigned, 7>;
// The axis and baseline stay fixed as the same art is used on cards and in rooms.
void Stamp(DrawNode* c, const SpriteRows& rows, const Palette& pal, int cx, int y, int s) {
  const int left = cx - static_cast<int>(rows.front().size()) * s / 2;
  for (int row = 0; row < int(rows.size()); ++row) {
    auto line = rows[row];
    for (int a = 0; a < int(line.size());) {
      int b = a + 1;
      while (b < int(line.size()) && line[b] == line[a]) ++b;
      if (line[a] >= '0' && line[a] <= '6')
        Box(c, left + a * s, y + (static_cast<int>(rows.size()) - 1 - row) * s, (b - a) * s, s,
            pal[line[a] - '0']);
      a = b;
    }
  }
}
const SpriteRows hero{"....3....33..........6", "....33..343.........66", "....2344432........66.",
                      "....2454422.......66..", ".....213512......66...", "....155551......66....",
                      "..344555221....66.....", ".34443322121..66......", "344321223221.44.......",
                      "3422112243533344......", ".22133323313..44......", ".12222322122..........",
                      "1223322221122.........", "1222244421112.........", "122421122211..........",
                      ".12111..1221..........", "11111....221..........", "11111...11122........."};
const SpriteRows shade{".......454.......", ".....3444443.....", "....345554443....",
                       "...34344444343...", "...34423232443...", "..4434525253443..",
                       "...344333334433..", "..233222223332...", ".22332233223322..",
                       "2222323333233222.", "..22.22322322.22.", "..2..22...22...2.",
                       ".2...2.....2....2", "....22......22..."};
const SpriteRows beast{"4..............44.", "34...3...3....443.", "344..34443...443..",
                       "..4433444433443...", "...34455554443....", "..3442522252443...",
                       ".334422222224433..", "33444335553344433.", ".3323344544433233.",
                       ".233322232223332..", "..2233322233322...", "...22333333322....",
                       ".3223311..133223..", "322211......12223.", "2222.........2222."};
const SpriteRows fish{"........4...4.......", ".......443.44.......", "....3344533443.....4",
                      "..334455544433...443", ".344555555444333443.", "345512125554443443..",
                      "443252525444433443..", "344512125444333.443.", ".34455554433332...44",
                      "..333443333223......", ".....343322.334.....", "......33.....34....."};
const SpriteRows hood{"........4........", ".......444.......", "......34443......",
                      ".....3445443.....", "....343222343....", "....332552233....",
                      "..433322223334...", "..344333333443...", ".34443323334443..",
                      "344433323334443..", ".3322332333223...", "...223333322.....",
                      "..22333233322....", ".2233332333322...", "222222222222222.."};
const SpriteRows stone{"......344443......", "....344555443.....", "...34444454443....",
                       "...33252225233....", "...33322222333....", ".344433443344443..",
                       "34444433334445443.", "34334444444433443.", "343.342333243.443.",
                       "343.333223333.443.", "232..3333333..232.", "232..2233322..232.",
                       ".....232.232......", "....3332.2333.....", "...22222.22222...."};
const SpriteRows shell{"....4......44......", "....44....444...4..", "...344433444433443.",
                       "..345544455444443..", "..345544455443443..", ".3443344433334433..",
                       "344332222222333333.", "..332522225233332..", ".33322222222333333.",
                       "3333333333333333333", ".22.3333333333.22..", "22..22.22.22.22.22."};
const SpriteRows wing{".44.............44.", ".3443.........3443.", "..3443...4...3443..",
                      "...3443344333443...", "....34445454443....", ".....343252343.....",
                      "......3333333......", ".....334443333.....", "....34433334433....",
                      "....33.3333..33....", ".......2322........", "......22..22......."};
const SpriteRows slime{"......44........", ".....4554.......", "....3444433.....",
                       "...345544443....", "..34444444443...", "..34322232243...",
                       ".3443522352443..", "344433223334443.", "344444444444443.",
                       ".3333333333333..", "222222222222222."};
const SpriteRows crawler{"......44......4....", ".....4443...443....", "..33334443344433...",
                         ".3445544444444443..", "344444444443344443.", "344323244333344443.",
                         "344252544333333433.", ".3443333333333333..", "..333333333333333..",
                         ".22..22..22..22.22."};
const SpriteRows icons[]{
    {"......1", ".....11", "....11.", "1..11..", ".111...", ".1111..", "11....."},
    {".11111.", "11...11", "....11.", "...11..", "...1...", ".......", "...1..."},
    {"1..1..1", "11.1.11", ".11111.", ".1.1.1.", ".11111.", "..111..", "...1..."},
    {"...1...", "..11.1.", ".111.1.", ".11111.", "..111..", "11...11", ".11111."},
    {".11111.", "11...11", "1111111", "1..1..1", "1.111.1", "1.....1", "1111111"},
    {"..111..", "...1...", ".11111.", "11...11", "1..1..1", "11...11", ".11111."},
    {"1.....1", "11.1.11", "1111111", ".11111.", ".1.1.1.", "..111..", "..1.1.."}};
}  // namespace

void ChapterLandscape(DrawNode* c, int x, int y, int w, int h, act::Region region) {
  const bool grove = region == act::Region::Grove;
  auto rect = [&](int a, int b, int wide, int high, unsigned col) {
    int x1 = std::max(0, a), x2 = std::min(160, a + wide), y1 = std::max(0, b),
        y2 = std::min(90, b + high);
    if (x2 > x1 && y2 > y1)
      Box(c, x + x1 * w / 160, y + y1 * h / 90, (x2 * w / 160) - (x1 * w / 160),
          (y2 * h / 90) - (y1 * h / 90), col);
  };
  if (region == act::Region::Hive || region == act::Region::Glory) {
    bool hive = region == act::Region::Hive;
    rect(0, 0, 160, 90, hive ? 0x32272c : 0x383852);
    for (int i = 0; i < 12; ++i) {
      int xx = i * 15, ht = 27 + (i * 19) % 27;
      if (hive) {
        rect(xx, 74, 9, 16, 0x624334);
        rect(xx + 2, 68 - i % 3 * 4, 5, 14, 0x956239);
        rect(xx, 12, 12, ht, 0x4d3633);
        rect(xx + 3, ht, 7, 11, 0xa27446);
        rect(xx + 4, ht + 2, 5, 6, 0x392a31);
      } else {
        rect(xx, 12, 12, ht, 0x55546c);
        rect(xx + 3, ht, 6, 14, 0x777084);
        rect(xx + 5, ht + 12, 2, 9, 0xbc9a75);
        rect(xx + 4, ht - 7, 3, 6, 0xe7bc87);
      }
    }
    rect(0, 0, 160, 13, hive ? 0x302628 : 0x383644);
    rect(0, 12, 160, 2, hive ? 0x936b45 : 0x938079);
    return;
  }
  rect(0, 0, 160, 90, grove ? 0x283f40 : 0x293c51);
  rect(0, 46, 160, 12, grove ? 0x344c49 : 0x394957);
  rect(0, 22, 160, 24, grove ? 0x3c5048 : 0x4b575e);
  rect(118, 63, 11, 12, 0xa99973);
  rect(116, 66, 15, 6, 0xa99973);
  for (int i = 0; i < 21; ++i) rect((i * 43 + 9) % 156, 58 + (i * 11) % 29, 1, 1, 0x82948a);
  for (int i = 0; i < 16; ++i) {
    int xx = i * 11 - 8, ht = 27 + (i * 17) % 31;
    if (grove) {
      rect(xx + 5, 10, 3, ht, 0x273d39);
      for (int j = 0; j < 5; ++j) rect(xx - j + 4, ht - j * 5, 2 + j * 3, 6, 0x273d39);
    } else {
      rect(xx, 12, 10, ht / 2, 0x283945);
      rect(xx + 2, 12, 3, ht, 0x283945);
      rect(xx, ht + 8, 7, 3, 0x283945);
    }
  }
  if (grove) {
    for (int xx : {5, 41, 133, 152}) {
      rect(xx, 9, 4, 62 - (xx % 11), 0x1c3030);
      for (int i = 0; i < 5; ++i) rect(xx - 2 * i, 69 - i * 6 - xx % 11, 4 + 4 * i, 6, 0x203532);
      rect(xx - 5, 9, 14, 3, 0x1d302b);
    }
    rect(0, 0, 160, 12, 0x1b2b29);
    rect(0, 11, 160, 2, 0x55634c);
    for (int i = 0; i < 17; ++i) rect((i * 23) % 157, 2 + i % 9, 3 + i % 4, 1, 0x344538);
  } else {
    rect(95, 19, 7, 38, 0x1c2c38);
    rect(93, 54, 11, 3, 0x1b2b38);
    rect(96, 57, 5, 5, 0xe5b87c);
    rect(94, 62, 9, 2, 0x1b2b38);
    rect(0, 0, 160, 18, 0x203843);
    for (int i = 0; i < 22; ++i) rect((i * 19) % 153, 2 + i % 14, 3 + i % 7, 1, 0x49636b);
    rect(0, 18, 160, 3, 0x302f31);
    for (int xx : {9, 43, 76, 117, 148}) rect(xx, 1, 3, 18, 0x20292d);
  }
}
void IroncladArt(DrawNode* c, int x, int y, int s) {
  Stamp(c, hero, {0, 0x30242c, 0x643d41, 0xa4514e, 0xd38b63, 0xe3d4b4, 0xd9e5d4}, x, y, s);
}
void MonsterArt(DrawNode* c, const act::Monster& m, int x, int y, int s) {
  const auto& id = m.id;
  auto has = [&](const char* part) { return id.find(part) != std::string::npos; };
  const SpriteRows* shape = &beast;
  if (has("CRUSHER") || has("ROCKET"))
    shape = &shell;
  else if (has("INSATIABLE"))
    shape = &crawler;
  else if (has("KNOWLEDGE_DEMON"))
    shape = &wing;
  else if (has("QUEEN"))
    shape = &hood;
  else if (has("AEONGLASS") || has("AMALGAM"))
    shape = &stone;
  else if (has("SLIME") || has("SLUG") || has("INKLET") || has("FOG") || has("BOMB"))
    shape = &slime;
  else if (has("BEETLE") || has("WURM") || has("WRIGGLER") || has("PARASITE") || has("RAT"))
    shape = &crawler;
  else if (has("EEL") || has("GARDENER") || has("FYSH") || has("STALKER"))
    shape = &fish;
  else if (has("LAGAVULIN") || has("CLAM") || has("COLONY") || has("SPINNER"))
    shape = &shell;
  else if (has("KIN_") || has("CULTIST") || has("RAIDER") || has("MERC") || has("GREMLIN"))
    shape = &hood;
  else if (has("CONSTRUCT") || has("GIANT") || has("EFFIGY") || has("SHIP"))
    shape = &stone;
  else if (has("BYRD") || has("FLYCONID"))
    shape = &wing;
  else if (has("VANTOM") || has("EYE_"))
    shape = &shade;
  unsigned hue = 0;
  for (unsigned char ch : id) hue = hue * 33 + ch;
  static const Palette colors[]{{0, 0x26272e, 0x4d4543, 0x826458, 0xbb9167, 0xf5ca83, 0},
                                {0, 0x222933, 0x3b4a51, 0x577176, 0x86a399, 0xffcf81, 0},
                                {0, 0x242232, 0x473d54, 0x6b5773, 0xab83a1, 0xeed591, 0},
                                {0, 0x202c28, 0x404c3e, 0x66764e, 0xb1aa68, 0xffdb9a, 0}};
  Stamp(c, *shape, colors[hue % 4], x, y, s);
}
void RoomIcon(DrawNode* c, act::Room room, int x, int y, int s, unsigned tint) {
  Stamp(c, icons[int(room)], {0, tint, 0, 0, 0, 0, 0}, x, y - 3 * s, s);
}
}  // namespace arena
