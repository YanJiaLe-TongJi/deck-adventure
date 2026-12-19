#ifndef DECK_ADVENTURE_VIEW_HD2D_HD2D_SCENE_BASE_H_
#define DECK_ADVENTURE_VIEW_HD2D_HD2D_SCENE_BASE_H_

#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "view/hd2d/hd2d_post_process_pass.h"
#include "view/hd2d/presentation_data.h"
#include "view/hd2d/terrain_stage.h"

namespace arena::hd2d {
enum class PickKind { kActor, kMapNode, kRoadblock };
struct PickHit {
  int id;
  float distance;
};

class HD2DSceneBase : public cocos2d::Scene {
 public:
  static HD2DSceneBase* Create();
  bool init() override;
  void SetView(cocos2d::Vec3 focus, float distance, float pitch_degrees);
  void SetStageLight(cocos2d::Color3B sky, cocos2d::Color3B sun);
  cocos2d::Node* HudRoot() const { return hud_; }
  void AddWorldNode(cocos2d::Node* node);
  bool AddTerrain(const TerrainPatch& patch, cocos2d::Texture2D* tile, float units_per_tile = 1.f);
  cocos2d::Texture2D* RadialTexture() const { return radial_; }
  PixelStandeeNode* AddPiece(PickKind kind, int id, const StandeeArt& art, cocos2d::Vec3 foot);
  void Plant(PixelStandeeNode* piece, cocos2d::Vec3 foot) const;
  PixelStandeeNode* Piece(PickKind kind, int id) const;
  static cocos2d::Vec3 BattleSlot(bool ally, int slot, int count);
  bool BuildMap(const exploration::ChapterMapConfig& config,
                const std::function<StandeeArt(const exploration::MapNode&)>& node_art,
                const std::function<StandeeArt(const exploration::MapEdge&)>& block_art,
                cocos2d::Texture2D* road_tile = nullptr, float road_width = 1.f);
  std::optional<PickHit> Pick(cocos2d::Vec2 design_point, PickKind kind) const;
  std::optional<cocos2d::Vec2> ProjectHead(PickKind kind, int id) const;
  void SetBattleSnapshot(const BattleSnapshot& snapshot);
  void QueueBattle(const BattleEvent& event);
  void SetMapSnapshot(const MapSnapshot& snapshot);
  void ConsumeMapEvents(const std::vector<exploration::MapEvent>& events);
  // Host can bind its audio/cutscene player here. Fired on the authoritative event only.
  std::function<void(int)> on_boss_roar;
  void visit(cocos2d::Renderer* renderer, const cocos2d::Mat4& parent, uint32_t flags) override;
  void update(float dt) override;

 private:
  void RefreshViewport();
  void Install(PickKind kind, int id, PixelStandeeNode* piece);
  void UpdateHeads();
  void StartCue(const BattleEvent& cue);
  const TerrainPatch* GroundAt(cocos2d::Vec3 foot) const;
  cocos2d::Camera* camera_ = nullptr;
  cocos2d::AmbientLight* sky_ = nullptr;
  cocos2d::DirectionLight* sun_ = nullptr;
  cocos2d::Node *world_ = nullptr, *hud_ = nullptr, *hand_ = nullptr, *map_hud_ = nullptr,
                *log_ = nullptr, *roar_ = nullptr;
  HD2DPostProcessPass* post_ = nullptr;
  cocos2d::Node* roads_ = nullptr;
  cocos2d::RefPtr<cocos2d::backend::Program> standee_program_;
  cocos2d::RefPtr<cocos2d::Texture2D> radial_;
  std::map<std::pair<PickKind, int>, PixelStandeeNode*> pieces_;
  std::map<int, cocos2d::Node*> meters_;
  std::vector<TerrainPatch> terrain_;
  std::deque<BattleEvent> cues_;
  std::deque<std::string> recent_log_;
  cocos2d::Vec3 focus_;
  float distance_ = 12.f, pitch_ = 35.f, aspect_ = 0, cue_delay_ = 0;
  bool have_map_snapshot_ = false;
};
}  // namespace arena::hd2d

#endif  // DECK_ADVENTURE_VIEW_HD2D_HD2D_SCENE_BASE_H_
