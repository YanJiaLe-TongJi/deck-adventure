#include "chapter/model.h"

namespace act {
const char* Name(Region r) { return r == Region::Grove ? "密林" : "暗港"; }
const char* Name(Room r) {
  static const char* names[]{"普通战", "未知", "精英", "营火", "宝箱", "商人", "首领"};
  return names[static_cast<int>(r)];
}
const CardDef& Def(Card c) {
  using A = Aim;
  static const CardDef cards[]{
      {"打击", 1, A::Enemy, "造成 6 点伤害", "造成 9 点伤害"},
      {"防御", 1, A::None, "获得 5 点格挡", "获得 8 点格挡"},
      {"痛击", 2, A::Enemy, "伤害 8，施加 2 层易伤", "伤害 10，施加 3 层易伤"},
      {"愤怒", 0, A::Enemy, "伤害 6，复制到弃牌堆", "伤害 8，复制到弃牌堆"},
      {"剑柄打击", 1, A::Enemy, "伤害 9，抽 1 张", "伤害 10，抽 2 张"},
      {"耸肩无视", 1, A::None, "格挡 8，抽 1 张", "格挡 11，抽 1 张"},
      {"双重打击", 1, A::Enemy, "造成 5 × 2 伤害", "造成 7 × 2 伤害"},
      {"铁斩波", 1, A::Enemy, "格挡 5，伤害 5", "格挡 7，伤害 7"},
      {"闪电霹雳", 1, A::All, "全体伤害 4，易伤 1", "全体伤害 7，易伤 1"},
      {"上勾拳", 2, A::Enemy, "伤害 13，虚弱与易伤各 1", "伤害 13，虚弱与易伤各 2"},
      {"燃烧", 1, A::None, "本场力量 +2", "本场力量 +3"},
      {"血墙", 2, A::None, "失去 2 生命，格挡 16", "失去 2 生命，格挡 20"},
      {"放血", 0, A::None, "失去 3 生命，获得 2 能量", "失去 3 生命，获得 3 能量"},
      {"重锤", 3, A::Enemy, "造成 32 点伤害", "造成 42 点伤害"},
      {"火焰屏障", 2, A::None, "格挡 12，本回合反伤 4", "格挡 16，本回合反伤 6"},
      {"突破", 1, A::All, "失去 1 生命，全体伤害 9", "失去 1 生命，全体伤害 13"},
      {"战斗专注", 0, A::None, "抽 3 张，本回合停止抽牌", "抽 4 张，本回合停止抽牌"},
      {"旋风斩", -1, A::All, "用尽能量，每点对全体打 5", "用尽能量，每点对全体打 8"},
      {"恶魔形态", 3, A::None, "以后每回合力量 +3", "以后每回合力量 +4"},
      {"受伤", 99, A::None, "状态，占用一张手牌", "状态，占用一张手牌"},
      {"贪婪", 99, A::None, "诅咒，占用一张手牌", "诅咒，占用一张手牌"},
  };
  return cards[static_cast<int>(c)];
}
string Name(Copy c) { return string(Def(c.kind).name) + (c.plus ? "+" : ""); }
string Description(Copy c) { return c.plus ? Def(c.kind).upgraded : Def(c.kind).base; }
bool Upgradeable(Copy c) { return !c.plus && Def(c.kind).cost != 99; }
vector<Card> RewardPool() {
  vector<Card> v;
  for (int i = int(Card::Anger); i <= int(Card::DemonForm); ++i) v.push_back(Card(i));
  return v;
}
const char* Name(Relic r) {
  static const char* names[]{"燃烧之血", "金刚杵", "锚",       "准备背包",   "铜制鳞片", "弹珠袋",
                             "草莓",     "灯笼",   "奥利哈钢", "自成型黏土", "开心小花", "小血瓶"};
  return names[int(r)];
}
const char* Description(Relic r) {
  static const char* text[]{"每次战斗获胜后回复 6 生命",
                            "开战获得 1 力量",
                            "开战获得 10 格挡",
                            "开战多抽 2 张",
                            "每次受到攻击反伤 3",
                            "开战时全体敌人获得 1 易伤",
                            "拾取时增加 7 生命上限",
                            "开战额外获得 1 能量",
                            "结束回合时若无格挡，获得 6 格挡",
                            "每次战斗中损失生命，下回合获得 3 格挡",
                            "每累计 3 个战斗回合获得 1 能量",
                            "开战回复 2 生命"};
  return text[int(r)];
}
const char* Name(Potion p) {
  static const char* names[]{"火焰药水", "格挡药水", "力量药水",
                             "能量药水", "爆炸药水", "迅捷药水"};
  return names[int(p)];
}
const char* Description(Potion p) {
  static const char* desc[]{"对一个目标造成 20 伤害", "获得 12 格挡",
                            "本场获得 2 力量",        "获得 2 能量",
                            "对全体造成 10 伤害",     "抽 3 张牌"};
  return desc[int(p)];
}
}  // namespace act
