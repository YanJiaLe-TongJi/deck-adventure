#include "chapter/model.h"

#include "chapter/poison_cards.h"

namespace act {
const char* Name(Character c) {
  static const char* names[]{"铁甲战士", "瘴医"};
  return names[int(c)];
}
const char* CharacterTip(Character c) {
  static const char* tips[]{"以力量与格挡正面碾压，燃烧之血每次胜利回复 6 点生命。",
                            "以中毒绕过护盾削弱敌人，自毒换取卡牌与格挡。"};
  return tips[int(c)];
}
const char* AncientName(int stage, int index) {
  static const char* names[]{"欧洛巴斯", "佩尔", "特兹卡塔拉", "诺奴佩普", "坦克斯", "瓦库"};
  return stage == 1 ? "涅奥" : names[(stage - 2) * 3 + index];
}
const char* AscensionName(int level) {
  static const char* names[]{"无进阶",   "精英蜂拥", "旅途劳顿", "贫穷",     "收紧腰带", "进阶之灾",
                             "通货膨胀", "稀缺",     "强韧敌人", "致命敌人", "双重首领"};
  return names[level];
}
const char* AscensionRule(int level) {
  static const char* rules[]{"完成三章，解锁进阶 1。",
                             "地图上的精英房间增多。",
                             "跨章仅恢复已损失生命的 80%。",
                             "敌人和宝箱的金币减少 25%。",
                             "药水栏从三格减至两格。",
                             "初始牌组加入一张进阶之灾。",
                             "商店删牌从 100 金起，每次再涨 50 金。",
                             "稀有牌与升级牌的出现几率下降。",
                             "敌人采用进阶生命与防御数值。",
                             "敌人采用进阶攻击数值。",
                             "第三章末连续挑战两位不同的首领。"};
  return rules[level];
}
int Rows(Region r) { return r == Region::Hive ? 14 : r == Region::Glory ? 13 : 15; }
const char* Name(Region r) {
  static const char* names[]{"密林", "暗港", "巢穴", "荣耀"};
  return names[int(r)];
}
Rarity Grade(Card c) {
  using G = Rarity;
  switch (c) {
    case Card::Strike:
    case Card::Defend:
    case Card::Bash:
      return G::Basic;
    case Card::Decay:
    case Card::Normality:
    case Card::BadLuck:
    case Card::AscendersBane:
    case Card::Greed:
      return G::Curse;
    case Card::Escape:
    case Card::Disintegrate:
    case Card::Wound:
      return G::Status;
    case Card::Exterminate:
    case Card::Squash:
    case Card::Metamorphosis:
    case Card::Enlightenment:
      return G::Event;
    case Card::DemonForm:
    case Card::Offering:
    case Card::FiendFire:
    case Card::Impervious:
    case Card::Strategy:
    case Card::Scrawl:
      return G::Rare;
    case Card::Pandemic:
    case Card::VenomMastery:
    case Card::UndyingMiasma:
      return G::Rare;
    case Card::Inflame:
    case Card::Trance:
    case Card::Uppercut:
    case Card::Bludgeon:
    case Card::Bloodletting:
    case Card::Barrier:
    case Card::Whirlwind:
    case Card::UltimateStrike:
    case Card::UltimateDefend:
    case Card::Finesse:
    case Card::Flash:
      return G::Uncommon;
    case Card::Catalyze:
    case Card::Detonate:
    case Card::VenomSpray:
    case Card::Plague:
    case Card::ToxicBlood:
    case Card::Symbiosis:
      return G::Uncommon;
    case Card::PoisonBoil:
      return G::Status;
    default:
      return G::Common;
  }
}
const char* Name(Rarity r) {
  static const char* names[]{"基础", "普通", "罕见", "稀有", "事件", "状态", "诅咒"};
  return names[int(r)];
}
Rarity RollRarity(Source source, int roll, int& offset) {
  const int rare = (source == Source::Elite ? 10 : source == Source::Merchant ? 9 : 3) + offset;
  const int uncommon = source == Source::Elite ? 40 : 37;
  auto result = source == Source::Boss || roll < rare ? Rarity::Rare
                : roll < rare + uncommon              ? Rarity::Uncommon
                                                      : Rarity::Common;
  if (source != Source::Merchant) offset = result == Rarity::Rare ? -5 : std::min(40, offset + 1);
  return result;
}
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
      {"岿然不动", 2, A::None, "格挡 30，消耗", "格挡 40，消耗"},
      {"祭品", 0, A::None, "失去 6 生命，获 2 能量抽 3，消耗", "失去 6 生命，获 2 能量抽 5，消耗"},
      {"恶魔之焰", 2, A::Enemy, "消耗手牌，每张伤害 7，消耗", "消耗手牌，每张伤害 10，消耗"},
      {"妙计", 0, A::None, "格挡 4，抽 1", "格挡 7，抽 1"},
      {"亮剑", 0, A::Enemy, "伤害 5，抽 1", "伤害 8，抽 1"},
      {"战略大师", 0, A::None, "抽 3 张，消耗", "抽 4 张，消耗"},
      {"潦草急就", 1, A::None, "抽至手牌满，消耗", "0 费，抽至手牌满，消耗"},
      {"拼命逃脱", 1, A::None, "沙坑计数 +1，本战下次费用 +1", "沙坑计数 +1"},
      {"瓦解", 99, A::None, "回合末留在手中时受到 6 伤害", "回合末受到 6 伤害"},
      {"究极打击", 1, A::Enemy, "伤害 14", "伤害 20"},
      {"究极防御", 1, A::None, "格挡 11", "格挡 15"},
      {"杀灭", 1, A::All, "全体伤害 3 × 4", "全体伤害 4 × 4"},
      {"压扁", 1, A::Enemy, "伤害 10，易伤 2", "伤害 12，易伤 3"},
      {"腐朽", 99, A::None, "回合末在手中时受到 2 伤害", "回合末受到 2 伤害"},
      {"凡庸", 99, A::None, "在手中时每回合最多打三张牌", "在手中时限制出牌"},
      {"霉运", 99, A::None, "永久；回合末在手中失去 13 生命", "回合末失去 13 生命"},
      {"羽化", 2, A::None, "将 3 张本战免费攻击洗入抽牌堆，消耗", "改为生成 5 张，消耗"},
      {"开悟", 0, A::None, "手中超过 1 费的牌本回合降到 1，消耗", "降费持续本场战斗，消耗"},
      {"进阶之灾", 99, A::None, "无法打出或移除。虚无：回合末在手中时消耗。",
       "无法打出或移除。虚无。"},
      // Miasma pool. 卡面文字由 poison_cards.cc 的 Describe 生成，
      // 这里的 base/upgraded 只是 Description() 不会走到的占位
      // （Description() 对毒牌直接转发到 Describe()）。保留它们是为了让
      // Def() 表保持「一张牌一行」的整齐形状，方便对照 Card 枚举读。
      {"淬毒", 1, A::Enemy, "施加 4 层中毒", "施加 6 层中毒"},
      {"毒刃", 1, A::Enemy, "伤害 5，施加 2 层中毒", "伤害 7，施加 3 层中毒"},
      {"瘴气", 1, A::All, "全体施加 2 层中毒", "全体施加 3 层中毒"},
      {"腐蚀", 1, A::Enemy, "施加 3 层中毒；若已中毒再 +2", "施加 4 层；再 +3"},
      {"蒸馏", 1, A::Enemy, "取走 3 层中毒，获得 5 格挡", "取走 3 层，获得 8 格挡"},
      {"毒雾护体", 1, A::None, "格挡 8，本回合攻击你的敌人中毒 2", "格挡 11，中毒 3"},
      {"催化", 1, A::Enemy, "目标中毒层数 ×2，消耗", "目标中毒层数 ×3，消耗"},
      {"引爆", 2, A::Enemy, "立即结算未来 3 回合的毒伤，消耗", "结算 4 回合，消耗"},
      {"毒液喷溅", 2, A::All, "全体伤害 6 并施加 3 层中毒", "全体伤害 8 并施加 4 层"},
      {"瘴疠", 2, A::All, "全体 2 层中毒，每名敌人给 3 格挡", "全体 3 层，每名 4 格挡"},
      {"毒血", 1, A::None, "自身中毒 2 层，抽 2 张", "自身中毒 2 层，抽 3 张"},
      {"共生", 1, A::None, "失去 4 生命，每次施毒额外 +1", "失去 2 生命，每次施毒 +1"},
      {"瘟疫", 3, A::All, "全体 5 层中毒；毒死的敌人传染", "全体 6 层中毒；毒死传染"},
      {"万毒归宗", 2, A::None, "每次施毒额外 +1 层", "每次施毒额外 +2 层"},
      {"不死瘴", 3, A::None, "回合末随机施毒，自身毒伤 -1", "随机施毒，自身毒伤 -2"},
      {"毒疮", 99, A::None, "状态。回合末在手中时自身中毒 2 层", "状态。自身中毒 2 层"},
  };
  static_assert(std::size(cards) == int(Card::Count));
  return cards[static_cast<int>(c)];
}
string Name(Copy c) { return string(Def(c.kind).name) + (c.plus ? "+" : ""); }

