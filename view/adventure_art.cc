#include "view/adventure_art.h"

#include <algorithm>
#include <iterator>
#include <list>
#include <string_view>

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
  texture->setAntiAliasTexParameters();
  sprite->setScale(scale);
  sprite->setPosition(x + w / 2.f, y + h / 2.f);
  auto* page = ink->getParent();
  page->addChild(sprite);
  // Each new drawing layer starts above this sprite and below all text.
  ink = DrawNode::create();
  page->addChild(ink);
  return true;
}
void Backdrop(DrawNode*& ink, const char* group, int index, int x, int y, int w, int h) {
  const auto file = cocos2d::StringUtils::format("adventure/%s/%02d.png", group, index);
  // The timeline displays several illustrations together. Keep the current spread warm
  // while allowing a long campaign to release full-screen textures from earlier rooms.
  static std::list<std::string> recent;
  if (recent.empty() || recent.front() != file) {
    recent.remove(file);
    recent.push_front(file);
    if (recent.size() > 6) {
      cocos2d::Director::getInstance()->getTextureCache()->removeTextureForKey(recent.back());
      recent.pop_back();
    }
  }
  Tile(ink, file.c_str(), 1, 1, 0, x, y, w, h);
}
}  // namespace
void Landscape(DrawNode*& c, Illustration theme, int x, int y, int w, int h) {
  Backdrop(c, "scenes", int(theme), x, y, w, h);
}
void HeroArt(DrawNode*& c, int cx, int baseline, int w, int h) {
  Tile(c, "adventure/hero.png", 1, 1, 0, cx - w / 2, baseline, w, h, true);
}
void CardPicture(DrawNode*& c, int index, int x, int y, int w, int h) {
  if (index == int(act::Card::Count)) {
    Landscape(c, Illustration::Venom, x, y, w, h);
    return;
  }
  // The compact fan, shop thumbnails and enlarged cards have different aspect ratios.
  // Continue the SVG's flat ink color to the edge and keep its whole silhouette visible.
  Box(c, x, y, w, h, 0x203039);
  Tile(c, "adventure/cards.png", 8, 5, index, x, y, w, h, true);
}
void ItemPicture(DrawNode*& c, int index, int x, int y, int size) {
  Tile(c, "adventure/items.png", 6, 5, index, x, y, size, size, true);
}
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
    Backdrop(c, "events", int(it - std::begin(names)), x, y, w, h);
}
void AncientScene(DrawNode*& c, int stage, int ancient, int x, int y, int w, int h) {
  if (stage == 1)
    Landscape(c, Illustration::Ancient, x, y, w, h);
  else
    Backdrop(c, "events", 52 + (stage - 2) * 3 + ancient, x, y, w, h);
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
}  // namespace arena
