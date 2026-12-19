#ifndef DECK_ADVENTURE_VIEW_HD2D_TERRAIN_STAGE_H_
#define DECK_ADVENTURE_VIEW_HD2D_TERRAIN_STAGE_H_

#include <vector>

#include "view/hd2d/render_support.h"

namespace arena::hd2d {
inline constexpr auto kStageLight = cocos2d::LightFlag::LIGHT0;
struct TerrainPatch {
  cocos2d::Rect xz;
  float bottom_y, near_y, far_y;  // Near is +Z. Equal top heights give a block.
  cocos2d::Vec3 Surface(float x, float z) const;
  cocos2d::Vec3 Normal() const;
};

cocos2d::Sprite3D* MakeTerrain(const TerrainPatch& patch, cocos2d::Texture2D* tile,
                               float units_per_tile = 1.f);
cocos2d::Sprite3D* MakeRoad(const std::vector<cocos2d::Vec3>& centerline, cocos2d::Texture2D* tile,
                            float width, float units_per_tile = 1.f);
WorldSprite* MakeBrazierGlow(cocos2d::Texture2D* radial, cocos2d::Vec3 position, float diameter,
                             bool light_ground = false);
enum class Weather { kSnow, kEmbers };
cocos2d::ParticleSystemQuad* MakeParticles(Weather weather, cocos2d::Texture2D* texture,
                                           cocos2d::Vec3 position, float half_width);
}  // namespace arena::hd2d

#endif  // DECK_ADVENTURE_VIEW_HD2D_TERRAIN_STAGE_H_
