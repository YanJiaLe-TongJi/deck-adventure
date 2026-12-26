#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "animation.h"
#include "impact.h"
#include "dragon_fire.h"
#include "warden_frost.h"
#include "slots.h"

// Shared by the campaign and the LAN client after their BattleStage binding.
// This full-screen 2D layer owns its own artwork, hit boxes, sprites and
// animation state. It has no dependency on a 3D camera or on navigation.
namespace duel {
struct Intent {
  int target, attack;
};
class Arena {
 public:
  explicit Arena(cocos2d::Scene* owner, const std::filesystem::path& checks = {}) : fx_(checks) {
    root_ = cocos2d::Layer::create();
    owner->addChild(root_, 10);
    root_->setVisible(false);
  }

  void Hide() {
    if (!root_->isVisible()) return;
    root_->setVisible(false);
    chapter_ = -1;
    fx_.Reset();
    root_->setPosition(0, 0);
    root_->removeAllChildren();
    actors_.clear();
    team_.clear();
    projected_.clear();
    ReleasePlate();
  }
  bool Showing(int chapter, int node) const {
    return root_->isVisible() && chapter_ == chapter && node_ == node;
  }

  // Expose the sampled atlas cells to the native staging regression.
  int Cell(bool player, int index) const {
    auto rect = (player ? team_ : actors_).at(index).sprite->getTextureRect();
    return int(rect.origin.y / 192.f) * 8 + int(rect.origin.x / 192.f);
  }

  void VolumeKey() { fx_.VolumeKey(); }
  void SetClock(double time) { fx_.SetClock(time); }

  // Only the successful local command or the host's unique receipt arrives here.
  // Use resolved HP rather than predicting damage from the card's text.
  void Action(act::Card kind, int hand, int energy, const act::Fight& after, int seat = -1,
              int guard = -1) {
    if (seat < 0) seat = local_;
    if (seat < 0 || seat >= int(team_.size()) || after.foes.size() != actors_.size()) return;
    auto& hero = team_[seat];
    const bool attack = act::Def(kind).aim != act::Aim::None;
    const int gain = (guard < 0 ? after.block : guard) - hero.block;
    if (!attack || gain > 0) {
      auto pos = Center(hero);
      const auto type = gain > 0 ? Blow::Guard : Blow::Skill;
      fx_.Queue({pos, pos, type, -.052f, std::max(0, gain)});
    }
    hero.block = guard < 0 ? after.block : guard;
    int count = 1;
    if (kind == act::Card::Twin) count = 2;
    if (kind == act::Card::Exterminate) count = 4;
    if (kind == act::Card::FiendFire) count = std::max(0, hand - 1);
    if (kind == act::Card::Whirlwind) count = std::max(0, energy);
    const bool heavy = kind == act::Card::Bash || kind == act::Card::Bludgeon ||
                       kind == act::Card::Uppercut || kind == act::Card::UltimateStrike ||
                       kind == act::Card::Squash;
    bool first = true;
    for (size_t i = 0; i < actors_.size(); ++i) {
      auto& a = actors_[i];
      const auto& e = after.foes[i];
      const int lost = std::max(0, a.hp - e.hp), used = std::max(0, a.block - e.block);
      if (a.hp > 0 && (lost || used)) {
        const bool strong = heavy || lost >= 12 || !e.Alive();
        if (attack && first) hero.track.Cue(Clip::Attack, 0, strong ? kHeavyStop : kHitStop);
        const int beats = std::clamp(std::min(count, lost + used), 1, 5);
        const float spacing = std::min(.094f, .21f / std::max(1, beats - 1));
        for (int j = 0; j < beats; j++) {
          const bool last = j + 1 == beats;
          const float delay = kContact + j * spacing;
          Contact c{Launch(hero, 1), Center(a), attack ? Blow::Cut : Blow::Pulse, -delay};
          c.strong = strong && last;
          c.amount = last ? (lost ? lost : used) : 0;
          c.echo = j > 0;
          c.lethal = !e.Alive() && last;
          c.pierce = last && used > 0 && !e.block;
          c.lead = first;
          if (!lost) c.kind = Blow::Deflect;
          fx_.Queue(c);
          a.track.Cue(Clip::Hurt, delay, c.strong ? kHeavyStop : kHitStop, !lost);
        }
        first = false;
      }
      // Consume this exact transition even when multiple receipts arrive before Draw.
      a.hp = e.hp;
      a.block = e.block;
    }
  }

