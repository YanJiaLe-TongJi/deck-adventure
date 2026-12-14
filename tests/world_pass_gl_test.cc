// Load GLEW before GLFW can include the system GL header.
#include <GL/glew.h>
#include <windows.h>

#include <cstdio>
#include <stdexcept>

#include "glfw3.h"
#include "renderer/CCCallbackCommand.h"
#include "scene/chapter1/Source/runtime/forge_atmosphere.h"
#include "scene/chapter1/Source/runtime/market_render.h"

namespace {
using namespace market;
using namespace cocos2d;

void Check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

Texture2D* Texel(Color4B color) {
  auto* t = new Texture2D();
  t->autorelease();
  Check(t->initWithData(&color, sizeof(color), backend::PixelFormat::RGBA8888, 1, 1, {1, 1}),
        "texture creation");
  return t;
}

const char* vertex = R"(
attribute vec4 a_position;
attribute vec2 a_texCoord;
varying vec2 uv;
uniform mat4 u_MVPMatrix;
void main() { gl_Position=u_MVPMatrix*a_position; uv=a_texCoord; }
)";
const char* fragment = R"(
varying vec2 uv;
uniform sampler2D u_texture;
void main() { gl_FragColor=texture2D(u_texture,uv); }
)";

// Queue different actors with a single queue before the renderer can consume
// either. A third actor closer than the wall must fail the GREATER test.
class OccludedActors final : public Node {
 public:
  void Setup(backend::Program* program) {
    setCameraMask(kWorld);
    mesh = Mesh::create({-.52f, -.52f, 0, .52f, -.52f, 0, .52f, .52f, 0, -.52f, .52f, 0},
                        {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, {0, 0, 1, 0, 1, 1, 0, 1},
                        {0, 1, 2, 0, 2, 3});
    // MeshIndexData borrows the vertex data. Sprite3D owns both across pool drains.
    geometry = Sprite3D::create();
    geometry->addMesh(mesh);
    red = Texel({255, 0, 0, 204});
    green = Texel({0, 255, 0, 204});
    queue.Attach(program, 25);
    // Translate just a single lamp into view. The other particle fields
    // are over 100 m off-screen. Submit explicitly to simulate three visits.
    atmosphere =
        ForgeAtmosphere::Make(this, *exploration::ThirdChapterMap(), {}, {{200, 0, 0, .66f}});
    atmosphere->setVisible(false);
    atmosphere->Sync({{}, 0, 0, 20}, {200, 0, 20}, {}, 1.f, {});
  }

  void draw(Renderer* renderer, const Mat4&, uint32_t) override {
    restored = false;
    before.init(.4f);
    before.func = [this, renderer] {
      test = renderer->getDepthTest();
      write = renderer->getDepthWrite();
      compare = renderer->getDepthCompareFunction();
    };
    renderer->addCommand(&before);
    for (float x : {-1.25f, 1.25f, 0.f}) {
      Mat4 m;
      Mat4::createTranslation(x - 200, 1.15f, x == 0 ? -1.f : .5f, &m);
      atmosphere->draw(renderer, m, 0);
    }
    auto draw = [&](float x, float z, Texture2D* texture) {
      Mat4 transform;
      Mat4::createTranslation(x, 0, z, &transform);
      queue.Frame(texture, {}, false);
      queue.Draw(renderer, mesh, transform);
    };
    draw(-1.25f, -1, red);
    draw(1.25f, -1, green);
    draw(0, .5f, green);
    after.init(1.5f);
    after.func = [this, renderer] {
      restored = test == renderer->getDepthTest() && write == renderer->getDepthWrite() &&
                 compare == renderer->getDepthCompareFunction();
    };
    renderer->addCommand(&after);
  }
  bool restored = false;

 private:
  RefPtr<Sprite3D> geometry;
  RefPtr<Mesh> mesh;
  RefPtr<Texture2D> red, green;
  XRayQueue queue;
  ForgeAtmosphere* atmosphere = nullptr;
  CallbackCommand before, after;
  bool test = false, write = false;
  backend::CompareFunction compare = backend::CompareFunction::LESS;
};

class Probe final : public Application {
 public:
  int status = 1;
  void applicationDidEnterBackground() override {}
  void applicationWillEnterForeground() override {}
  bool applicationDidFinishLaunching() override {
    glfwInit();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    auto* view = GLViewImpl::createWithRect("WorldPass check", {0, 0, 320, 180});
    Check(view, "window");
    auto* director = Director::getInstance();
    director->setOpenGLView(view);
    view->setDesignResolutionSize(kWidth, kHeight, ResolutionPolicy::SHOW_ALL);
    director->setProjection(Director::Projection::_2D);
    director->setDisplayStats(false);
    bool rejected = false;
    try {
      BuildStageProgram("incomplete", vertex, "void main() {gl_FragColor=vec4(1.);}");
    } catch (const std::runtime_error&) {
      rejected = true;
    }
    Check(rejected, "missing sampler accepted");
    auto* scene = Scene::create();
    auto* camera = Camera::createPerspective(45, kWidth / kHeight, .5f, 50.f);
    camera->setCameraFlag(CameraFlag::USER1);
    camera->setDepth(-4);
    camera->setPosition3D({0, 0, 5});
    camera->lookAt(Vec3::ZERO);
    camera->setBackgroundBrush(CameraBackgroundBrush::createNoneBrush());
    scene->addChild(camera);
    auto* screen = Node::create();
    screen->setCameraMask(kUI);
    scene->addChild(screen);
    auto* pass = WorldPass::Make(camera, screen);
    scene->addChild(pass);
    auto* program = BuildStageProgram("probe", vertex, fragment);
    auto* material = new backend::ProgramState(program);
    material->autorelease();
    auto* wall = StageMesh::Make({{-9, -6, 0, 0, 0, 1, 0, 0},
                                  {9, -6, 0, 0, 0, 1, 1, 0},
                                  {9, 6, 0, 0, 0, 1, 1, 1},
                                  {-9, 6, 0, 0, 0, 1, 0, 1}},
                                 {0, 1, 2, 0, 2, 3}, material, Texel({22, 35, 75, 83}));
    pass->addChild(wall);
    auto* actors = new OccludedActors();
    actors->autorelease();
    Check(actors->init(), "actor initialization");
    actors->Setup(program);
    pass->addChild(actors);
    pass->setVisible(false);
    director->runWithScene(scene);
    for (int i = 0; i < 4; ++i) director->mainLoop(.016f);
    Check(screen->getChildrenCount() == 0, "hidden pass allocated");
    pass->setVisible(true);
    for (auto size : {Size(320, 180), Size(480, 360), Size(640, 360), Size(320, 180)}) {
      view->setWindowed(int(size.width), int(size.height));
      view->setDesignResolutionSize(kWidth, kHeight, ResolutionPolicy::SHOW_ALL);
      for (int i = 0; i < 3; ++i) director->mainLoop(.016f);
      Check(screen->getChildrenCount() == 1 && actors->restored, "depth state or resize leak");
      bool sampled = false;
      pass->ReadDepthColor([&](Image* image) {
        Check(image && image->getDataLen() == image->getWidth() * image->getHeight() * 4,
              "readback dimensions");
        int w = image->getWidth(), h = image->getHeight();
        const auto* pixels = image->getData();
        auto at = [&](float pos) { return pixels + 4 * ((h / 2) * w + int(w * pos)); };
        const auto* l = at(.36f);
        const auto* r = at(.64f);
        const auto* m = at(.5f);
        std::printf("WorldPass %dx%d left %d/%d right %d/%d center %d/%d alpha %d/%d/%d\n", w, h,
                    l[0], l[1], r[0], r[1], m[0], m[1], l[3], r[3], m[3]);
        Check(l[0] > 165 && l[1] < 50 && r[1] > 165 && r[0] < 50 && m[0] < 40 && m[1] < 60,
              "queued transform, texture or depth comparison");
        for (int i = 3; i < w * h * 4; i += 4) Check(pixels[i] == 83, "wall depth lost");
        const auto glow = [&](float center) {
          int peak = 0;
          for (int y = 0; y < h; ++y) {
            if (std::abs(y - h / 2) < .20f * h) continue;
            for (int x = int((center - .04f) * w); x < int((center + .04f) * w); ++x)
              peak = std::max(peak, int(pixels[4 * (y * w + x)]));
          }
          return peak;
        };
        std::printf("Queued lights: %d %d behind=%d\n", glow(.31f), glow(.69f), glow(.5f));
        Check(glow(.31f) > 48 && glow(.69f) > 48 && glow(.5f) == 22,
              "atmosphere lost a queued view or shone through an opaque wall");
        image->release();
        sampled = true;
      });
      Check(sampled, "missing world readback");
      pass->setVisible(false);
      director->mainLoop(.016f);
      pass->setVisible(true);
    }
    director->replaceScene(Scene::create());
    director->mainLoop(.016f);
    director->mainLoop(.016f);
    std::puts(
        "PASS delayed first visit, rejected interface, queued occlusion, resize and teardown");
    status = 0;
    return false;
  }
};
}  // namespace

int main() {
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  try {
    Probe test;
    test.run();
    return test.status;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 2;
  }
}
