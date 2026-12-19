#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "cocos2d.h"

namespace arena::presentation3d {

enum class Stage { kBattle, kBoss, kFork, kSelection, kShop, kTreasure, kCamp, kStudy };

struct Actor {
  int id;
  std::string model;
  bool ally;
  bool alive;
};

struct Route {
  int id;
  std::string kind;
};

// Scene-owned. All positions returned to the HUD use logical design points.
class World3D final : public cocos2d::Node {
 public:
  static World3D* Attach(cocos2d::Scene* scene);
  ~World3D() override;
  void setVisible(bool visible) override;
  void SetStage(Stage stage, const std::string& region = "glory");
  bool PickLandmark(cocos2d::Vec2 point) const;
  void OpenLandmark(bool open);
  void SetBattleArea(cocos2d::Rect area);
  void SetActors(const std::vector<Actor>& actors);
  void SetRoutes(const std::vector<Route>& routes);
  int PickActor(cocos2d::Vec2 point) const;
  int PickRoute(cocos2d::Vec2 point) const;
  cocos2d::Vec2 HeadPoint(int actor_id) const;
  cocos2d::Rect ActorBounds(int actor_id) const;
  cocos2d::Vec2 RoutePoint(int route_id) const;
  void Highlight(int actor_id);
  void Play(int source_id, int target_id, const std::string& action, const std::string& vfx,
            int amount = -1);
  void PlayGroup(int source_id, const std::vector<std::pair<int, int>>& targets,
                 const std::string& action, const std::string& vfx);
  void SetPlaybackSpeed(float speed);
  void Skip();
  void WalkTo(int route_id, std::function<void()> done);

 private:
  World3D();
  void update(float dt) override;
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace arena::presentation3d