  void Draw(const act::Run& run, int chapter, int node, market::BattleStage& battle, float dt,
            int count = 1, int local = 0, const std::array<int, 4>& health = {},
            const std::vector<Intent>& intents = {}, const std::array<int, 4>& guards = {}) {
    const auto& foes = run.fight.foes;
    if (chapter != chapter_ || node != node_ || foes.size() != actors_.size() ||
        count != int(team_.size()) || local != local_) {
      Load(chapter, node, foes, count, local);
      turn_ = run.fight.turn;
    }
    root_->setVisible(true);
    const bool fighting = run.screen == act::Screen::Fight;
    const bool next_round = run.fight.turn == turn_ + 1;
    std::array<bool, 4> reacted{};
    std::array<int, 4> hp = health, remaining{};
    hp[local] = run.fight.hp;
    for (int seat = 0; seat < count; ++seat)
      remaining[seat] = std::max(0, team_[seat].hp - hp[seat]);
    float enemy_delay = 0.f;
    for (size_t i = 0; i < foes.size(); ++i) {
      const auto& foe = foes[i];
      auto& actor = actors_[i];
      // Always resolve the PREVIOUS intent at the previous seat. Armour reset
      // at end of turn must not look like an extra player attack.
      if (next_round && actor.hp > 0 && actor.acts) {
        const int victim = actor.target;
        for (int hit = 0; hit < std::max(1, actor.hits); ++hit) {
          actor.track.Cue(Clip::Attack, enemy_delay, kHitStop);
          if (actor.hits && victim >= 0 && victim < count) {
            auto& v = team_[victim];
            const int raw = actor.attack / actor.hits;
            const int deflected = std::min(raw, v.block);
            v.block -= deflected;
            const int dealt = std::min(remaining[victim], raw - deflected);
            remaining[victim] -= dealt;
            const float delay = enemy_delay + kContact;
            v.track.Cue(Clip::Hurt, delay, dealt >= 12 ? kHeavyStop : kHitStop,
                        deflected && !dealt);
            Contact c{Launch(actor, -1), Center(v), Blow::Incoming, -delay, dealt};
            if (actor.dragon && fire_.Breathing()) {
              c.flame = true;
              fire_.Emit(c.point, enemy_delay);
            }
            if (actor.warden && frost_.Armed()) {
              c.frost = true;
              frost_.Charge(c.point, enemy_delay);
            }
            if (deflected && !dealt) {
              c.kind = Blow::Deflect;
              c.amount = deflected;
            }
            c.strong = dealt >= 12;
            c.pierce = deflected > 0 && v.block == 0;
            fx_.Queue(c);
            reacted[victim] = true;
          } else {
            fx_.Queue({Center(actor), Center(actor), Blow::Skill, -enemy_delay - .08f});
          }
          enemy_delay += hit + 1 < actor.hits ? .30f : .20f;
        }
      }
      // Potion damage and thorns do not require a fake sword swing.
      if (actor.hp > foe.hp || (!next_round && actor.hp > 0 && actor.block > foe.block)) {
        const float delay = next_round ? enemy_delay : .07f;
        actor.track.Cue(Clip::Hurt, delay, .05f);
        Contact c{Center(team_[local]), Center(actor), Blow::Pulse, -delay,
                  std::max(0, actor.hp - foe.hp)};
        c.lethal = !foe.Alive();
        fx_.Queue(c);
      }
      actor.hp = foe.hp;
      actor.block = foe.block;
      const Intent intent =
          i < intents.size() ? intents[i] : Intent{0, act::Threat(run.fight, foe)};
      actor.target = intent.target;
      actor.attack = intent.attack;
      actor.hits = foe.Alive() && intent.attack > 0 ? std::max(1, act::NextMove(foe).hits) : 0;
      actor.acts = actor.hits > 0 || (foe.Alive() && foe.model->id == "VALLEY_HORN");
      const bool visible = (fighting && foe.Alive()) || (!foe.Alive() && actor.track.Busy());
      Animate(actor, dt, visible, !foe.Alive(), -1);
      if (actor.dragon) fire_.Step(dt, foe, actor.frame, actor.sprite, actor.foot, fx_);
      if (actor.warden)
        frost_.Step(dt, foe, actor.frame, actor.sprite, actor.shadow, actor.foot, fx_);
    }
    turn_ = run.fight.turn;
    for (int seat = 0; seat < count; ++seat) {
      auto& player = team_[seat];
      if (player.hp > hp[seat] && !reacted[seat]) {
        player.track.Cue(Clip::Hurt, .06f, .048f);
        fx_.Queue({Center(player), Center(player), Blow::Pulse, -.06f, player.hp - hp[seat]});
      }
      player.hp = hp[seat];
      player.block = seat == local ? run.fight.block : guards[seat];
      if (player.badge) player.badge->setVisible(fighting);
      Animate(player, dt, fighting || seat == local || fx_.Finishing(), false, 1);
      const GLubyte opacity = fighting && hp[seat] <= 0 ? 105 : 255;
      player.sprite->setOpacity(opacity);
      player.scarf->setOpacity(opacity);
    }
    fx_.Step(dt, root_, plate_);
    const auto& hero = team_[local];
    battle.Draw(run, projected_, hero.foot, hero.foot.y + hero.height);
    battle.Show(fighting || !fx_.Finishing());
  }

