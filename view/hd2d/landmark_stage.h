#ifndef DECK_ADVENTURE_VIEW_HD2D_LANDMARK_STAGE_H_
#define DECK_ADVENTURE_VIEW_HD2D_LANDMARK_STAGE_H_

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "cocos2d.h"
#include "core/exploration/exploration.h"

namespace arena::hd2d {
class BlockStage;
class TownStage;
// Route each map to its authored blocks, perspective town or painted landmarks.
class LandmarkStage final : public cocos2d::Node {
 public:
  static LandmarkStage* Attach(cocos2d::Scene* scene);
  ~LandmarkStage() override;
  bool Supports(const exploration::ChapterMapConfig& map) const;
  void Show(const exploration::ExplorationEngine& map, int site, bool show_party = true);
  void Hide();
  cocos2d::Rect BattleArea(const exploration::ExplorationEngine& map) const;
  cocos2d::Vec2 Point(const exploration::ChapterMapConfig& map, int site, int target) const;
  cocos2d::Vec2 Roadblock(const exploration::ChapterMapConfig& map,
                          const exploration::MapEdge& edge) const;
  int Pick(const exploration::ChapterMapConfig& map, int site, cocos2d::Vec2 point) const;
  void Travel(const exploration::ExplorationEngine& map,
              const std::vector<exploration::MapEvent>& events, bool fast, bool from_closeup,
              const std::function<void(int)>& alert, std::function<void()> arrived);
  void update(float dt) override;

 private:
  struct Location {
    cocos2d::Vec2 pin;
    cocos2d::Vec2 ally_floor, enemy_floor;
    std::unordered_map<std::string, cocos2d::Vec2> exits;
  };
  bool Load();
  void SetArt(const std::string& key);
  void ReleaseLocation(const std::string& key);
  std::unordered_map<std::string, Location> locations_;
  std::string map_id_, art_;
  cocos2d::Rect frame_;
  cocos2d::Camera* camera_ = nullptr;
  BlockStage* blocks_ = nullptr;
  TownStage* town_ = nullptr;
  cocos2d::Sprite* surface_ = nullptr;
  cocos2d::DrawNode* trail_ = nullptr;
  cocos2d::backend::Program* program_ = nullptr;
  cocos2d::backend::UniformLocation time_uniform_, grade_uniform_;
  float clock_ = 0, grade_ = 0, target_grade_ = 0;
};
}  // namespace arena::hd2d
#endif  // DECK_ADVENTURE_VIEW_HD2D_LANDMARK_STAGE_H_
