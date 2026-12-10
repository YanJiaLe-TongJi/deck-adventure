#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

#include <filesystem>
#include <string_view>

#include "chapter/valley.h"
#include "cocos2d.h"
#include "view/battle_scene.h"
#include "view/chapter_scene.h"
#include "view/hd2d/preview.h"
#include "view/menu_preferences.h"

namespace {
class BattleApplication final : public cocos2d::Application {
 public:
  bool applicationDidFinishLaunching() override {
    wchar_t executable[32768];
    const auto length = GetModuleFileNameW(nullptr, executable, 32768);
    try {
      if (length && length < 32768)
        act::LoadValleyMapFile(std::filesystem::path(executable).parent_path() /
                               L"Resources/maps/chapter1_map.json");
    } catch (const std::exception& error) {
      MessageBoxA(nullptr, error.what(), "Invalid chapter map", MB_OK | MB_ICONERROR);
      return false;
    }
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
    if (std::wstring_view(GetCommandLineW()).find(L"--hd2d-preview") != std::wstring_view::npos) {
      auto* preview = arena::hd2d::NewPreview([](int) {
        const auto path = std::filesystem::u8path(
            cocos2d::FileUtils::getInstance()->fullPathForFilename("3d/valley/warning.wav"));
        PlaySoundW(path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
      });
      if (!preview) return false;
      director->runWithScene(preview);
    } else {
      director->runWithScene(training ? arena::NewBattleScene() : arena::NewChapterScene());
    }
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
