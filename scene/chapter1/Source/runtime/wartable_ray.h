#pragma once
#include "2d/CCCamera.h"
#include "wartable_layout.h"

namespace market::wartable {
inline Ray ScreenRay(const cocos2d::Camera& camera, cocos2d::Size design, Point p) {
  // GLView's native mouse callback has already removed the viewport offset
  // and scale. Camera::unproject takes top-left, design-space coordinates.
  const cocos2d::Vec3 first(p.x, design.height - p.y, 0), last(p.x, design.height - p.y, 1);
  cocos2d::Vec3 entry, exit;
  camera.unproject(design, &first, &entry);
  camera.unproject(design, &last, &exit);
  return {{entry.x, entry.y, entry.z}, {exit.x, exit.y, exit.z}};
}
}  // namespace market::wartable
