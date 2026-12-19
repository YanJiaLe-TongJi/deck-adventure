#ifndef DECK_ADVENTURE_VIEW_HD2D_PREVIEW_H_
#define DECK_ADVENTURE_VIEW_HD2D_PREVIEW_H_

#include <functional>

namespace cocos2d {
class Scene;
}
namespace arena::hd2d {
cocos2d::Scene* NewPreview(std::function<void(int)> on_boss_roar);
}  // namespace arena::hd2d

#endif  // DECK_ADVENTURE_VIEW_HD2D_PREVIEW_H_
