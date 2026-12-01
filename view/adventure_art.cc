#include "view/adventure_art.h"

#include <algorithm>
#include <iterator>
#include <string_view>

#include "view/chapter_art.h"
#include "view/ui.h"

namespace arena {
namespace {
using cocos2d::DrawNode;
bool Tile(DrawNode*& ink, const char* file, int columns, int rows, int index, int x, int y, int w,
          int h, bool contain = false) {
  auto* texture = cocos2d::Director::getInstance()->getTextureCache()->addImage(file);
  if (!texture || w <= 0 || h <= 0) return false;
  auto cell = texture->getContentSize();
  float cw = cell.width / columns, ch = cell.height / rows;
  float scale = contain ? std::min(w / cw, h / ch) : std::max(w / cw, h / ch);
  float sw = std::min(cw, w / scale), sh = std::min(ch, h / scale);
  cocos2d::Rect uv((index % columns) * cw + (cw - sw) / 2, (index / columns) * ch + (ch - sh) / 2,
                   sw, sh);
  auto* sprite = cocos2d::Sprite::createWithTexture(texture, uv);
  texture->setAliasTexParameters();
  sprite->setScale(scale);
  sprite->setPosition(x + w / 2.f, y + h / 2.f);
  auto* page = ink->getParent();
  page->addChild(sprite);
  // Each new drawing layer starts above this sprite and below all text.
  ink = DrawNode::create();
  page->addChild(ink);
  return true;
}
}  // namespace
void Landscape(DrawNode*& c, Illustration theme, int x, int y, int w, int h) {
  Tile(c, "adventure/scenes.png", 4, 4, int(theme), x, y, w, h);
}
void HeroArt(DrawNode*& c, int cx, int baseline, int w, int h) {
  if (!Tile(c, "adventure/hero.png", 1, 1, 0, cx - w / 2, baseline, w, h, true))
    IroncladArt(c, cx, baseline, std::max(1, std::min(w / 22, h / 18)));
}
void CardPicture(DrawNode*& c, int index, int x, int y, int w, int h) {
  if (index == int(act::Card::AscendersBane)) index = int(act::Card::BadLuck);
  Tile(c, "adventure/cards.png", 8, 5, index, x, y, w, h);
}
void ItemPicture(DrawNode*& c, int index, int x, int y, int size) {
  Tile(c, "adventure/items.png", 6, 5, index, x, y, size, size, true);
}
namespace {
void StoryTile(DrawNode*& c, int i, int x, int y, int w, int h) {
  Tile(c, i < 30 ? "adventure/events-1.png" : "adventure/events-2.png", 6, 5, i % 30, x, y, w, h);
}
}  // namespace
void EventScene(DrawNode*& c, const act::Event& event, int x, int y, int w, int h) {
  static constexpr std::string_view names[]{"丛林迷宫奇遇",
                                            "真理石板",
                                            "蓝宝石种子",
                                            "混沌芳香",
                                            "茂密的植被",
                                            "多尼斯异鸟巢",
                                            "冷光合唱团",
                                            "变形灵林谷",
                                            "无休之处",
                                            "泉水",
                                            "低语空谷",
                                            "木雕",
                                            "深渊浴场",
                                            "淹水灯塔",
                                            "无尽传送带",
                                            "重拳出击",
                                            "螺旋漩涡",
                                            "淹水金库",
                                            "光与暗的门扉",
                                            "垃圾堆",
                                            "水漫缮写室",
                                            "明显有秘密的瀑布",
                                            "落难瓦皮",
                                            "沉没雕像",
                                            "滑脚木桥",
                                            "茶艺大师",
                                            "满屋芝士",
                                            "这个还是那个？",
                                            "脑蛭",
                                            "自助指南",
                                            "药水的未来？",
                                            "传说是真的",
                                            "商人？？？",
                                            "熔合者",
                                            "害虫杀手",
                                            "色彩哲学家",
                                            "巨大花卉",
                                            "人形洞穴之地",
                                            "被寄生的自动机械",
                                            "迷失鬼火",
                                            "灵魂嫁接者",
                                            "灯火钥匙",
                                            "修禅织网者",
                                            "战痕累累的训练假人",
                                            "遗忘之墓",
                                            "蘑菇饥渴",
                                            "镜中倒影  影倒中镜",
                                            "圆桌茶会",
                                            "审判",
                                            "打造时间",
                                            "战将神龛",
                                            "诺奴佩普的浴场"};
  auto it = std::find(std::begin(names), std::end(names), std::string_view(event.name));
  if (it == std::end(names))
    Landscape(c, Illustration::Shrine, x, y, w, h);
  else
    StoryTile(c, int(it - std::begin(names)), x, y, w, h);
}
void AncientScene(DrawNode*& c, int stage, int ancient, int x, int y, int w, int h) {
  if (stage == 1)
    Landscape(c, Illustration::Ancient, x, y, w, h);
  else
    StoryTile(c, 52 + (stage - 2) * 3 + ancient, x, y, w, h);
}
unsigned RarityInk(act::Rarity r) {
  using R = act::Rarity;
  switch (r) {
    case R::Rare:
      return 0xefbd65;
    case R::Uncommon:
      return 0x87c6e0;
    case R::Curse:
      return 0xb990bf;
    case R::Event:
      return 0x91c9b1;
    case R::Status:
      return 0xad9289;
    default:
      return 0xc5bba9;
  }
}
void EnemyArt(DrawNode*& c, const act::Monster& monster, int cx, int baseline, int w, int h) {
  static constexpr std::string_view ids[]{"ASSASSIN_RUBY_RAIDER",
                                          "AXE_RUBY_RAIDER",
                                          "BRUTE_RUBY_RAIDER",
                                          "BYGONE_EFFIGY",
                                          "BYRDONIS",
                                          "CALCIFIED_CULTIST",
                                          "CEREMONIAL_BEAST",
                                          "CORPSE_SLUG",
                                          "CROSSBOW_RUBY_RAIDER",
                                          "CUBEX_CONSTRUCT",
                                          "DAMP_CULTIST",
                                          "EYE_WITH_TEETH",
                                          "FAT_GREMLIN",
                                          "FLYCONID",
                                          "FOGMOG",
                                          "FOSSIL_STALKER",
                                          "FUZZY_WURM_CRAWLER",
                                          "GAS_BOMB",
                                          "GREMLIN_MERC",
                                          "HAUNTED_SHIP",
                                          "INKLET",
                                          "KIN_FOLLOWER",
                                          "KIN_PRIEST",
                                          "LAGAVULIN_MATRIARCH",
                                          "LEAF_SLIME_M",
                                          "LEAF_SLIME_S",
                                          "LIVING_FOG",
                                          "MAWLER",
                                          "NIBBIT",
                                          "PHANTASMAL_GARDENER",
                                          "PHROG_PARASITE",
                                          "PUNCH_CONSTRUCT",
                                          "SEAPUNK",
                                          "SEWER_CLAM",
                                          "SHRINKER_BEETLE",
                                          "SKULKING_COLONY",
                                          "SLITHERING_STRANGLER",
                                          "SLUDGE_SPINNER",
                                          "SNAPPING_JAXFRUIT",
                                          "SNEAKY_GREMLIN",
                                          "SOUL_FYSH",
                                          "TERROR_EEL",
                                          "TOADPOLE",
                                          "TRACKER_RUBY_RAIDER",
                                          "TWIG_SLIME_M",
                                          "TWIG_SLIME_S",
                                          "TWO_TAILED_RAT",
                                          "VANTOM",
                                          "VINE_SHAMBLER",
                                          "WATERFALL_GIANT",
                                          "WRIGGLER",
                                          "BOWLBUG_EGG",
                                          "BOWLBUG_NECTAR",
                                          "BOWLBUG_ROCK",
                                          "BOWLBUG_SILK",
                                          "CHOMPER",
                                          "DECIMILLIPEDE_SEGMENT_BACK",
                                          "DECIMILLIPEDE_SEGMENT_FRONT",
                                          "DECIMILLIPEDE_SEGMENT_MIDDLE",
                                          "ENTOMANCER",
                                          "EXOSKELETON",
                                          "HUNTER_KILLER",
                                          "CRUSHER",
                                          "ROCKET",
                                          "INFESTED_PRISM",
                                          "KNOWLEDGE_DEMON",
                                          "LOUSE_PROGENITOR",
                                          "MYTE",
                                          "OVICOPTER",
                                          "TOUGH_EGG",
                                          "SLUMBERING_BEETLE",
                                          "SPINY_TOAD",
                                          "THE_INSATIABLE",
                                          "PARAFRIGHT",
                                          "THE_OBSCURA",
                                          "THIEVING_HOPPER",
                                          "TUNNELER",
                                          "AXEBOT",
                                          "DEVOTED_SCULPTOR",
                                          "AEONGLASS",
                                          "FABRICATOR",
                                          "FROG_KNIGHT",
                                          "GLOBE_HEAD",
                                          "FLAIL_KNIGHT",
                                          "MAGI_KNIGHT",
                                          "SPECTRAL_KNIGHT",
                                          "MECHA_KNIGHT",
                                          "OWL_MAGISTRATE",
                                          "QUEEN",
                                          "TORCH_HEAD_AMALGAM",
                                          "SCROLL_OF_BITING",
                                          "SLIMED_BERSERKER",
                                          "SOUL_NEXUS",
                                          "TEST_SUBJECT",
                                          "THE_FORGOTTEN",
                                          "THE_LOST",
                                          "LIVING_SHIELD",
                                          "TURRET_OPERATOR",
                                          "BIG_DUMMY"};
  auto it = std::find(std::begin(ids), std::end(ids), std::string_view(monster.id));
  if (it != std::end(ids)) {
    int index = int(it - std::begin(ids));
    const char* plates[]{"adventure/beasts-1.png", "adventure/beasts-2.png",
                         "adventure/beasts-3.png", "adventure/beasts-4.png"};
    if (Tile(c, plates[index / 25], 5, 5, index % 25, cx - w / 2, baseline, w, h, true)) return;
  }
  MonsterArt(c, monster, cx, baseline, std::max(1, std::min(h / 18, w / 22)));
}
void Vellum(DrawNode* c, int x, int y, int w, int h) {
  ui::Panel(c, x, y, w, h, 0xc4aa7e, 0x654c38);
  for (int j = 2; j < h - 2; ++j) {
    unsigned v = (j * 11u + 7) % 19;
    Box(c, x + 1, y + j, 2 + v % 4, 1, 0xa58763);
    Box(c, x + w - 4 - v % 3, y + j, 3 + v % 3, 1, 0xb19971);
  }
  for (int i = 0; i < w * h / 95; ++i) {
    unsigned a = unsigned(i + 1) * 2654435761u, b = (a ^ (a >> 15)) * 2246822519u;
    Box(c, x + 5 + a % unsigned(w - 12), y + 3 + b % unsigned(h - 7), 1 + (b >> 16) % 4, 1,
        i % 3 ? 0xbba278 : 0xcfb68b);
  }
  Box(c, x + 6, y + 3, w - 12, 1, 0x9b805d);
  Box(c, x + 7, y + h - 4, w - 14, 1, 0xe0c99d);
}
}  // namespace arena
