#include <array>
#include <cstdio>

#include "cocos2d.h"
#include "glfw3.h"
#include "scene/chapter1/Source/runtime/wartable_ray.h"
#include "scene/chapter1/Source/runtime/wartable_render.h"
#include "scene/chapter1/Source/runtime/wartable_routes.h"

namespace {
using namespace cocos2d;
using market::wartable::MousePoint;

class MouseTest final : public Application {
 public:
  int result = 1;
  bool applicationDidFinishLaunching() override {
    glfwInit();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    auto* view = GLViewImpl::createWithRect("Town overview cursor test", {0, 0, 960, 540}, 1, true);
    if (!view) return false;
    auto* director = Director::getInstance();
    director->setOpenGLView(view);
    view->setDesignResolutionSize(960, 540, ResolutionPolicy::SHOW_ALL);
    director->setProjection(Director::Projection::_2D);
    namespace table = market::wartable;
    auto* shader =
        backend::Device::getInstance()->newProgram(table::kVertexShader, table::kFragmentShader);
    bool shader_ok = shader && shader->getAttributeLocation("a_position") >= 0 &&
                     shader->getUniformLocation("u_unroll_x") &&
                     shader->getUniformLocation("u_fog_stencil") &&
                     shader->getUniformLocation("u_puff_radii");
    if (shader) shader->release();
    if (!shader_ok) std::fprintf(stderr, "War-table paper/ink and volume shader did not link\n");
    auto* dispatcher = director->getEventDispatcher();
    dispatcher->setEnabled(true);
    Vec2 hover, touch;
    int moves = 0, clicks = 0;
    auto* camera = Camera::createPerspective(36, 960.f / 540, .16f, 32);
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [&](EventMouse* e) {
      const auto p = MousePoint(*e);
      hover = {p.x, p.y};
      ++moves;
    };
    dispatcher->addEventListenerWithFixedPriority(mouse, 1);
    auto* finger = EventListenerTouchOneByOne::create();
    finger->onTouchBegan = [&](Touch* t, Event*) {
      touch = t->getLocation();
      ++clicks;
      return true;
    };
    dispatcher->addEventListenerWithFixedPriority(finger, 1);

    auto* window = view->getWindow();
    const auto motion = glfwSetCursorPosCallback(window, nullptr);
    const auto click = glfwSetMouseButtonCallback(window, nullptr);
    bool ok = motion && click && shader_ok;
    glfwSetCursorPosCallback(window, motion);
    glfwSetMouseButtonCallback(window, click);
    const std::array<Size, 4> windows{{{960, 540}, {640, 360}, {1200, 540}, {860, 680}}};
    const std::array<Vec2, 4> points{{{57, 63}, {228, 415}, {668, 172}, {889, 484}}};
    for (const auto& size : windows) {
      if (!ok) break;
      glfwSetWindowSize(window, static_cast<int>(size.width), static_cast<int>(size.height));
      glfwPollEvents();
      const auto vp = view->getViewPortRect();
      const float s = std::min(size.width / 960, size.height / 540);
      if (std::abs(view->getScaleX() - s) > .001f || std::abs(view->getScaleY() - s) > .001f ||
          std::abs(vp.getMinX() - (size.width - 960 * s) / 2) > .01f ||
          std::abs(vp.getMinY() - (size.height - 540 * s) / 2) > .01f) {
        std::fprintf(stderr, "Viewport did not refresh at %.0fx%.0f\n", size.width, size.height);
        ok = false;
        break;
      }
      for (const auto& p : points) {
        const int before_move = moves, before_click = clicks;
        motion(window, (size.width - 960 * s) / 2 + p.x * s,
               (size.height - 540 * s) / 2 + (540 - p.y) * s);
        click(window, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
        click(window, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
        if (moves != before_move + 1 || clicks != before_click + 1 || p.distance(hover) > .01f ||
            p.distance(touch) > .01f) {
          std::fprintf(stderr, "%.0fx%.0f: expected %.2f,%.2f; hover %.2f,%.2f; touch %.2f,%.2f\n",
                       size.width, size.height, p.x, p.y, hover.x, hover.y, touch.x, touch.y);
          ok = false;
        }
      }
      for (const float angle : {45.f, 70.f}) {
        const float a = angle * table::kPi / 180;
        camera->setPosition3D({0, 4.9f * std::sin(a), 4.9f * std::cos(a)});
        camera->lookAt(Vec3::ZERO);
        const auto first = table::World({280, 220}), second = table::World({1250, 810});
        const auto make = [](table::Position p) {
          return table::NodePick{
              p, {{p.x - .05f, p.y, p.z - .05f}, {p.x + .05f, p.y + .19f, p.z + .05f}}};
        };
        const std::vector<table::NodePick> minis{make(first), make(second)};
        const std::vector<table::NodePick> junction{
            {{-.57f, table::kGround, .45f}, {}, false, .14f},
            {{.46f, table::kGround, .29f}, {}, false, .14f},
            {{.67f, table::kGround, .61f}, {}, false, .14f},
            {{.23f, table::kGround, -.48f}, {}, false, .14f},
        };
        const auto route_ink = table::RouteLines(
            {{0, 1, true, false}, {0, 2, false, false}, {0, 3, false, false}}, junction);
        const auto project = [&](table::Position p) { return camera->projectGL({p.x, p.y, p.z}); };
        std::vector<Vec2> projected;
        for (const auto& line : route_ink) {
          if (line.dots.empty()) ok = false;
          for (auto dot : line.dots) {
            const auto p = project(dot);
            const float r =
                std::max(p.distance(project({dot.x + table::kMaxDotRadius, dot.y, dot.z})),
                         p.distance(project({dot.x, dot.y, dot.z + table::kMaxDotRadius})));
            for (auto q : projected)
              if (p.distance(q) < 2.5f * r) {
                std::fprintf(stderr, "%.0f degrees: fork dots crowded after projection\n", angle);
                ok = false;
              }
            projected.push_back(p);
          }
        }
        for (int i = 0; i < 2; ++i) {
          const auto pos = minis[i].pin;
          // Aim above the plane to exercise the mesh-volume hit.
          const Vec2 p = camera->projectGL({pos.x, pos.y + .095f, pos.z});
          motion(window, vp.getMinX() + p.x * s, vp.getMaxY() - p.y * s);
          click(window, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
          click(window, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
          for (const auto q : {hover, touch}) {
            const auto r = table::ScreenRay(*camera, {960, 540}, {q.x, q.y});
            if (table::Pick(minis, {}, r).node != i) {
              std::fprintf(stderr, "%.0fx%.0f / %.0f degrees: 3D ray missed miniature %d\n",
                           size.width, size.height, angle, i);
              ok = false;
            }
          }
        }
      }
    }
    dispatcher->removeEventListener(mouse);
    dispatcher->removeEventListener(finger);
    result = ok ? 0 : 1;
    return false;
  }
  void applicationDidEnterBackground() override {}
  void applicationWillEnterForeground() override {}
};
}  // namespace

int main() {
  MouseTest app;
  app.run();
  return app.result;
}