 private:
  struct Actor {
    cocos2d::Sprite* sprite = nullptr;
    cocos2d::Sprite* scarf = nullptr;
    cocos2d::DrawNode* shadow = nullptr;
    cocos2d::Node* badge = nullptr;
    cocos2d::Vec2 foot;
    float height = 0, width = 0;
    int hp = -1, block = 0, target = -1, frame = -1;
    int hits = 0, attack = 0;
    bool acts = false;
    bool dragon = false, warden = false;
    Track track;
    cocos2d::Color3B tint = cocos2d::Color3B::WHITE;
  };

  static cocos2d::Vec2 Center(const Actor& a) { return a.foot + cocos2d::Vec2(0, .50f * a.height); }
  static cocos2d::Vec2 Launch(const Actor& a, int dir) {
    return Center(a) + cocos2d::Vec2(dir * a.width * .68f, .07f * a.height);
  }
  static void Animate(Actor& a, float dt, bool visible, bool fading, int dir) {
    const int frame = a.track.Step(dt);
    const float t = a.track.Age();
    const bool forward = a.track.Pose() == Clip::Attack;
    const bool stagger = a.track.Pose() == Clip::Hurt;
    const auto ramp = [](float u) { return std::clamp(u, 0.f, 1.f); };
    float shift = 0;
    if (forward) {
      // Gather weight on the back foot, travel fast, recover more slowly.
      const float load = ramp(t / .073f), drive = ramp((t - .073f) / .078f);
      const float recovery = ramp((t - .216f) / .184f);
      shift =
          (-.064f * load + .335f * drive * drive) * (1 - recovery * recovery * (3 - 2 * recovery));
      if (a.badge && a.tint != cocos2d::Color3B::WHITE) shift *= .66f;
    } else if (stagger) {
      const float u = ramp((t - .044f) / .238f);
      shift = (a.track.Blocked() ? -.044f : -.129f) * (1 - u) * (1 - u) * std::cos(5.f * u);
    }
    auto pos = a.foot;
    // Keep the hind foot planted when the larger dragon recoils at the edge.
    if (a.dragon) shift *= .41f;
    pos.x += std::round(dir * shift * a.width);
    pos.y += std::round(stagger ? 3.f * (1 - ramp(t / .14f)) : 0.f);
    a.sprite->setPosition(pos);
    if (a.scarf) a.scarf->setPosition(pos);
    a.shadow->setPosition(pos.x, a.foot.y);
    // Step can finish the final hit on this very tick. Never reveal a fresh
    // idle frame at full opacity after the target has faded out.
    if (fading && !a.track.Busy()) visible = false;
    a.sprite->setVisible(visible);
    if (a.scarf) a.scarf->setVisible(visible);
    a.shadow->setVisible(visible);
    if (!visible) return;
    if (frame != a.frame) {
      a.frame = frame;
      cocos2d::Rect cell(192.f * (frame % 8), 192.f * (frame / 8), 192.f, 192.f);
      a.sprite->setTextureRect(cell);
      if (a.scarf) {
        cell.origin.y += 576.f;
        a.scarf->setTextureRect(cell);
      }
    }
    const bool flash = a.track.Pose() == Clip::Hurt && a.track.Age() < .084f;
    const auto tint = !flash              ? a.tint
                      : a.track.Blocked() ? cocos2d::Color3B(142, 219, 255)
                                          : cocos2d::Color3B(255, 159, 143);
    a.sprite->setColor(tint);
    if (a.scarf) a.scarf->setColor(tint);
    const float fade = fading && a.track.Pose() == Clip::Hurt
                           ? std::clamp((.32f - a.track.Age()) / .16f, 0.f, 1.f)
                           : 1.f;
    a.sprite->setOpacity(static_cast<GLubyte>(255.f * fade));
    a.shadow->setOpacity(static_cast<GLubyte>(255.f * fade));
  }

