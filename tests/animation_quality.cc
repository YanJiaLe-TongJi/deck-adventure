#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "cocos2d.h"
#include "glfw3.h"
#include "view/presentation3d/visual_registry.h"

namespace {
using namespace cocos2d;
namespace art = arena::p3d;

float Distance(const Mat4& a, const Mat4& b) {
  float d = 0;
  for (int i = 0; i < 16; ++i) d = std::max(d, std::abs(a.m[i] - b.m[i]));
  return d;
}

bool Check(const char* id) {
  auto* model = Sprite3D::create(art::Actor(id).model);
  if (!model || !model->getSkeleton()) return false;
  auto* head = model->getSkeleton()->getBoneByName("Head");
  auto* tip = model->getSkeleton()->getBoneByName("TipL");
  if (!head || !tip) return false;
  for (const char* name : {"Idle", "Walk", "MeleeAttack", "RangedOrMagicAttack", "Hit", "Defend",
                           "SkillCast", "BuffPower", "Victory", "Death"}) {
    auto* take = art::MakeAnimation(id, name);
    if (!take || take->getQuality() != Animate3DQuality::QUALITY_HIGH) return false;
    take->startWithTarget(model);
    auto pose = [&](float time) {
      take->update(time);
      model->getSkeleton()->updateBoneMatrix();
      return std::array<Mat4, 2>{head->getWorldMat(), tip->getWorldMat()};
    };
    const auto first = pose(0);
    auto last = first;
    // Sample twice as often as the authored idle keys. Nearest-key playback freezes
    // every other sample even when a file contains enough keys for a 60 Hz screen.
    const int samples = std::max(10, static_cast<int>(std::ceil(take->getDuration() * 120)));
    int moving = 0;
    for (int i = 1; i <= samples; ++i) {
      const auto now = pose(static_cast<float>(i) / samples);
      if (std::max(Distance(last[0], now[0]), Distance(last[1], now[1])) > 1.e-6f) ++moving;
      last = now;
    }
    take->stop();
    if (std::string(name) == "Idle") {
      const float seam = std::max(Distance(first[0], last[0]), Distance(first[1], last[1]));
      std::printf("%s  idle %d/%d advancing samples at 120 Hz, seam %.7f\n", id, moving, samples,
                  seam);
      if (moving != samples || seam > .001f) return false;
    } else if (moving < samples * .72f) {
      std::fprintf(stderr, "%s %s only moved on %d/%d samples\n", id, name, moving, samples);
      return false;
    }
  }
  return true;
}

class Probe final : public Application {
 public:
  int result = 1;
  void applicationDidEnterBackground() override {}
  void applicationWillEnterForeground() override {}
  bool applicationDidFinishLaunching() override {
    glfwInit();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    auto* view = GLViewImpl::createWithRect("Skeletal playback check", {0, 0, 64, 64});
    if (!view) return false;
    Director::getInstance()->setOpenGLView(view);
    FileUtils::getInstance()->addSearchPath("Resources", true);
    for (const char* id : {"ironclad", "LEAF_SLIME_M", "BYRDONIS", "HAUNTED_SHIP", "training_enemy",
                           "THE_INSATIABLE", "BRUTE_RUBY_RAIDER", "SLUMBERING_BEETLE", "QUEEN"})
      if (!Check(id)) return false;
    result = 0;
    return false;
  }
};
}  // namespace

int main() {
  Probe probe;
  probe.run();
  return probe.result;
}
