#include <array>
#include <cmath>
#include <cstdio>
#include <functional>

#include "cocos2d.h"
#include "glfw3.h"
#include "view/hd2d/hd2d_scene_base.h"

namespace {
namespace backend = cocos2d::backend;
using arena::hd2d::HD2DSceneBase;
using arena::hd2d::PickKind;
using arena::hd2d::StandeeArt;
using cocos2d::Application;
using cocos2d::Camera;
using cocos2d::CameraFlag;
using cocos2d::Color4B;
using cocos2d::Color4F;
using cocos2d::Director;
using cocos2d::DrawNode;
using cocos2d::EventCustom;
using cocos2d::GLViewImpl;
using cocos2d::RefPtr;
using cocos2d::Texture2D;
using cocos2d::Vec2;

Texture2D* Sheet(Color4B color, bool hole = false) {
  std::array<Color4B, 32 * 32> pixels;
  pixels.fill(color);
  if (hole) {
    for (int y = 11; y < 21; ++y)
      for (int x = 11; x < 21; ++x) pixels[y * 32 + x].a = 0;
  }
  auto* t = new Texture2D();
  if (!t->initWithData(pixels.data(), sizeof(pixels), backend::PixelFormat::RGBA8888, 32, 32,
                       {32, 32})) {
    t->release();
    return nullptr;
  }
  t->autorelease();
  return t;
}

class FrameTest final : public Application {
 public:
  int result = 1;
  void applicationDidEnterBackground() override {}
  void applicationWillEnterForeground() override {}
  bool applicationDidFinishLaunching() override {
    glfwInit();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    auto* view = GLViewImpl::createWithRect("HD2D framebuffer test", {0, 0, 320, 180});
    if (!view) return false;
    auto* director = Director::getInstance();
    director->setOpenGLView(view);
    view->setDesignResolutionSize(320, 180, ResolutionPolicy::SHOW_ALL);
    director->setProjection(Director::Projection::_2D);
    director->setDisplayStats(false);
    auto* scene = HD2DSceneBase::Create();
    if (!scene) return false;
    scene->SetView({0, 1, 0}, 7.f, 35.f);
    RefPtr<Texture2D> front = Sheet({230, 52, 41, 255}, true);
    RefPtr<Texture2D> back = Sheet({48, 230, 72, 255});
    if (!scene->AddTerrain({{-4, -3, 8, 6}, -.3f, 0, 0}, Sheet({105, 112, 129, 255})) ||
        !scene->AddPiece(PickKind::kActor, 11, {front, 1, 16, false, 0}, {0, 0, .25f}) ||
        !scene->AddPiece(PickKind::kActor, 12, {back, 1, 16, false, 0}, {0, 0, -.25f}))
      return false;
    auto* swatch = DrawNode::create();
    swatch->drawSolidRect({260, 28}, {282, 45}, Color4F(Color4B(35, 170, 248, 255)));
    scene->HudRoot()->addChild(swatch);
    scene->SetMapSnapshot({10, exploration::OvertimeLevel::kNone, {}});
    director->runWithScene(scene);
    Camera* camera = nullptr;
    std::function<void()> measure;
    director->getEventDispatcher()->addCustomEventListener(Director::EVENT_AFTER_DRAW,
                                                           [&](EventCustom*) {
                                                             if (measure) measure();
                                                           });
    director->mainLoop(1.f / 60);
    for (auto* c : scene->getCameras())
      if (c->getCameraFlag() == CameraFlag::USER1) camera = c;
    if (!camera) return false;
    Color4B hole, solid, hud, ground;
    measure = [&] {
      hole = Sample(camera->projectGL({0, 1, .25f}));
      solid = Sample(camera->projectGL({.68f, 1, .25f}));
      ground = Sample(camera->projectGL({-1.8f, 0, .1f}));
      hud = Sample({270, 36});
    };
    director->mainLoop(1.f / 60);
    Print("hole", hole);
    Print("solid", solid);
    Print("floor", ground);
    Print("HUD", hud);
    const auto hit = scene->Pick(camera->projectGL({0, 1, .25f}), PickKind::kActor);
    if (!hit || hit->id != 11 || hole.g < 170 || solid.r < 150 || solid.g > 85 || ground.b < 95 ||
        ground.r < 65 || hud != Color4B(35, 170, 248, 255))
      return false;
    // The actor behind the hole was submitted last. Change only the world grade.
    const auto neutral = hole;
    scene->Piece(PickKind::kActor, 11)->FlashHit();
    director->mainLoop(.016f);
    if (solid.g < 160 || std::abs(hole.g - neutral.g) > 3) return false;
    scene->SetMapSnapshot({0, exploration::OvertimeLevel::kTier2Lockdown, {}});
    for (int i = 0; i < 12; ++i) director->mainLoop(.1f);
    Print("lockdown hole", hole);
    if (hole.g >= neutral.g * .65f || hud != Color4B(35, 170, 248, 255)) return false;
    // Force letterboxing and target recreation, then sample the same design coordinates.
    view->setWindowed(480, 320);
    view->setDesignResolutionSize(320, 180, ResolutionPolicy::SHOW_ALL);
    director->mainLoop(.016f);
    director->mainLoop(.016f);
    if (solid.r < 145 || hole.g < 65 || hud != Color4B(35, 170, 248, 255)) return false;
    measure = {};
    scene->SetBattleSnapshot({});
    scene->SetView({0, 0, 0}, 25, 45);
    exploration::ChapterMapConfig config;
    for (int i = 0; i < 25; ++i) {
      exploration::MapNode node{};
      node.position = {float(i % 5 - 2) * 2.f, 0, float(i / 5 - 2) * 2.f};
      config.nodes.push_back(node);
    }
    exploration::MapEdge edge{};
    edge.from = 0;
    edge.to = 1;
    edge.breakable = true;
    edge.roadblock_position = {-3, 0, -4};
    config.edges.push_back(edge);
    const auto art = [&](const auto&) { return StandeeArt{back, 1, 64, false, 0}; };
    RefPtr<Texture2D> road_tile = Sheet({240, 148, 45, 255});
    if (!scene->BuildMap(config, art, art, road_tile, .6f)) return false;
    director->mainLoop(.016f);
    for (int i = 0; i < 25; ++i) {
      const auto p = config.nodes[i].position;
      auto id = scene->Pick(camera->projectGL({p.x, .25f, p.z}), PickKind::kMapNode);
      auto head = scene->ProjectHead(PickKind::kMapNode, i);
      if (!id || id->id != i || !head || head->distance(camera->projectGL({p.x, .5f, p.z})) > .01f)
        return false;
    }
    const auto road = camera->projectGL({-3, .25f, -4});
    scene->SetMapSnapshot({10, exploration::OvertimeLevel::kNone, {true}});
    if (!scene->Pick(road, PickKind::kRoadblock)) return false;
    scene->SetMapSnapshot({10, exploration::OvertimeLevel::kNone, {false}});
    if (scene->Pick(road, PickKind::kRoadblock)) return false;
    measure = [&] { solid = Sample(camera->projectGL({-3, .025f, -4})); };
    director->mainLoop(.016f);
    Print("road", solid);
    if (solid.r < 150 || solid.g < 90 || solid.b > 80) return false;
    int roars = 0;
    scene->on_boss_roar = [&](int) { ++roars; };
    scene->ConsumeMapEvents({exploration::BossRoarCutsceneEvent{24}});
    scene->SetMapSnapshot({0, exploration::OvertimeLevel::kTier3BossChase, {false}});
    if (roars != 1) return false;
    const exploration::ExplorationEngine live_map(exploration::FirstChapterMap(), 42);
    if (!scene->BuildMap(live_map.config(), art, art, road_tile)) return false;
    scene->SetMapSnapshot(arena::hd2d::ReadMap(live_map));
    for (size_t i = 0; i < live_map.blocked().size(); ++i) {
      auto* block = scene->Piece(PickKind::kRoadblock, static_cast<int>(i));
      if ((block && block->isVisible()) != live_map.blocked()[i]) return false;
    }
    // One source texel per screen pixel on a camera-facing, full-screen 3D test card.
    std::array<Color4B, 320> stripes;
    for (size_t x = 0; x < stripes.size(); ++x)
      stripes[x] = x >= 280 || x % 2 == 0 ? Color4B::WHITE : Color4B::BLACK;
    auto* pattern = new Texture2D();
    if (!pattern->initWithData(stripes.data(), sizeof(stripes), backend::PixelFormat::RGBA8888, 320,
                               1, {320, 1})) {
      pattern->release();
      return false;
    }
    pattern->autorelease();
    arena::hd2d::SetPixelSampler(pattern);
    auto* card = arena::hd2d::WorldSprite::Create(pattern, true);
    if (!card) return false;
    const auto lower_left = camera->unprojectGL({0, 0, .8f});
    card->setAnchorPoint({0, 0});
    card->setPosition3D(lower_left);
    card->setRotationQuat(camera->getRotationQuat());
    card->setScaleX(lower_left.distance(camera->unprojectGL({320, 0, .8f})) / 320);
    card->setScaleY(lower_left.distance(camera->unprojectGL({0, 180, .8f})));
    scene->AddWorldNode(card);
    view->setWindowed(320, 180);
    view->setDesignResolutionSize(320, 180, ResolutionPolicy::SHOW_ALL);
    int middle = 0, top = 0, bottom = 0, corner = 0;
    measure = [&] {
      auto contrast = [](float y) {
        return std::abs(Sample({159.5f, y}).r - Sample({160.5f, y}).r);
      };
      middle = contrast(90.5f);
      top = contrast(176.5f);
      bottom = contrast(3.5f);
      corner = Sample({314.5f, 4.5f}).r;
    };
    director->mainLoop(.016f);
    director->mainLoop(.016f);
    std::printf("stripe contrast middle / top / bottom %d / %d / %d, white corner %d\n", middle,
                top, bottom, corner);
    if (middle < 190 || top > middle / 2 || bottom > middle / 2 || corner < 100 ||
        corner > middle - 25)
      return false;
    std::puts(
        "25 projected picks, configured roads, seeded blocks, resize and grade isolation passed.");
    result = 0;
    return false;
  }

 private:
  static Color4B Sample(Vec2 point) {
    const auto vp = Camera::getDefaultViewport();
    Color4B color;
    glReadPixels(static_cast<int>(vp.x + point.x * vp.w / 320),
                 static_cast<int>(vp.y + point.y * vp.h / 180), 1, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                 &color);
    return color;
  }
  static void Print(const char* label, Color4B color) {
    std::printf("%s RGB %d %d %d\n", label, color.r, color.g, color.b);
  }
};
}  // namespace
int main() {
  FrameTest test;
  test.run();
  return test.result;
}