  void Mark(Actor& player, int seat, bool local) {
    using namespace cocos2d;
    const Color3B palette[] = {{255, 209, 112}, {120, 201, 255}, {255, 132, 127}, {200, 159, 255}};
    const auto color = palette[seat];
    const Color4F edge(color.r / 255.f, color.g / 255.f, color.b / 255.f, 1.f);
    auto* tag = player.badge = Node::create();
    auto* ink = market::hand::Brush(tag);
    market::hand::Cut(ink, -14, -9, 28, 18, 4, market::hand::ink);
    market::hand::Cut(ink, -13, -8, 26, 16, 3, edge);
    if (!local) {
      market::hand::Cut(ink, -12, -7, 24, 14, 2, market::hand::ink);
      player.tint = Color3B(173, 177, 190);
      // Stronger contact at the feet separates the back row from torchlight.
      player.shadow->drawSolidCircle(Vec2::ZERO, 1, 0, 28, player.width * .27f,
                                     player.height * .064f, Color4F(.02f, .01f, .02f, .35f));
    }
    market::hand::Print(tag, "P" + std::to_string(seat + 1), 11, {0, 0}, 24,
                        local ? Color3B(25, 23, 28) : color);
    // Keep labels steady when adjacent players move in opposite directions.
    tag->setPosition(player.foot.x, player.foot.y + .96f * player.height + 10.f);
    root_->addChild(tag, 540);
  }

 public:
  // The title scene reuses the same embedded paintings and idle atlas.
  static cocos2d::Texture2D* Texture(const std::string& name, bool optional = false) {
    using namespace cocos2d;
    auto* cache = Director::getInstance()->getTextureCache();
    if (auto* stored = cache->getTextureForKey(name)) return stored;
    auto id = FindResourceW(nullptr, std::wstring(name.begin(), name.end()).c_str(),
                            MAKEINTRESOURCEW(10));
    auto* data = id ? LockResource(LoadResource(nullptr, id)) : nullptr;
    if (!data && optional) return nullptr;
    auto* image = new Image();
    image->autorelease();
    if (!data || !image->initWithImageData(static_cast<const unsigned char*>(data),
                                           SizeofResource(nullptr, id)))
      throw std::runtime_error("Missing duel resource " + name);
    auto* tex = cache->addImage(image, name);
    if (!tex) throw std::runtime_error("Invalid duel image " + name);
    tex->setAliasTexParameters();
    return tex;
  }
 private:
  void ReleasePlate() {
    if (background_.empty()) return;
    cocos2d::Director::getInstance()->getTextureCache()->removeTextureForKey(background_);
    background_.clear();
  }

