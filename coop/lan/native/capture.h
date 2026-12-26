#pragma once

// The off-screen test alone can opt into recording its own back buffer.
// No system capture, encoder or file output in an ordinary play session.
#include <chrono>
#include <filesystem>
#include <fstream>
#include <vector>

namespace lan {
class CaptureFrames {
 public:
  void Enable(cocos2d::Scene* scene, const std::filesystem::path& dir) {
    if (!std::filesystem::exists(dir / "record")) return;
    pixels_.resize(1280 * 720 * 4);
    raw_.open(dir / "battle.rgba", std::ios::binary | std::ios::trunc);
    if (!raw_) throw std::runtime_error("Cannot create capture file");
    auto* listener = cocos2d::EventListenerCustom::create(cocos2d::Director::EVENT_AFTER_DRAW,
        [this](cocos2d::EventCustom*) { Frame(); });
    scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(listener, scene);
  }

  double Seconds() const {
    return frames_==0 ? 0 : std::chrono::duration<double>(Clock::now()-start_).count();
  }

 private:
  using Clock = std::chrono::steady_clock;
  void Frame() {
    if (frames_ >= 450 || !raw_) return;
    const auto now = Clock::now();
    if (frames_ == 0) start_ = now;
    int target = std::min(449, int(30 * std::chrono::duration<double>(now - start_).count()));
    if (frames_ > target) return;
    glReadPixels(0, 0, 1280, 720, GL_RGBA, GL_UNSIGNED_BYTE, pixels_.data());
    for (; frames_ <= target; ++frames_) raw_.write(pixels_.data(), pixels_.size());
  }
  int frames_ = 0;
  Clock::time_point start_{};
  std::ofstream raw_;
  std::vector<char> pixels_;
};
}  // namespace lan
