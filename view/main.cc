#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "cocos2d.h"

#include <windows.h>

#include "view/battle_scene.h"
#include "view/chapter_scene.h"
#include "view/menu_preferences.h"
#include <string_view>

namespace {
class BattleApplication final : public cocos2d::Application {
 public:
  bool applicationDidFinishLaunching() override {
    auto* director = cocos2d::Director::getInstance();
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int scale = (work.right - work.left >= 1296 &&
                       work.bottom - work.top >= 760) ? 2 : 1;
    arena::MenuPreferences prefs;
    prefs.Load();
    const int width = prefs.window_width ? prefs.window_width : 640 * scale;
    const int height = prefs.window_height ? prefs.window_height : 360 * scale;
    auto context = cocos2d::GLView::getGLContextAttrs();
    context.multisamplingCount = 4;
    cocos2d::GLView::setGLContextAttrs(context);
    auto* view = cocos2d::GLViewImpl::createWithRect(
        "Deck Adventure | Battle Room", cocos2d::Rect(0, 0, width, height),
        1.0f, true);
    if (!view) {
      context.multisamplingCount = 0;
      cocos2d::GLView::setGLContextAttrs(context);
      view = cocos2d::GLViewImpl::createWithRect(
          "Deck Adventure | Battle Room", cocos2d::Rect(0, 0, width, height),
          1.0f, true);
    }
    if (!view) return false;
    director->setOpenGLView(view);
    if (prefs.fullscreen) view->setFullscreen();
    view->setDesignResolutionSize(640, 360, ResolutionPolicy::SHOW_ALL);
    director->setProjection(cocos2d::Director::Projection::_2D);
    director->setDisplayStats(false);
    director->setAnimationInterval(1.0 / 60);
    const bool training=std::wstring_view(GetCommandLineW()).find(L"--training")!=std::wstring_view::npos;
    director->runWithScene(training?arena::NewBattleScene():arena::NewChapterScene());
    return true;
  }

  void applicationDidEnterBackground() override {
    cocos2d::Director::getInstance()->stopAnimation();
  }
  void applicationWillEnterForeground() override {
    cocos2d::Director::getInstance()->startAnimation();
  }
};
}  // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
  SetProcessDPIAware();
  BattleApplication application;
  return application.run();
}