  Actor Place(Pose p, const std::string& image, float scale, bool hero) {
    using namespace cocos2d;
    Actor a;
    a.foot = {p.x, p.y};
    a.height = p.height * scale;
    a.width = p.width * scale;
    auto* still = Texture("DUEL_ACTORS_" + image, true);
    const std::string visual = still && image != "BATTLE_GOBLIN" ? image : "VALLEY_RAIDER";
    if (image != visual) still = Texture("DUEL_ACTORS_VALLEY_RAIDER");
    auto* atlas = Texture(hero ? "DUEL_LAYERS_TRAVELER" : "DUEL_MOTION_" + visual);
    if (atlas->getPixelsWide() != 1536 || atlas->getPixelsHigh() != (hero ? 1152 : 576))
      throw std::runtime_error("Invalid animation atlas " + visual);
    a.sprite = Sprite::createWithTexture(atlas, {0, 0, 192, 192});
    if (!a.sprite) throw std::runtime_error("Missing native actor " + image);
    if (!hero) a.tint = Color3B(255, 240, 227);
    a.sprite->setAnchorPoint({.5f, 32.f / 192.f});
    // Align the animation pivot with the original combat silhouette.
    const auto natural = still->getContentSize();
    a.track.Offset(std::fmod(p.x * .0043f, 1.20f));
    const float ratio = std::min(a.width / natural.width, a.height / natural.height);
    a.width = natural.width * ratio;
    a.height = natural.height * ratio;
    a.sprite->setScale(ratio);
    a.sprite->setPosition(a.foot);
    root_->addChild(a.sprite, 540 - int(a.foot.y));
    if (hero) {
      // Draw all trailing fabric below all bodies. The local sword arm stays
      // in front, but the loose ends never cover a lunging teammate's face.
      a.scarf = Sprite::createWithTexture(atlas, {0, 576, 192, 192});
      if (!a.scarf) throw std::runtime_error("Missing traveler scarf");
      a.scarf->setAnchorPoint(a.sprite->getAnchorPoint());
      a.scarf->setScale(ratio);
      a.scarf->setPosition(a.foot);
      root_->addChild(a.scarf, 270 - int(a.foot.y));
    }

    // Rebuild contact shadows separately so they vanish with a defeated enemy.
    a.shadow = DrawNode::create();
    for (float radius : {1.f, .78f, .55f})
      a.shadow->drawSolidCircle(Vec2::ZERO, radius, 0, 28, a.width * .31f, a.height * .068f,
                                Color4F(.035f, .017f, .015f, .21f));
    a.shadow->setPosition(a.foot);
    root_->addChild(a.shadow, -1);
    return a;
  }

  void Load(int chapter, int node, const std::vector<act::Enemy>& foes, int seats, int local) {
    using namespace cocos2d;
    fx_.Reset();
    root_->setPosition(0, 0);
    root_->removeAllChildren();
    ReleasePlate();
    actors_.clear();
    team_.clear();
    projected_.clear();
    chapter_ = chapter;
    node_ = node;
    local_ = local;
    background_ = "DUEL_" + std::to_string(chapter) + "_" + std::to_string(node);
    auto* plate = plate_ = Sprite::createWithTexture(Texture(background_));
    plate->setPosition(480, 270);
    plate->setScale(3.f);
    root_->addChild(plate, -3);
    for (int seat = 0; seat < seats; ++seat) {
      auto actor = Place(Player(seats, local, seat), "TRAVELER", 1.f, true);
      if (seats > 1) Mark(actor, seat, seat == local);
      team_.push_back(actor);
    }
    for (size_t i = 0; i < foes.size(); ++i) {
      const auto& id = foes[i].model->id;
      // Keep a single target's intent clear of the turn banner. In a group
      // each actor stays inside its assigned combat slot.
      const float scale = id == "VALLEY_SPIDER" || id == "FORGE_IMP" ? .76f :
                          id == "FORGE_BEETLE" || id == "ICE_OWL" ? .86f :
                          1.f;
      const bool dragon = foes.size() == 1 && id == "FORGE_DRAGON";
      const bool warden = foes.size() == 1 && id == "ICE_WARDEN";
      const auto slot = dragon ? Pose{717.f, 184.f, 309.f, 388.f}
                        : warden ? Pose{715.f, 187.f, 268.f, 317.f}
                               : Foe(int(foes.size()), int(i));
      auto actor = Place(slot, id, scale, false);
      if (dragon) {
        actor.dragon = true;
        fire_.Load(root_);
      }
      if (warden) {
        actor.warden = true;
        actor.tint = Color3B::WHITE;
        frost_.Load(root_);
      }
      const auto p = actor.foot;
      const float half = std::max(18.f, actor.width * .5f);
      // Reserve space above the muzzle for the existing intent meter.
      // The wing tip must not push it under the turn banner or potions.
      const Vec2 meter = dragon ? Vec2(503, 387) : warden ? Vec2(526, 392)
                                                             : Vec2(p.x, p.y + actor.height);
      // Keep original slot numbering, even when an earlier enemy has died.
      projected_.push_back(
          {meter, {p.x - half, p.y - 5, 2 * half, actor.height + 10}});
      actors_.push_back(actor);
    }
    fx_.Load(root_);
    root_->setCameraMask(market::kUI, true);
  }

  Effects fx_;
  DragonFire fire_;
  WardenFrost frost_;
  cocos2d::Sprite* plate_ = nullptr;
  cocos2d::Node* root_;
  std::string background_;
  int chapter_ = -1, node_ = -1, local_ = -1, turn_ = 0;
  std::vector<Actor> team_, actors_;
  std::vector<market::EnemyProjection> projected_;
};
}  // namespace duel
