#ifndef DECK_ADVENTURE_VIEW_HD2D_RENDER_SUPPORT_H_
#define DECK_ADVENTURE_VIEW_HD2D_RENDER_SUPPORT_H_

#include <cstdint>
#include <string>

#include "cocos2d.h"

namespace arena::hd2d {
inline constexpr auto kWorldMask = static_cast<unsigned short>(cocos2d::CameraFlag::USER1);

// Autoreleased. All GPU objects are created on the Cocos thread.
cocos2d::backend::Program* LoadProgram(const std::string& stem);
cocos2d::Texture2D* MakeRadialTexture();
void SetPixelSampler(cocos2d::Texture2D* texture, bool repeat = false);

// A Sprite in the opaque or sorted transparent 3D queue. Keep global Z at zero.
class WorldSprite final : public cocos2d::Sprite {
 public:
  static WorldSprite* Create(cocos2d::Texture2D* texture, bool cutout);
  void draw(cocos2d::Renderer* renderer, const cocos2d::Mat4& transform, uint32_t flags) override;
};
}  // namespace arena::hd2d

#endif  // DECK_ADVENTURE_VIEW_HD2D_RENDER_SUPPORT_H_
