#pragma once

#include <deque>
#include <functional>

#include "cocos2d.h"
#include "core/exploration/exploration.h"

namespace cocos2d {
class CameraBackgroundColorBrush;
}
namespace arena::presentation3d {

class DioramaMapScene3D final : public cocos2d::Node {
 public:
  static DioramaMapScene3D* Attach(cocos2d::Scene* scene);
  void Show(const exploration::ExplorationEngine& map, bool battle_site = false);
  void Hide();
  int PickNode(cocos2d::Vec2 screen) const;
  int PickRoadblock(cocos2d::Vec2 screen) const;
  cocos2d::Vec2 ScreenPoint(int node) const;
  void ZoomAt(cocos2d::Vec2 screen, float wheel);
  void Play(const std::vector<exploration::MapEvent>& events, bool fast,
            std::function<void(int)> alert, std::function<void()> arrived);
  void update(float dt) override;

 private:
  struct Cue {
    float duration;
    std::function<void(float)> sample;
    std::function<void()> begin;
  };
  void Build();
  int Pick(cocos2d::Vec2 screen, bool roadblocks) const;
  void Pose(cocos2d::Vec3 focus, float distance);
  void Light(float level);
  void Travel(cocos2d::Sprite3D* piece, const std::string& actor, const std::vector<int>& nodes,
              bool chase);
  void Slide(cocos2d::Sprite3D* piece, const std::string& actor, int from, int to, bool chase);
  cocos2d::Vec3 At(int id) const;
  std::shared_ptr<const exploration::ChapterMapConfig> config_;
  cocos2d::Camera* camera_ = nullptr;
  cocos2d::CameraBackgroundColorBrush* sky_ = nullptr;
  cocos2d::Node* scenery_ = nullptr;
  cocos2d::Sprite3D* baked_landscape_ = nullptr;
  cocos2d::AmbientLight* ambient_ = nullptr;
  cocos2d::DirectionLight* sun_ = nullptr;
  cocos2d::PointLight* fire_ = nullptr;
  cocos2d::Sprite3D *hero_ = nullptr, *boss_ = nullptr, *wave_ = nullptr, *beacon_ = nullptr;
  std::vector<cocos2d::Sprite3D*> markers_;
  std::vector<cocos2d::Node*> blocks_, trails_;
  std::deque<Cue> cues_;
  std::function<void()> arrived_;
  cocos2d::Vec3 home_, map_focus_;
  float map_scale_ = 1.f;
  float home_distance_ = 165, elapsed_ = 0, speed_ = 1;
  bool beginning_ = true;
};
}  // namespace arena::presentation3d
