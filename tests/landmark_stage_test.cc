#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "cocos2d.h"
#include "glfw3.h"
#include "view/hd2d/landmark_stage.h"

namespace {
using namespace cocos2d;
namespace ex = exploration;

void Check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "Landmark stage failed: %s\n", what);
    std::exit(1);
  }
}

class LandmarkTest final : public Application {
 public:
  int result = 1;
  void applicationDidEnterBackground() override {}
  void applicationWillEnterForeground() override {}
  bool applicationDidFinishLaunching() override {
    glfwInit();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    auto* view = GLViewImpl::createWithRect("Landmark test", {0, 0, 640, 360});
    Check(view, "OpenGL view");
    auto* director = Director::getInstance();
    director->setOpenGLView(view);
    view->setDesignResolutionSize(640, 360, ResolutionPolicy::SHOW_ALL);
    director->setProjection(Director::Projection::_2D);
    director->setDisplayStats(false);
    auto* scene = Scene::create();
    auto* stage = arena::hd2d::LandmarkStage::Attach(scene);
    ex::ExplorationEngine map(ex::FirstChapterMap(), 42);
    const auto& cfg = map.config();
    Check(stage && stage->Supports(cfg), "default campaign routed to landmarks");
    auto mismatch = cfg;
    mismatch.nodes.front().key = "missing_site";
    Check(!stage->Supports(mismatch), "unmatched site rejected");
    mismatch = cfg;
    mismatch.edges.front().to = cfg.boss;
    Check(!stage->Supports(mismatch), "unmatched exit rejected");
    mismatch = cfg;
    mismatch.edges.front().breakable = true;
    mismatch.edges.front().roadblock_prop_id = "missing_pin";
    Check(!stage->Supports(mismatch), "unmatched roadblock rejected");

    director->runWithScene(scene);
    auto cameras = [scene](int world, int screen) {
      for (auto* camera : scene->getCameras()) {
        if (!camera->isVisible()) continue;
        if (camera->getCameraFlag() == CameraFlag::USER1) --world;
        if (camera->getCameraFlag() == CameraFlag::USER3) --screen;
      }
      return world == 0 && screen == 0;
    };
    // Sample the drawn frame before swapping buffers. A failed set can leave only a clear color.
    bool sample = false, drawn = false;
    auto* listener = director->getEventDispatcher()->addCustomEventListener(
        Director::EVENT_AFTER_DRAW, [&](EventCustom*) {
          if (!sample) return;
          std::array<Color4B, 256> row;
          const auto vp = Camera::getDefaultViewport();
          glReadPixels(int(vp.x + vp.w / 2) - 128, int(vp.y + vp.h / 2), 256, 1, GL_RGBA,
                       GL_UNSIGNED_BYTE, row.data());
          drawn = std::any_of(row.begin(), row.end(), [&](Color4B c) { return c != row[0]; });
        });
    auto render = [&](int frames) {
      drawn = false;
      for (int i = 0; i < frames; ++i) {
        sample = i == frames - 1;
        director->mainLoop(.05f);
      }
      return drawn;
    };
    stage->Show(map, -1);
    Check(render(2) && cameras(0, 1), "overview");
    for (int i = 0; i < int(cfg.nodes.size()); ++i)
      Check(stage->Pick(cfg, -1, stage->Point(cfg, -1, i)) == i, cfg.nodes[i].key.c_str());
    Check(stage->Pick(cfg, -1, {560, 180}) == -1, "sidebar excluded");
    for (const auto& edge : cfg.edges)
      if (edge.breakable)
        Check(Rect(0, 0, 535, 360).containsPoint(stage->Roadblock(cfg, edge)), "roadblock");

    Check(map.StepMove(1) && map.phase() == ex::Phase::kBattle, "walk to encounter");
    int arrivals = 0;
    stage->Travel(map, map.TakeEvents(), true, false, [](int) {}, [&] { ++arrivals; });
    Check(render(16) && arrivals == 1 && cameras(1, 1), "travel to battle");
    Check(stage->BattleArea(map).size.width > 0, "battle layout");
    Check(map.ResolveBattle(true) && map.StepMove(cfg.start), "walk back from encounter");
    stage->Travel(map, map.TakeEvents(), false, true, [](int) {}, [&] { ++arrivals; });
    Check(render(9) && arrivals == 2 && cameras(1, 1), "travel from close-up");
    for (int site = 0; site < int(cfg.nodes.size()); ++site) {
      stage->Show(map, site, false);
      Check(render(9) && cameras(1, 1), cfg.nodes[site].key.c_str());
      for (int to = 0; to < int(cfg.nodes.size()); ++to)
        if (cfg.FindEdge(site, to) >= 0)
          Check(stage->Pick(cfg, site, stage->Point(cfg, site, to)) == to, "close-up exit");
    }

    const auto json = FileUtils::getInstance()->getStringFromFile("maps/chapter1_streets_v4.json");
    ex::ExplorationEngine old(
        std::make_shared<const ex::ChapterMapConfig>(ex::ParseChapterMap(json)), 42);
    Check(stage->Supports(old.config()), "legacy street map");
    stage->Show(old, -1);
    Check(render(2) && cameras(0, 1), "legacy overview");
    stage->Show(map, map.current(), false);
    Check(render(2) && cameras(1, 1), "return to campaign");
    stage->Hide();
    Check(cameras(0, 0), "hidden cameras");
    director->getEventDispatcher()->removeEventListener(listener);
    result = 0;
    return false;
  }
};
}  // namespace

int main() {
  LandmarkTest test;
  test.run();
  return test.result;
}
