#include "view/chapter_art.h"

#include <initializer_list>
namespace arena {
using namespace cocos2d;
void RoomIcon(DrawNode* pen, act::Room room, int x, int y, int size, unsigned tint) {
  const auto ink = Color4F(Ink(tint));
  auto path = [&](std::initializer_list<Vec2> line) {
    auto previous = line.begin();
    for (auto next = previous + 1; next != line.end(); ++next, ++previous)
      pen->drawSegment(Vec2(float(x), float(y)) + *previous * size,
                       Vec2(float(x), float(y)) + *next * size, .54f * size, ink);
  };
  auto dot = [&](float dx, float dy, float r) {
    pen->drawSolidCircle({x + dx * size, y + dy * size}, r * size, 0, 20, ink);
  };
  using R = act::Room;
  switch (room) {
    case R::Battle:
      path({{-3, -3}, {2.5f, 2.5f}, {3.1f, 4}, {1.7f, 3.2f}, {-2, -.6f}});
      path({{-3, .2f}, {-.1f, -2.7f}});
      break;
    case R::Unknown:
      path({{-2.2f, 1.6f},
            {-1.5f, 3},
            {.5f, 3.3f},
            {2, 2.5f},
            {2.3f, 1.2f},
            {.4f, -.2f},
            {0, -1.2f}});
      dot(0, -3, .65f);
      break;
    case R::Elite:
    case R::Boss:
      path({{-3.8f, 2},
            {-2.1f, .7f},
            {0, 3.6f},
            {2.1f, .7f},
            {3.8f, 2},
            {2.6f, -2.2f},
            {-2.6f, -2.2f},
            {-3.8f, 2}});
      if (room == R::Boss) {
        path({{-2.4f, -3.6f}, {2.4f, -3.6f}});
        dot(0, -.2f, .65f);
      }
      break;
    case R::Rest:
      path({{-.2f, 3.8f},
            {.1f, 2.2f},
            {2, 1},
            {2.6f, -.6f},
            {1.5f, -2},
            {.1f, -2.6f},
            {-1.8f, -2},
            {-2.8f, -.6f},
            {-2.2f, 1},
            {-1.2f, .2f},
            {-.2f, 3.8f}});
      path({{-3.5f, -3.4f}, {3.5f, -3.4f}});
      break;
    case R::Treasure:
      path({{-3.5f, -2.4f},
            {3.5f, -2.4f},
            {3.5f, 1},
            {2.6f, 2.6f},
            {-2.6f, 2.6f},
            {-3.5f, 1},
            {-3.5f, -2.4f}});
      path({{-3.3f, .3f}, {3.3f, .3f}});
      dot(0, -.25f, .75f);
      break;
    case R::Shop:
      path({{-3.8f, .6f},
            {-2.8f, 2.9f},
            {2.8f, 2.9f},
            {3.8f, .6f},
            {2.1f, .1f},
            {0, .8f},
            {-2.1f, .1f},
            {-3.8f, .6f}});
      path({{-2.8f, -.2f}, {-2.8f, -2.9f}, {2.8f, -2.9f}, {2.8f, -.2f}});
      break;
  }
}
}  // namespace arena