namespace {
// Card 的毒牌段与 PoisonCard 一一对应（两个枚举的声明顺序一致，
// 由下面的 static_assert 绑定）。这样 poison_cards.cc 的效果表就是唯一真相：
// 改 Spec() 里的数值，卡面文字自动跟着变，不存在"表改了文案没改"的漂移。
PoisonCard AsPoisonCard(Card c) { return PoisonCard(int(c) - int(Card::Quench)); }

static_assert(int(Card::PoisonBoil) - int(Card::Quench) + 1 == int(PoisonCard::Count),
              "Card 的毒牌段长度必须与 PoisonCard::Count 一致");
}  // namespace

string Description(Copy c) {
  if (IsPoisonCard(c.kind)) return Describe(AsPoisonCard(c.kind), c.plus);
  return c.plus ? Def(c.kind).upgraded : Def(c.kind).base;
}
bool Upgradeable(Copy c) { return !c.plus && Def(c.kind).cost != 99; }
bool IsPoisonCard(Card c) {
  return int(c) >= int(Card::Quench) && int(c) <= int(Card::PoisonBoil);
}
vector<Card> RewardPool(Character who) {
  vector<Card> v;
  if (who == Character::Miasma) {
    for (int i = int(Card::Quench); i <= int(Card::PoisonBoil); ++i) {
      // 毒疮是状态牌，不能进奖励池。
      if (Grade(Card(i)) != Rarity::Status) v.push_back(Card(i));
    }
    return v;
  }
  for (int i = int(Card::Anger); i <= int(Card::DemonForm); ++i) v.push_back(Card(i));
  v.insert(v.end(), {Card::Impervious, Card::Offering, Card::FiendFire});
  return v;
}
const char* Name(Relic r) {
  static const char* names[]{
      "燃烧之血",       "金刚杵", "锚",       "准备背包",   "铜制鳞片", "弹珠袋",
      "草莓",           "灯笼",   "奥利哈钢", "自成型黏土", "开心小花", "小血瓶",
      "会员卡",         "梨",     "芒果",     "李家华夫饼", "锚？？？", "芒果？？？",
      "奥利哈钢？？？", "大蘑菇", "芳香蘑菇", "王室猛毒",   "迷失鬼火", "瘴气之心"};
  static_assert(std::size(names) == int(Relic::Count));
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
                            "开战回复 2 生命",
                            "商店购物与删牌半价",
                            "增加 10 生命上限",
                            "增加 14 生命上限",
                            "增加 7 生命上限并回满生命",
                            "开战获得 4 格挡",
                            "增加 3 生命上限",
                            "回合结束时若无格挡，获得 3 格挡",
                            "生命上限增加 20，每场开战少抽 2 张",
                            "拾取时失去 15 生命，随机升级两张牌",
                            "开战失去 4 生命",
                            "每打出一张能力牌，对所有敌人造成 8 伤害",
                            "每场战斗开始时，给予所有敌人 2 层中毒；战斗获胜后回复 4 生命"};
  static_assert(std::size(text) == int(Relic::Count));
  return text[int(r)];
}
const char* Name(Potion p) {
  static const char* names[]{"火焰药水", "格挡药水", "力量药水",
                             "能量药水", "爆炸药水", "迅捷药水"};
  static_assert(std::size(names) == int(Potion::Count));
  return names[int(p)];
}
const char* Description(Potion p) {
  static const char* desc[]{"对一个目标造成 20 伤害", "获得 12 格挡",
                            "本场获得 2 力量",        "获得 2 能量",
                            "对全体造成 10 伤害",     "抽 3 张牌"};
  static_assert(std::size(desc) == int(Potion::Count));
  return desc[int(p)];
}
}  // namespace act
