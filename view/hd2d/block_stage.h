#ifndef DECK_ADVENTURE_VIEW_HD2D_BLOCK_STAGE_H_
#define DECK_ADVENTURE_VIEW_HD2D_BLOCK_STAGE_H_
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include "core/exploration/exploration.h"
#include "view/hd2d/hd2d_post_process_pass.h"

namespace arena::hd2d {
class BlockStage final : public cocos2d::Node {
 public:
  static BlockStage* Attach(cocos2d::Scene* scene);
  bool Supports(const exploration::ChapterMapConfig& map) const;
  void Show(const exploration::ExplorationEngine& map, int site, bool show_party);
  void Hide();
  cocos2d::Vec2 Point(const exploration::ChapterMapConfig& map, int site, int target) const;
  cocos2d::Vec2 Roadblock(const exploration::MapEdge& edge) const;
  void Travel(const exploration::ExplorationEngine& map, const std::vector<exploration::MapEvent>& events,
              bool fast, bool close, const std::function<void(int)>& alert, std::function<void()> arrived);
  void update(float dt) override;
  void visit(cocos2d::Renderer* renderer, const cocos2d::Mat4& parent, uint32_t flags) override;

 private:
  struct Site {
    cocos2d::Vec2 pin;
    std::unordered_map<std::string,cocos2d::Vec2> exits;
  };
  struct Lamp {
    cocos2d::Vec3 position;
    float power, phase;
    bool window;
    WorldSprite* halo=nullptr;
    WorldSprite* ember=nullptr;
  };
  struct Clock {
    cocos2d::backend::ProgramState* state;
    cocos2d::backend::UniformLocation location;
  };
  bool LoadAtlas();
  bool LoadSet(const std::string& key);
  void ReleaseSet();
  void Swap(const std::string& key);
  void Request(const std::string& key);
  void SetActorsVisible();
  void Snapshot(const exploration::ExplorationEngine& map, int site, bool show_party);
  cocos2d::Vec2 OnMap(cocos2d::Vec2 pixel) const;
  std::unordered_map<std::string,Site> sites_;
  std::unordered_map<std::string,cocos2d::Vec2> block_pins_;
  std::unordered_map<std::string,bool> closed_;
  std::unordered_map<std::string,cocos2d::Node*> barriers_;
  std::vector<Lamp> lamps_;
  std::vector<Clock> clocks_;
  cocos2d::RefPtr<cocos2d::backend::Program> program_;
  cocos2d::RefPtr<cocos2d::Texture2D> radial_;
  cocos2d::Node* set_=nullptr;
  cocos2d::Node* party_=nullptr;
  cocos2d::Node* wheel_=nullptr;
  cocos2d::Node* sails_=nullptr;
  WorldSprite* shadow_=nullptr;
  cocos2d::Camera* camera_=nullptr;
  cocos2d::Camera* screen_=nullptr;
  HD2DPostProcessPass* post_=nullptr;
  cocos2d::Sprite* overview_=nullptr;
  cocos2d::LayerColor* curtain_=nullptr;
  cocos2d::DrawNode* cue_=nullptr;
  cocos2d::backend::UniformLocation atlas_time_,atlas_grade_;
  cocos2d::Rect frame_;
  cocos2d::Vec2 image_size_;
  float time_=0,grade_=0,target_grade_=0;
  bool show_party_=false;
  std::string map_id_,displayed_,requested_;
};
}  // namespace arena::hd2d
#endif  // DECK_ADVENTURE_VIEW_HD2D_BLOCK_STAGE_H_
