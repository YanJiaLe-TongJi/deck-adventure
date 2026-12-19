#include "view/hd2d/preview.h"

#include <array>
#include <utility>
#include <vector>

#include "view/hd2d/hd2d_scene_base.h"
#include "view/ui.h"

namespace arena::hd2d {
namespace backend = cocos2d::backend;
using cocos2d::Color4B;
using cocos2d::Event;
using cocos2d::EventKeyboard;
using cocos2d::EventListenerKeyboard;
using cocos2d::EventListenerTouchOneByOne;
using cocos2d::Scene;
using cocos2d::Size;
using cocos2d::Texture2D;
using cocos2d::Touch;
namespace {
Texture2D* Swatch(int width, int height, const std::function<Color4B(int, int)>& color) {
  std::vector<Color4B> pixels;
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) pixels.push_back(color(x, y));
  auto* t = new Texture2D();
  if (!t->initWithData(pixels.data(), pixels.size() * sizeof(Color4B),
                       backend::PixelFormat::RGBA8888, width, height, Size(width, height))) {
    t->release();
    return nullptr;
  }
  t->autorelease();
  return t;
}

// Two diagnostic flag frames. The centre cutout and forked hem expose depth mistakes.
Texture2D* Flag(Color4B cloth) {
  return Swatch(96, 64, [cloth](int x, int y) {
    const int frame = x / 48;
    x %= 48;
    const bool pole = x >= 22 && x <= 25 && (y >= 40 || (y >= 3 && y <= 8));
    const bool crossbar = x >= 8 && x <= 42 && y >= 6 && y <= 8;
    if (pole || crossbar) return Color4B(223, 191, 137, 255);
    if (x < 11 || x > 40 || y < 8 || y > 43 - std::abs(x - 25) / 3 + frame)
      return Color4B(0, 0, 0, 0);
    if (std::abs(x - 25) + std::abs(y - 25 - frame) < 6) return Color4B(0, 0, 0, 0);
    if (y < 11 || x > 37) return Color4B(236, 200, 142, 255);
    return cloth;
  });
}

class Preview final : public HD2DSceneBase {
 public:
  bool init() override {
    if (!HD2DSceneBase::init()) return false;
    auto* tile = Swatch(32, 32, [](int x, int y) {
      const int col = (x + (y / 8 % 2) * 8) % 16;
      if (col == 0 || y % 8 == 0) return Color4B(44, 55, 65, 255);
      const int speckle = (x * 11 + y * 7) % 8;
      return Color4B(89 + speckle, 97 + speckle, 109 + speckle, 255);
    });
    if (!AddTerrain({{-8, -4, 16, 8}, -.55f, 0, 0}, tile) ||
        !AddTerrain({{-6, -4, 4, 1.5f}, 0, .58f, .58f}, tile) ||
        !AddTerrain({{-6, -2.5f, 4, 1}, 0, 0, .58f}, tile))
      return false;
    SetView({0, .66f, 0}, 10.2f, 35);
    const std::array<Color4B, 4> colors = {
        Color4B(76, 161, 220, 255), {151, 103, 205, 255}, {194, 76, 55, 255}, {117, 172, 82, 255}};
    for (int i = 0; i < 4; ++i) {
      StandeeArt art{Flag(colors[i]), 2, i == 2 ? 23.f : i == 3 ? 43.f : 32.f};
      auto* piece = AddPiece(PickKind::kActor, i, art, BattleSlot(i < 2, i % 2, 2));
      if (!piece) return false;
      piece->SetAmbient({.92f, .95f, 1.f});
    }
    for (float x : {-4.7f, 4.7f}) {
      AddWorldNode(MakeBrazierGlow(RadialTexture(), {x, .7f, -2}, 1.6f, true));
      AddWorldNode(MakeParticles(Weather::kEmbers, RadialTexture(), {x, .65f, -2}, .1f));
    }
    AddWorldNode(MakeParticles(Weather::kSnow, RadialTexture(), {0, 4, -2.8f}, 5));
    RefreshBattle();
    SetMapSnapshot({10, exploration::OvertimeLevel::kNone, {}});
    ui::Text(HudRoot(), "空格 演示动作　T 超时　1 / 2 英雄人数　点击 选敌", 8, 55, 9, 0xd5dce3);
    auto* keys = EventListenerKeyboard::create();
    keys->onKeyPressed = [this](EventKeyboard::KeyCode key, Event*) {
      using Key = EventKeyboard::KeyCode;
      if (key == Key::KEY_SPACE) Strike(2);
      if (key == Key::KEY_1 || key == Key::KEY_2) {
        allies_ = key == Key::KEY_1 ? 1 : 2;
        RefreshBattle();
      }
      if (key == Key::KEY_T) {
        tier_ = (tier_ + 1) % 4;
        const auto tier = static_cast<exploration::OvertimeLevel>(tier_);
        SetMapSnapshot({tier_ == 0 ? 10 : 0, tier, {}});
        std::vector<exploration::MapEvent> cues{exploration::OvertimeTierChangedEvent{tier}};
        if (tier_ == 2) cues.emplace_back(exploration::BossRoarCutsceneEvent{2});
        ConsumeMapEvents(cues);
      }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, this);
    auto* touch = EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](Touch* t, Event*) {
      const auto hit = Pick(t->getLocation(), PickKind::kActor);
      if (!hit || hit->id < 2) return false;
      Strike(hit->id);
      return true;
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    return true;
  }

 private:
  void RefreshBattle() {
    BattleSnapshot frame;
    frame.actors = {
        {0, 32, 36, 4, 0},
        {2, 72, 80, 0, 2, turn_ % 2 ? IntentIcon::kBlock : IntentIcon::kAttack, turn_ % 2 ? 6 : 12},
        {3, 9, 11, 0, 0, IntentIcon::kAttack, 3}};
    if (allies_ == 2) frame.actors.push_back({1, 24, 24, 0, 0});
    frame.hand = {{"斩击", 1}, {"举盾", 1}, {"施法", 2}};
    frame.energy = 2;
    frame.max_energy = 3;
    Plant(Piece(PickKind::kActor, 0), BattleSlot(true, 0, allies_));
    SetBattleSnapshot(frame);
  }
  void Strike(int target) {
    static constexpr std::string_view kTags[] = {"MeleeAttack", "Rush", "Defend", "SkillCast",
                                                 "BuffPower"};
    const Motion motion = MotionFromActionTag(kTags[turn_++ % 5]);
    QueueBattle({0,
                 target,
                 motion,
                 motion == Motion::kStrike || motion == Motion::kRush,
                 {"选中目标 " + std::to_string(target)}});
    RefreshBattle();
  }
  int allies_ = 2, turn_ = 0, tier_ = 0;
};
}  // namespace

Scene* NewPreview(std::function<void(int)> on_boss_roar) {
  auto* scene = new Preview();
  if (!scene->init()) {
    scene->release();
    return nullptr;
  }
  scene->on_boss_roar = std::move(on_boss_roar);
  scene->autorelease();
  return scene;
}
}  // namespace arena::hd2d
