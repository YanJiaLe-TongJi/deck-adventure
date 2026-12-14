#include "view/presentation3d/world.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <deque>
#include <limits>
#include <map>
#include <new>
#include <optional>

#include "2d/CCCameraBackgroundBrush.h"
#include "3d/CCBundle3D.h"
#include "3d/CCRay.h"
#include "json/document.h"
#include "view/presentation3d/atmosphere.h"
#include "view/presentation3d/visual_registry.h"

namespace arena::presentation3d {
namespace {
using namespace cocos2d;
constexpr auto kWorldMask = static_cast<unsigned short>(CameraFlag::USER4);
constexpr float kPi = 3.14159265f;
const Vec3 kCameraEye{6.5f, 21.f, 16.f};
// Direction in which evening sunlight travels. This same vector shades the
// surfaces and projects the casters onto the plane y=0.
const Vec3 kSunRay{-.87f, -.72f, .68f};

float Facing(Stage stage, bool ally) {
  if (stage == Stage::kStudy) return -8.f;
  if (stage == Stage::kSelection) return 3.f;
  if (stage == Stage::kFork) return -147.f;
  return ally ? 110.f : -55.f;
}

void FilterGroundTexture(Texture2D* texture, bool repeat = false) {
  if (!texture) return;
  const auto power_of_two = [](int n) { return n > 0 && (n & (n - 1)) == 0; };
  Texture2D::TexParams params;
  params.sAddressMode = params.tAddressMode = backend::SamplerAddressMode::CLAMP_TO_EDGE;
  if (power_of_two(texture->getPixelsWide()) && power_of_two(texture->getPixelsHigh())) {
    if (!texture->hasMipmaps()) texture->generateMipmap();
    params.minFilter = backend::SamplerFilter::LINEAR_MIPMAP_LINEAR;
    if (repeat) params.sAddressMode = params.tAddressMode = backend::SamplerAddressMode::REPEAT;
  }
  texture->setTexParameters(params);
}

Sprite3D* LoadModel(const std::string& path) {
  if (path.empty() || !FileUtils::getInstance()->isFileExist(path)) return nullptr;
  auto* model = Sprite3D::create(path);
  if (model)
    for (int i = 0; i < model->getMeshCount(); ++i) {
      FilterGroundTexture(model->getMeshByIndex(i)->getTexture());
    }
  return model;
}

// Clearing the physical depth attachment starts a fresh depth range for the combat
// actors. The SDK's quad-based brush inherits a disabled depth-write mask on Win32.
class LandmarkDepthBrush final : public CameraBackgroundBrush {
 public:
  static LandmarkDepthBrush* Create() {
    auto* brush = new LandmarkDepthBrush();
    brush->autorelease();
    return brush;
  }
  void drawBackground(Camera*) override {
    Director::getInstance()->getRenderer()->clear(ClearFlag::DEPTH, Color4F::BLACK, 1.f, 0, -1.f);
  }
};
// A closed, flat-shaded mesh keeps missing actors visible and selectable even
// when the entire resource directory is unavailable.
class GeneratedMesh final : public Sprite3D {
 public:
  static GeneratedMesh* Crossing(float radius, Texture2D* texture) {
    if (!texture) return nullptr;
    std::vector<float> pos{0, 0, 0}, norm{0, 1, 0}, uv{.5f, .44f};
    Mesh::IndexArray tris;
    for (unsigned short i = 0; i < 16; ++i) {
      const float a = i * kPi / 8, x = std::cos(a), z = std::sin(a);
      pos.insert(pos.end(), {radius * x, 0, radius * z * .84f});
      norm.insert(norm.end(), {0, 1, 0});
      uv.insert(uv.end(), {.5f + .37f * x, .44f + .14f * z});
      tris.insert(tris.end(), {0, static_cast<unsigned short>(1 + (i + 1) % 16),
                               static_cast<unsigned short>(i + 1)});
    }
    auto* node = new GeneratedMesh();
    node->init();
    node->addMesh(Mesh::create(pos, norm, uv, tris));
    node->genMaterial(true);
    node->setTexture(texture);
    node->setCameraMask(kWorldMask);
    node->autorelease();
    return node;
  }
  static GeneratedMesh* Street(const std::vector<Vec3>& path, float width, Texture2D* texture) {
    if (path.size() < 2 || !texture) return nullptr;
    std::vector<float> vertices, normals, uv;
    Mesh::IndexArray triangles;
    Vec3 prev_left, prev_right;
    double distance = 0;
    const auto vertex = [&](const Vec3& p, float u, float v) {
      vertices.insert(vertices.end(), {p.x, p.y, p.z});
      normals.insert(normals.end(), {0, 1, 0});
      uv.insert(uv.end(), {u, v});
    };
    for (size_t i = 0; i < path.size(); ++i) {
      const auto& p = path[i];
      const Vec3 before = (i ? p - path[i - 1] : path[1] - p).getNormalized();
      const Vec3 after = (i + 1 < path.size() ? path[i + 1] - p : before).getNormalized();
      const Vec3 tangent = (before + after).getNormalized();
      const Vec3 right{tangent.z, 0, -tangent.x};
      const float miter = std::max(.64f, tangent.dot(before));
      const Vec3 left_edge = p - right * (.5f * width / miter);
      const Vec3 right_edge = p + right * (.5f * width / miter);
      if (i) {
        const double length = (p - path[i - 1]).length() / (width * 3);
        const double end = distance + length;
        // Split both rails at the same arclength and restart V at the seam.
        // Cocos downgrades NPOT wrapping to CLAMP on GL.
        for (double from = distance; from < end;) {
          const double tile = std::floor(from), to = std::min(end, tile + 1.);
          const float a = static_cast<float>((from - distance) / length);
          const float b = static_cast<float>((to - distance) / length);
          const float first_v = static_cast<float>(from - tile);
          const float last_v = static_cast<float>(to - tile);
          const auto j = static_cast<unsigned short>(vertices.size() / 3);
          vertex(prev_left.lerp(left_edge, a), 0, first_v);
          vertex(prev_right.lerp(right_edge, a), 1, first_v);
          vertex(prev_left.lerp(left_edge, b), 0, last_v);
          vertex(prev_right.lerp(right_edge, b), 1, last_v);
          triangles.insert(
              triangles.end(),
              {j, static_cast<unsigned short>(j + 2), static_cast<unsigned short>(j + 1),
               static_cast<unsigned short>(j + 1), static_cast<unsigned short>(j + 2),
               static_cast<unsigned short>(j + 3)});
          from = to;
        }
        distance = end;
      }
      prev_left = left_edge;
      prev_right = right_edge;
    }
    auto* street = new GeneratedMesh();
    street->init();
    street->addMesh(Mesh::create(vertices, normals, uv, triangles));
    street->genMaterial(true);
    street->setTexture(texture);
    street->setCameraMask(kWorldMask);
    street->autorelease();
    return street;
  }
  static GeneratedMesh* MakeActor(float height, bool ally) {
    auto* node = new GeneratedMesh();
    node->init();
    std::vector<float> vertices;
    std::vector<float> normals;
    Mesh::IndexArray indices;
    const auto face = [&](Vec3 a, Vec3 b, Vec3 c) {
      Vec3 normal;
      Vec3::cross(b - a, c - a, &normal);
      normal.normalize();
      for (const Vec3& p : {a, b, c}) {
        indices.push_back(static_cast<unsigned short>(indices.size()));
        vertices.insert(vertices.end(), {p.x, p.y, p.z});
        normals.insert(normals.end(), {normal.x, normal.y, normal.z});
      }
    };
    for (int i = 0; i < 6; ++i) {
      const float a = i * kPi / 3, b = (i + 1) * kPi / 3;
      const Vec3 first{.56f * std::cos(a), height * .52f, .52f * std::sin(a)};
      const Vec3 next{.56f * std::cos(b), height * .52f, .52f * std::sin(b)};
      face(first, {0, height, 0}, next);
      face(next, {0, 0, 0}, first);
    }
    node->addMesh(Mesh::create(vertices, normals, {}, indices));
    node->genMaterial(true);
    node->setColor(ally ? Color3B(92, 174, 195) : Color3B(207, 134, 92));
    node->autorelease();
    return node;
  }

  static GeneratedMesh* GroundDecal(Texture2D* texture, unsigned char opacity = 155) {
    auto* node = new GeneratedMesh();
    node->init();
    const std::vector<float> positions{-1, 0, -1, 1, 0, -1, 1, 0, 1, -1, 0, 1};
    // The 4.0 Sprite3D vertex shader samples (u, 1-v). Row zero in
    // our generated ground textures represents minimum world Z.
    const std::vector<float> uv{0, 1, 1, 1, 1, 0, 0, 0};
    node->addMesh(Mesh::create(positions, {}, uv, {0, 2, 1, 0, 3, 2}));
    node->genMaterial(false);
    node->setTexture(texture);
    node->setOpacity(opacity);
    node->setBlendFunc(BlendFunc::ALPHA_NON_PREMULTIPLIED);
    node->autorelease();
    return node;
  }
};

Texture2D* CreateRadialTexture(bool fire) {
  constexpr int size = 32;
  std::vector<unsigned char> pixels(size * size * 4);
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      const float u = (x + .5f) / size * 2 - 1, v = (y + .5f) / size * 2 - 1;
      const float falloff = std::max(0.f, 1 - u * u - v * v);
      const int i = 4 * (y * size + x);
      pixels[i] = fire ? 255 : 26;
      pixels[i + 1] = fire ? 250 : 23;
      pixels[i + 2] = fire ? 231 : 41;
      pixels[i + 3] = static_cast<unsigned char>((fire ? 218 : 240) * falloff * falloff * falloff);
    }
  auto* texture = new Texture2D();
  if (texture->initWithData(pixels.data(), pixels.size(), backend::PixelFormat::RGBA8888, size,
                            size, {size, size}))
    return texture;
  texture->release();
  return nullptr;
}

struct Caster {
  std::vector<Vec3> points;
  std::vector<unsigned int> indices;
};

// Read bind-pose triangles once per model. A silhouette in ground space
// preserves gaps in a gate or dead tree without layered transparent triangles.
Caster ReadCaster(const std::string& path) {
  Caster caster;
  if (!FileUtils::getInstance()->isFileExist(path)) return caster;
  const auto full = FileUtils::getInstance()->fullPathForFilename(path);
  MeshDatas meshes;
  auto* bundle = Bundle3D::createBundle();
  const bool ok = bundle->load(full) && bundle->loadMeshDatas(meshes);
  Bundle3D::destroyBundle(bundle);
  if (!ok) return caster;
  for (const auto* mesh : meshes.meshDatas) {
    const int stride = mesh->getPerVertexSize() / sizeof(float);
    int offset = 0;
    for (const auto& attr : mesh->attribs) {
      if (attr.vertexAttrib == shaderinfos::VertexKey::VERTEX_ATTRIB_POSITION) break;
      offset += attr.getAttribSizeBytes() / sizeof(float);
    }
    if (stride <= 0 || offset + 2 >= stride) continue;
    const unsigned int base = static_cast<unsigned int>(caster.points.size());
    for (size_t i = offset; i + 2 < mesh->vertex.size(); i += stride)
      caster.points.emplace_back(mesh->vertex[i], mesh->vertex[i + 1], mesh->vertex[i + 2]);
    for (const auto& submesh : mesh->subMeshIndices)
      for (auto index : submesh) caster.indices.push_back(base + index);
  }
  return caster;
}

Sprite3D* CastShadow(const Caster& caster, Node* parent, Vec3 foot, Vec3 scale, float yaw,
                     bool large) {
  if (caster.points.empty() || caster.indices.empty()) return nullptr;
  std::vector<Vec2> points;
  points.reserve(caster.points.size());
  const float c = std::cos(yaw * kPi / 180), s = std::sin(yaw * kPi / 180);
  Vec2 low{1e6f, 1e6f}, high{-1e6f, -1e6f};
  for (const auto& v : caster.points) {
    const float y = std::max(0.f, v.y * scale.y);
    Vec2 p{c * v.x * scale.x + s * v.z * scale.z + y * kSunRay.x / -kSunRay.y,
           -s * v.x * scale.x + c * v.z * scale.z + y * kSunRay.z / -kSunRay.y};
    low.x = std::min(low.x, p.x);
    low.y = std::min(low.y, p.y);
    high.x = std::max(high.x, p.x);
    high.y = std::max(high.y, p.y);
    points.push_back(p);
  }
  const float span = std::max(high.x - low.x, high.y - low.y);
  if (span <= .02f) return nullptr;
  const float texels = (large ? 120.f : 60.f) / span;
  const int width = static_cast<int>(std::ceil((high.x - low.x) * texels)) + 4;
  const int height = static_cast<int>(std::ceil((high.y - low.y) * texels)) + 4;
  for (auto& p : points) p = (p - low) * texels + Vec2(2, 2);
  std::vector<unsigned char> mask(width * height);
  for (size_t i = 0; i + 2 < caster.indices.size(); i += 3) {
    if (std::max({caster.indices[i], caster.indices[i + 1], caster.indices[i + 2]}) >=
        points.size())
      continue;
    const Vec2 a = points[caster.indices[i]], b = points[caster.indices[i + 1]],
               d = points[caster.indices[i + 2]];
    const Vec2 ab = b - a, bd = d - b, da = a - d;
    const float sign = ab.cross(d - a);
    if (std::abs(sign) < .01f) continue;
    const int left = static_cast<int>(std::min({a.x, b.x, d.x})),
              right = static_cast<int>(std::max({a.x, b.x, d.x}));
    const int bottom = static_cast<int>(std::min({a.y, b.y, d.y})),
              top = static_cast<int>(std::max({a.y, b.y, d.y}));
    for (int y = bottom; y <= top; ++y)
      for (int x = left; x <= right; ++x) {
        const Vec2 p{x + .5f, y + .5f};
        if (ab.cross(p - a) * sign >= 0 && bd.cross(p - b) * sign >= 0 &&
            da.cross(p - d) * sign >= 0)
          mask[y * width + x] = 255;
      }
  }
  // Small penumbra, enough to soften raster edges while retaining crenels and limbs.
  std::vector<unsigned char> rgba(width * height * 4);
  for (int y = 1; y < height - 1; ++y)
    for (int x = 1; x < width - 1; ++x) {
      const int i = y * width + x;
      rgba[4 * i] = 20;
      rgba[4 * i + 1] = 19;
      rgba[4 * i + 2] = 46;
      rgba[4 * i + 3] = static_cast<unsigned char>(
          (4 * mask[i] + mask[i - 1] + mask[i + 1] + mask[i - width] + mask[i + width]) / 8);
    }
  auto* texture = new Texture2D();
  if (!texture->initWithData(rgba.data(), rgba.size(), backend::PixelFormat::RGBA8888, width,
                             height, {static_cast<float>(width), static_cast<float>(height)})) {
    texture->release();
    return nullptr;
  }
  auto* plane = GeneratedMesh::GroundDecal(texture, large ? 158 : 193);
  plane->setName("sun-shadow");
  texture->release();
  plane->setScaleX(.5f * width / texels);
  plane->setScaleZ(.5f * height / texels);
  plane->setPosition3D(
      foot + Vec3(low.x + (width * .5f - 2) / texels, .093f, low.y + (height * .5f - 2) / texels));
  plane->setCameraMask(kWorldMask);
  parent->addChild(plane);
  return plane;
}

Sprite3D* AddProp(Node* parent, const std::string& key, Vec3 position, Vec3 scale = {1, 1, 1},
                  float yaw = 0) {
  auto* prop = LoadModel(p3d::Prop(key));
  if (!prop) return nullptr;
  if (key == "floor" || key == "arena" || key == "road" || key == "lane" || key == "junction" ||
      key == "dais") {
    for (int i = 0; i < prop->getMeshCount(); ++i)
      FilterGroundTexture(prop->getMeshByIndex(i)->getTexture());
  }
  prop->setPosition3D(position);
  prop->setScaleX(scale.x);
  prop->setScaleY(scale.y);
  prop->setScaleZ(scale.z);
  prop->setRotation3D({0, yaw, 0});
  prop->setCameraMask(kWorldMask, true);
  parent->addChild(prop);
  return prop;
}

// Keep duplicate field types and engine objects out of Core and the save format.
struct Body {
  Actor actor;
  Node* root;
  Node* pivot;
  Sprite3D* model;
  Node* cast_shadow;
  Node* highlight;
  float height;
  bool down = false;
  float remaining = 0;
};
struct Entrance {
  Route route;
  Vec3 center;
  AABB bounds;
  float half_width;
  std::vector<Vec3> path;
  Vec3 sign;
};

// Cut each bend twice to form a short rounded corner. The ribbon shares both
// edge vertices at every join, so the road has no gaps or overlapping tiles.
std::vector<Vec3> RoundCorners(std::vector<Vec3> path) {
  for (int pass = 0; pass < 2; ++pass) {
    std::vector<Vec3> smooth{path.front()};
    for (size_t i = 1; i < path.size(); ++i) {
      smooth.push_back(path[i - 1] * .75f + path[i] * .25f);
      smooth.push_back(path[i - 1] * .25f + path[i] * .75f);
    }
    smooth.push_back(path.back());
    path = std::move(smooth);
  }
  return path;
}
struct Cue {
  int source;
  std::vector<std::pair<int, int>> targets;
  std::string action;
  std::string vfx;
  float elapsed = 0;
  float duration = .45f;
  float hit = .2f;
  bool started = false;
  bool impacted = false;
};

Color3B EffectColor(const std::string& type) {
  if (type == "Poison") return {142, 245, 100};
  if (type == "Ward") return {95, 222, 255};
  if (type == "Aura") return {255, 213, 96};
  if (type == "Fire") return {255, 117, 62};
  if (type == "Bolt" || type == "Spark") return {168, 165, 255};
  return {255, 218, 157};
}

Vec3 Triple(const rapidjson::Value& object, const char* key, Vec3 fallback) {
  if (!object.HasMember(key)) return fallback;
  const auto& value = object[key];
  if (!value.IsArray() || value.Size() != 3 || !value[0].IsNumber() || !value[1].IsNumber() ||
      !value[2].IsNumber())
    return fallback;
  return {value[0].GetFloat(), value[1].GetFloat(), value[2].GetFloat()};
}

bool SameRoutes(const std::vector<Entrance>& shown, const std::vector<Route>& rows) {
  if (shown.size() != rows.size()) return false;
  for (size_t i = 0; i < rows.size(); ++i)
    if (shown[i].route.id != rows[i].id || shown[i].route.kind != rows[i].kind) return false;
  return true;
}

DrawNode* FloorMark(Node* parent, const Color4F& color, int corners, float radius, float width) {
  auto* mark = DrawNode::create();
  mark->setCameraMask(kWorldMask);
  mark->setRotation3D({-90, 0, 0});
  mark->setPosition3D({0, .035f, 0});
  for (int i = 0; i < corners; ++i) {
    const float a = 2 * kPi * i / corners;
    const float b = 2 * kPi * (i + 1) / corners;
    mark->drawSegment({radius * std::cos(a), radius * std::sin(a)},
                      {radius * std::cos(b), radius * std::sin(b)}, width, color);
  }
  parent->addChild(mark);
  return mark;
}

AABB BodyBox(const Body& body) {
  const Vec3 at = body.root->getPosition3D() + body.pivot->getPosition3D();
  const float r = std::max(.5f, body.height * .35f);
  return {at - Vec3(r, -.01f, r * .68f), at + Vec3(r, body.height, r * .68f)};
}

}  // namespace

struct World3D::Impl {
  World3D* owner = nullptr;
  Camera* camera = nullptr;
  Node* scenery = nullptr;
  Node* entrances = nullptr;
  Node* effects = nullptr;
  Node* overlay = nullptr;
  Texture2D* shadow_texture = nullptr;
  Texture2D* fire_texture = nullptr;
  ~Impl() {
    CC_SAFE_RELEASE(shadow_texture);
    CC_SAFE_RELEASE(fire_texture);
  }
  struct Flame {
    Vec3 position;
    PointLight* point;
    Sprite3D* pool;
    BillBoard* bloom;
    unsigned flag;
    BillBoard* tongue;
    float tongue_scale;
  };
  std::vector<Flame> flames;
  std::map<std::string, Caster> casters;
  float fire_time = 0;
  std::optional<Stage> stage;
  Rect arena{75, 103, 495, 180};
  std::map<int, Body> bodies;
  std::vector<int> order;
  std::vector<Entrance> routes;
  std::deque<Cue> cues;
  float speed = 1;
  int highlighted = -1;
  bool walking = false;
  bool fork_camera_moved = false;
  float walk_time = 0;
  int walker = -1;
  std::vector<Vec3> walk_path;
  std::function<void()> arrived;
  rapidjson::Document prefabs;
  std::string region, trail;
  AmbientLight* ambient = nullptr;
  DirectionLight* sun = nullptr;
  Sprite3D* landmark = nullptr;
  Node* hinge = nullptr;
  bool lid_open = false;

  Vec3 GroundPoint(const Vec2& screen) const {
    const auto a = camera->unprojectGL({screen.x, screen.y, 0});
    const auto b = camera->unprojectGL({screen.x, screen.y, 1});
    return a + (b - a) * (-a.y / (b.y - a.y));
  }

  void CameraPose(float push = 0) {
    const Vec3 eye = stage == Stage::kStudy ? Vec3(3.f, 11.5f, 23.f) : kCameraEye;
    camera->setPosition3D(eye * (1 - .045f * push));
    camera->lookAt({-.24f * push, 0, -.45f * push}, {0, 1, 0});
  }

  Sprite3D* Shadow(Node* parent, const std::string& path, Vec3 pos, Vec3 scale, float yaw,
                   bool large) {
    auto [it, inserted] = casters.try_emplace(path);
    if (inserted) it->second = ReadCaster(path);
    return CastShadow(it->second, parent, pos, scale, yaw, large);
  }

  void LightObject(Sprite3D* object, Vec3 position) const {
    unsigned mask = static_cast<unsigned>(LightFlag::LIGHT0);
    float best = std::numeric_limits<float>::infinity();
    for (const auto& flame : flames) {
      const auto d = (position - flame.position).lengthSquared();
      if (d < best) {
        best = d;
        mask = 1u | flame.flag;
      }
    }
    object->setLightMask(mask);
  }

  void Fire(Vec3 foot, float lamp_y, float radius, Color3B color, float tongue_height) {
    if (!fire_texture) return;
    const Vec3 position{foot.x, lamp_y, foot.z};
    const unsigned flag = 1u << std::min(static_cast<int>(flames.size()) + 1, 15);
    auto* point = PointLight::create(position, color, radius * 1.72f);
    point->setLightFlag(static_cast<LightFlag>(flag));
    point->setIntensity(2.1f);
    scenery->addChild(point);
    auto* pool = GeneratedMesh::GroundDecal(fire_texture, 164);
    pool->setScaleX(radius);
    pool->setScaleZ(radius * .92f);
    pool->setPosition3D({foot.x, .108f, foot.z});
    pool->setLightMask(0);
    pool->setColor(color);
    pool->setBlendFunc({backend::BlendFactor::SRC_ALPHA, backend::BlendFactor::ONE});
    pool->setCameraMask(kWorldMask);
    scenery->addChild(pool);
    auto* bloom = BillBoard::createWithTexture(fire_texture, BillBoard::Mode::VIEW_PLANE_ORIENTED);
    bloom->setPosition3D(position);
    bloom->setScale(.066f);
    bloom->setOpacity(192);
    bloom->setColor(color);
    bloom->setBlendFunc({backend::BlendFactor::SRC_ALPHA, backend::BlendFactor::ONE});
    bloom->setCameraMask(kWorldMask);
    scenery->addChild(bloom);
    BillBoard* tongue = nullptr;
    float tongue_scale = 0;
    if (tongue_height > 0) {
      auto* tex = Director::getInstance()->getTextureCache()->addImage("3d/props/fire_tongues.png");
      if (tex) {
        tongue = BillBoard::createWithTexture(tex, BillBoard::Mode::VIEW_PLANE_ORIENTED);
        tongue_scale = tongue_height / tex->getContentSize().height;
        tongue->setScale(tongue_scale);
        tongue->setPosition3D(position + Vec3(0, tongue_height * .05f, .024f));
        tongue->setCameraMask(kWorldMask);
        scenery->addChild(tongue);
      }
    }
    flames.push_back({position, point, pool, bloom, flag, tongue, tongue_scale});
  }

  void Place(const rapidjson::Value& list, std::vector<Sprite3D*>& lit, bool floor_only = false) {
    if (!list.IsArray()) return;
    for (const auto& item : list.GetArray()) {
      if (!item.IsObject()) continue;
      const float yaw = item.HasMember("yaw") ? item["yaw"].GetFloat() : 0;
      auto pos = Triple(item, "p", Vec3::ZERO);
      const auto scale = Triple(item, "s", {1, 1, 1});
      if (item.HasMember("at")) {
        const auto& at = item["at"];
        pos += GroundPoint({at[0].GetFloat(), at[1].GetFloat()});
      }
      if (item.HasMember("decal")) {
        auto* tex = Director::getInstance()->getTextureCache()->addImage(item["decal"].GetString());
        if (!tex) continue;
        FilterGroundTexture(tex);
        auto* patch = GeneratedMesh::GroundDecal(tex, 254);
        patch->setPosition3D(pos + Vec3(0, -.026f, 0));
        patch->setScaleX(scale.x);
        patch->setScaleZ(scale.z);
        patch->setRotation3D({0, yaw, 0});
        patch->setCameraMask(kWorldMask);
        patch->setLightMask(0);
        scenery->addChild(patch);
        continue;
      }
      if (!item.HasMember("prop")) continue;
      const std::string id = item["prop"].GetString();
      if (floor_only && id != "region_floor") continue;
      auto* prop = AddProp(scenery, id, pos, scale, yaw);
      if (!prop) continue;
      if (item.HasMember("texture")) {
        auto* tex =
            Director::getInstance()->getTextureCache()->addImage(item["texture"].GetString());
        if (tex) {
          FilterGroundTexture(tex, id == "region_floor");
          prop->setTexture(tex);
        }
      }
      lit.push_back(prop);
      const auto box = prop->getAABB();
      const float height = box._max.y - box._min.y;
      const bool cast = item.HasMember("shadow") ? item["shadow"].GetBool() : height > .52f;
      if (cast) Shadow(scenery, p3d::Prop(id), {pos.x, 0, pos.z}, scale, yaw, height > 2.1f);
      if (item.HasMember("landmark") && item["landmark"].GetBool()) landmark = prop;
      if (id == "vault_chest") {
        hinge = Node::create();
        hinge->setCameraMask(kWorldMask);
        hinge->setPosition3D({0, 1.15f, -.66f});
        prop->addChild(hinge);
        if (auto* lid = AddProp(hinge, "vault_lid", Vec3::ZERO)) lit.push_back(lid);
      }
      if (item.HasMember("flameHeight")) {
        const float radius = item.HasMember("glowRadius") ? item["glowRadius"].GetFloat() : 3.8f;
        const auto tone = Triple(item, "glowColor", {255, 157, 65});
        Fire(pos, pos.y + item["flameHeight"].GetFloat() * scale.y, radius,
             {static_cast<uint8_t>(tone.x), static_cast<uint8_t>(tone.y),
              static_cast<uint8_t>(tone.z)},
             id == "camp_hearth" ? 1.84f * scale.y
             : id == "brazier"   ? .85f * scale.y
                                 : 0.f);
      }
    }
  }

  void DrawStage(Stage next) {
    flames.clear();
    scenery->removeAllChildren();
    landmark = nullptr;
    hinge = nullptr;
    lid_open = false;
    trail.clear();
    // The lower camera draws the Blender terrain at the encounter landmark. This pass
    // keeps actor picking, combat animation and screen-space formation slots together.
    if (region == "landmark") {
      camera->setBackgroundBrush(LandmarkDepthBrush::Create());
      ambient->setColor({115, 128, 142});
      sun->setColor({190, 169, 137});
      return;
    }
    const char* key = next == Stage::kBoss                                 ? "boss"
                      : next == Stage::kFork                               ? "fork"
                      : next == Stage::kSelection || next == Stage::kStudy ? "selection"
                                                                           : "battle";
    const char* room = next == Stage::kShop       ? "shop"
                       : next == Stage::kTreasure ? "treasure"
                       : next == Stage::kCamp     ? "camp"
                                                  : nullptr;
    if (!prefabs.IsObject() || !prefabs.HasMember(region.c_str())) {
      AddProp(scenery, "floor", {0, -.08f, 0}, {72, 1, 72});
      return;
    }
    const auto& kit = prefabs[region.c_str()];
    auto color = [&](const char* name) {
      auto v = Triple(kit, name, {160, 160, 160});
      return Color3B(static_cast<uint8_t>(v.x), static_cast<uint8_t>(v.y),
                     static_cast<uint8_t>(v.z));
    };
    ambient->setColor(color("ambient"));
    sun->setColor(color("sun"));
    camera->setBackgroundBrush(
        CameraBackgroundBrush::createColorBrush(Color4F(.12f, .16f, .19f, 1), 1));
    if (kit.HasMember("trail")) trail = kit["trail"].GetString();
    std::vector<Sprite3D*> lit;
    if (kit.HasMember("base")) Place(kit["base"], lit, next == Stage::kStudy);
    const char* layout = room ? "room" : key;
    if (next != Stage::kStudy && kit.HasMember(layout)) Place(kit[layout], lit);
    if (room && prefabs.HasMember("rooms") && prefabs["rooms"].HasMember(room))
      Place(prefabs["rooms"][room], lit);
    for (auto* object : lit) {
      Vec3 at;
      object->getNodeToWorldTransform().getTranslation(&at);
      LightObject(object, at);
    }
  }

  void FitStudy(Body& b) {
    const Rect frame{25, 93, 190, 156};
    b.root->setScale(1.f);
    // Perspective foreshortening depends on the species' full width and depth.
    // Fit the projected bind bounds, then recenter at the same ground height.
    for (int pass = 0; pass < 3; ++pass) {
      const auto box = b.model->getAABB();
      Vec2 low{10000, 10000}, high{-10000, -10000};
      for (float x : {box._min.x, box._max.x})
        for (float y : {box._min.y, box._max.y})
          for (float z : {box._min.z, box._max.z}) {
            auto q = camera->projectGL({x, y, z});
            low.x = std::min(low.x, q.x);
            low.y = std::min(low.y, q.y);
            high.x = std::max(high.x, q.x);
            high.y = std::max(high.y, q.y);
          }
      float ratio = std::min(frame.size.width / std::max(1.f, high.x - low.x),
                             frame.size.height / std::max(1.f, high.y - low.y));
      b.root->setScale(b.root->getScale() * std::clamp(ratio, .6f, 3.f));
      auto foot = camera->projectGL(b.root->getPosition3D());
      b.root->setPosition3D(
          GroundPoint(foot + Vec2(frame.getMidX(), frame.getMidY()) - (low + high) * .5f));
    }
  }

  void Arrange() {
    for (bool ally : {true, false}) {
      std::vector<Body*> side;
      for (int id : order) {
        auto& b = bodies.at(id);
        if (b.actor.ally == ally) side.push_back(&b);
      }
      const int count = static_cast<int>(side.size());
      for (int i = 0; i < count; ++i) {
        auto& b = *side[i];
        Vec2 screen;
        if (stage == Stage::kStudy) {
          screen = {122, 100};
        } else if (stage == Stage::kShop || stage == Stage::kTreasure || stage == Stage::kCamp) {
          screen = {250, 114};
        } else if (stage == Stage::kSelection) {
          screen = {450.f + (i - (count - 1) * .5f) * 48, 177};
        } else if (stage == Stage::kFork) {
          screen = {307.f + (i - (count - 1) * .5f) * 35, 120};
        } else {
          // Stagger narrow groups in depth; spread larger groups across the enemy half.
          const int columns = std::min(count, 3);
          const int column = i % columns;
          const int row = i / columns;
          float x = ally ? .24f : .72f;
          if (count > 1) {
            const float start = ally ? .14f : .48f;
            const float width = ally ? .21f : .41f;
            x = start + width * (column + .5f) / columns;
          }
          const float y =
              (ally ? .33f : .54f) + (count == 1 ? 0 : .16f * (column % 2)) - .18f * row;
          screen = {arena.origin.x + arena.size.width * x, arena.origin.y + arena.size.height * y};
        }
        if (!walking || b.actor.id != walker) b.root->setPosition3D(GroundPoint(screen));
        const float yaw = Facing(*stage, ally);
        b.model->setRotation3D({0, yaw, 0});
        if (stage == Stage::kStudy) FitStudy(b);
        LightObject(b.model, b.root->getPosition3D());
      }
    }
  }

  float Animate(Body& body, const std::string& action) {
    constexpr int idleTag = 131, walkTag = 132;
    for (int tag : {idleTag, walkTag}) {
      if (auto* loop = dynamic_cast<RepeatForever*>(body.model->getActionByTag(tag))) {
        loop->getInnerAction()->stop();
        body.model->stopAction(loop);
      }
    }
    auto* take = p3d::MakeAnimation(body.actor.model, action);
    float length = take ? take->getDuration() : .42f;
    bool idle = action == "Idle", walk = action == "Walk";
    body.remaining = idle || walk ? std::numeric_limits<float>::infinity() : length;
    if (!take) return length;
    if (idle || walk) {
      if (walk) take->setSpeed(speed);
      auto* loop = RepeatForever::create(take);
      loop->setTag(idle ? idleTag : walkTag);
      body.model->runAction(loop);
      // Give a formation of identical creatures independent breathing phases.
      if (idle && body.actor.id > 0) {
        take->step(0);
        take->step(length * ((body.actor.id * 37) % 97) / 97.f);
      }
    } else {
      take->setSpeed(speed);
      take->setTag(130);
      body.model->runAction(take);
    }
    return length;
  }

  void SettleDead(Body& body) {
    if (body.down) return;
    body.down = true;
    body.pivot->setPosition3D(Vec3::ZERO);
    Animate(body, "Death");
  }

  void HoldDeath(Body& body) {
    // Write the final skeletal transforms once; Bone3D keeps the local matrices.
    body.model->stopAllActions();
    auto* action = p3d::MakeAnimation(body.actor.model, "Death");
    if (action && action->getDuration() > .001f) {
      action->startWithTarget(body.model);
      action->update(1);
      action->stop();
    } else {
      body.pivot->setRotation3D({0, 0, 75});
    }
    body.remaining = std::numeric_limits<float>::infinity();
    body.down = true;
    if (body.cast_shadow) body.cast_shadow->setVisible(false);
  }

  void MarkSelection() {
    for (auto& [id, b] : bodies) b.highlight->setVisible(id == highlighted && b.actor.alive);
  }

  void AddBody(const Actor& actor, int side_index) {
    const auto& visual = p3d::Actor(actor.model);
    auto* root = Node::create();
    root->setName("actor-" + std::to_string(actor.id));
    auto* pivot = Node::create();
    auto* model = LoadModel(visual.model);
    if (!model) model = GeneratedMesh::MakeActor(std::max(.85f, visual.height), actor.ally);
    const float scale = stage == Stage::kSelection                                ? 1.86f
                        : stage == Stage::kBoss && !actor.ally && side_index == 0 ? 1.06f
                                                                                  : 1.f;
    model->setScale(scale);
    root->addChild(pivot);
    pivot->addChild(model);
    if (shadow_texture) {
      auto* shadow = GeneratedMesh::GroundDecal(shadow_texture);
      shadow->setScaleX(.69f * scale);
      shadow->setScaleZ(.51f * scale);
      shadow->setPosition3D({0, .072f, 0});
      pivot->addChild(shadow);
    }
    const Color4F color =
        actor.ally ? (side_index == 0 ? Color4F(.30f, .87f, .91f, 1) : Color4F(1, .74f, .30f, 1))
                   : Color4F(.69f, .33f, .29f, 1);
    FloorMark(root, Color4F(color.r * .73f, color.g * .73f, color.b * .73f, .58f),
              actor.ally && side_index == 1 ? 4 : 24, .59f * scale, .016f);
    auto* cast = Shadow(pivot, visual.model, {0, 0, 0}, {scale, scale, scale},
                        Facing(*stage, actor.ally), false);
    auto* highlight = FloorMark(root, {1, .88f, .41f, 1}, 12, .84f * scale, .055f);
    highlight->setVisible(false);
    root->setCameraMask(kWorldMask, true);
    owner->addChild(root);
    auto& b = bodies
                  .emplace(actor.id, Body{actor, root, pivot, model, cast, highlight,
                                          std::max(.85f, visual.height) * scale})
                  .first->second;
    if (actor.alive)
      Animate(b, "Idle");
    else
      HoldDeath(b);
  }

  Vec3 Chest(const Body& b) const {
    return b.root->getPosition3D() + b.pivot->getPosition3D() + Vec3(0, b.height * .55f, 0);
  }

  void Burst(Vec3 position, const std::string& vfx) {
    const Color3B rgb = EffectColor(vfx);
    const Color4F tint(rgb.r / 255.f, rgb.g / 255.f, rgb.b / 255.f, 1.f);
    auto* burst = DrawNode::create();
    burst->setPosition3D(position);
    burst->setCameraMask(kWorldMask);
    if (vfx == "Ward" || vfx == "Aura" || vfx == "Poison") {
      burst->drawCircle(Vec2::ZERO, .58f, 0, 18, false, tint);
      for (int i = 0; i < 8; ++i) {
        const float a = i * kPi / 4;
        burst->drawDot({.57f * std::cos(a), .57f * std::sin(a)}, .10f, tint);
      }
    } else {
      for (int i = 0; i < 8; ++i) {
        const float a = i * kPi / 4 + .27f;
        const Vec2 dir(std::cos(a), std::sin(a));
        burst->drawSegment(dir * .22f, dir * (i % 2 ? .65f : .87f), .045f, tint);
      }
    }
    effects->addChild(burst);
    burst->runAction(Sequence::create(ScaleTo::create(.16f / speed, 1.35f),
                                      DelayTime::create(.08f / speed), RemoveSelf::create(),
                                      nullptr));
  }

  void Number(Vec3 where, int amount, const std::string& vfx) {
    if (amount < 0) return;
    auto* text = Label::createWithSystemFont(std::to_string(amount), "Arial", 17);
    if (!text) return;
    text->setTextColor(Color4B(EffectColor(vfx), 255));
    text->enableOutline(Color4B(30, 24, 30, 255), 2);
    text->setPosition(camera->projectGL(where));
    overlay->addChild(text);
    text->runAction(Sequence::create(
        Spawn::create(MoveBy::create(.5f / speed, {4, 19}), FadeOut::create(.5f / speed), nullptr),
        RemoveSelf::create(), nullptr));
  }

  void LaunchBolt(Vec3 a, Vec3 b, float duration, const std::string& vfx) {
    auto* bolt = AddProp(effects, "crystal", a, {.22f, .24f, .22f});
    if (!bolt) return;
    bolt->setColor(EffectColor(vfx));
    bolt->runAction(Sequence::create(MoveTo::create(std::max(.05f, duration) / speed, b),
                                     RemoveSelf::create(), nullptr));
  }

  void AdvanceCue(float dt) {
    if (cues.empty()) return;
    auto& cue = cues.front();
    auto source = bodies.find(cue.source);
    if (!cue.started) {
      cue.started = true;
      if (source != bodies.end() && !source->second.down) {
        cue.duration = std::clamp(Animate(source->second, cue.action), .12f, 2.5f);
        source->second.highlight->setVisible(true);
      }
      const auto& clip = source != bodies.end()
                             ? p3d::ActorClip(source->second.actor.model, cue.action)
                             : p3d::Clip(cue.action);
      cue.hit = std::clamp(clip.impact, .05f, .94f) * cue.duration;
    }
    const float previous = cue.elapsed;
    cue.elapsed += dt;
    if (source != bodies.end() && cue.action == "MeleeAttack" && !cue.targets.empty()) {
      const auto target = bodies.find(cue.targets.front().first);
      if (target != bodies.end()) {
        const float t = std::min(1.f, cue.elapsed / cue.duration);
        const Vec3 delta =
            target->second.root->getPosition3D() - source->second.root->getPosition3D();
        source->second.pivot->setPosition3D(delta * .18f * std::sin(kPi * t));
      }
    }
    if (cue.action == "RangedOrMagicAttack" && source != bodies.end() &&
        previous < cue.hit * .38f && cue.elapsed >= cue.hit * .38f) {
      for (const auto& [id, amount] : cue.targets) {
        auto it = bodies.find(id);
        if (it != bodies.end())
          LaunchBolt(Chest(source->second), Chest(it->second), cue.hit * .62f, cue.vfx);
      }
    }
    if (!cue.impacted && cue.elapsed >= cue.hit) {
      cue.impacted = true;
      for (const auto& [id, amount] : cue.targets) {
        auto it = bodies.find(id);
        if (it == bodies.end()) continue;
        auto& b = it->second;
        const Vec3 at = Chest(b);
        Burst(at, cue.vfx);
        Number(at + Vec3(0, .34f, 0), amount, cue.vfx);
        if (!b.actor.alive) {
          // Later queued hits can concern the same target. Settle at its final fact.
          bool later = false;
          for (size_t i = 1; i < cues.size() && !later; ++i)
            for (const auto& pair : cues[i].targets)
              if (pair.first == id) later = true;
          if (!later) SettleDead(b);
        } else if (id != cue.source && amount >= 0)
          Animate(b, "Hit");
      }
    }
    if (cue.elapsed >= cue.duration) {
      if (source != bodies.end()) source->second.pivot->setPosition3D(Vec3::ZERO);
      cues.pop_front();
      MarkSelection();
    }
  }
};

World3D::World3D() : impl_(std::make_unique<Impl>()) {}
World3D::~World3D() = default;

World3D* World3D::Attach(Scene* scene) {
  auto* world = new (std::nothrow) World3D();
  if (!world || !world->init()) {
    delete world;
    return nullptr;
  }
  world->autorelease();
  auto& impl = *world->impl_;
  impl.owner = world;
  impl.shadow_texture = CreateRadialTexture(false);
  impl.fire_texture = CreateRadialTexture(true);
  auto* director = Director::getInstance();
  if (director->getProjection() != Director::Projection::_2D)
    director->setProjection(Director::Projection::_2D);
  const auto size = director->getWinSize();
  impl.camera = Camera::createPerspective(38, size.width / size.height, .35f, 140);
  impl.camera->setCameraFlag(CameraFlag::USER4);
  impl.camera->setDepth(-1);
  world->addChild(impl.camera);
  scene->getDefaultCamera()->setBackgroundBrush(CameraBackgroundBrush::createDepthBrush(1));
  impl.scenery = Node::create();
  impl.entrances = Node::create();
  impl.effects = Node::create();
  impl.overlay = Node::create();
  world->addChild(impl.scenery);
  world->addChild(impl.entrances);
  world->addChild(impl.effects);
  if (auto* atmosphere = CreateAtmosphere(size)) world->addChild(atmosphere);
  world->addChild(impl.overlay, 1);
  impl.ambient = AmbientLight::create({112, 107, 148});
  impl.sun = DirectionLight::create(kSunRay, {207, 157, 113});
  world->addChild(impl.ambient);
  world->addChild(impl.sun);
  const auto file = FileUtils::getInstance()->getStringFromFile("3d/stages.json");
  if (!file.empty()) impl.prefabs.Parse(file.c_str());
  scene->addChild(world, -1);
  impl.CameraPose();
  world->scheduleUpdate();
  return world;
}

void World3D::setVisible(bool visible) {
  Node::setVisible(visible);
  if (impl_->camera) impl_->camera->setVisible(visible);
  if (!visible) {
    impl_->walking = false;
    impl_->arrived = {};
  }
}

void World3D::SetStage(Stage stage, const std::string& region) {
  auto& w = *impl_;
  if (w.stage == stage && w.region == region) {
    if (stage == Stage::kFork && w.fork_camera_moved && !w.walking) {
      w.CameraPose();
      w.Arrange();
      w.fork_camera_moved = false;
    }
    return;
  }
  w.walking = false;
  w.fork_camera_moved = false;
  w.arrived = {};
  w.cues.clear();
  w.highlighted = -1;
  for (auto& pair : w.bodies) pair.second.root->removeFromParent();
  w.bodies.clear();
  w.order.clear();
  w.routes.clear();
  w.effects->removeAllChildren();
  w.overlay->removeAllChildren();
  w.entrances->removeAllChildren();
  w.stage = stage;
  w.region = region;
  w.CameraPose();
  w.DrawStage(stage);
}

void World3D::SetBattleArea(Rect area) {
  if (area.size.width <= 0 || area.size.height <= 0 || impl_->arena.equals(area)) return;
  impl_->arena = area;
  impl_->Arrange();
}

void World3D::SetActors(const std::vector<Actor>& actors) {
  auto& w = *impl_;
  if (!w.stage) SetStage(Stage::kBattle);
  std::vector<int> ids;
  int allies = 0;
  int foes = 0;
  bool changed = false;
  for (const auto& actor : actors) {
    if (actor.id < 0 || std::find(ids.begin(), ids.end(), actor.id) != ids.end()) continue;
    ids.push_back(actor.id);
    const int side = actor.ally ? allies++ : foes++;
    auto found = w.bodies.find(actor.id);
    if (found != w.bodies.end() &&
        (found->second.actor.model != actor.model || found->second.actor.ally != actor.ally ||
         (!found->second.actor.alive && actor.alive))) {
      found->second.root->removeFromParent();
      w.bodies.erase(found);
      found = w.bodies.end();
    }
    if (found == w.bodies.end()) {
      w.AddBody(actor, side);
      changed = true;
    } else {
      auto& b = found->second;
      b.actor.alive = actor.alive;
      if (!actor.alive) {
        b.highlight->setVisible(false);
        if (w.cues.empty()) w.SettleDead(b);
      }
    }
  }
  for (auto it = w.bodies.begin(); it != w.bodies.end();) {
    if (std::find(ids.begin(), ids.end(), it->first) == ids.end()) {
      it->second.root->removeFromParent();
      it = w.bodies.erase(it);
    } else {
      ++it;
    }
  }
  if (changed || ids != w.order) {
    w.order = std::move(ids);
    w.Arrange();
  }
}

void World3D::SetRoutes(const std::vector<Route>& routes) {
  auto& w = *impl_;
  if (SameRoutes(w.routes, routes)) return;
  w.routes.clear();
  w.entrances->removeAllChildren();
  const int n = static_cast<int>(routes.size());
  const float width = n > 4 ? 1.35f : 2.f;
  const Vec2 join{291, 142};
  auto* texture = Director::getInstance()->getTextureCache()->addImage(
      w.trail.empty() ? "3d/props/lane_albedo.png" : w.trail);
  FilterGroundTexture(texture);
  const auto road = [&](const std::vector<Vec3>& path, float breadth, float level) {
    if (auto* street = GeneratedMesh::Street(path, breadth, texture)) {
      street->setPosition3D({0, level, 0});
      w.entrances->addChild(street);
      w.LightObject(street, path[path.size() / 2]);
    }
  };
  const auto start = w.GroundPoint(join);
  road(RoundCorners(
           {w.GroundPoint({390, -58}), w.GroundPoint({354, 50}), w.GroundPoint({314, 99}), start}),
       2.48f, .015f);
  if (auto* crossing = GeneratedMesh::Crossing(1.92f, texture)) {
    crossing->setPosition3D(start + Vec3(0, .053f, 0));
    w.entrances->addChild(crossing);
    w.LightObject(crossing, start);
  }
  for (int i = 0; i < n; ++i) {
    const float part = n == 1 ? .5f : static_cast<float>(i) / (n - 1);
    const Vec2 target{142 + part * 363,
                      n == 1 ? 244.f : 222.f + 25.f * std::sin(part * kPi) - 11.f * part};
    const auto end = w.GroundPoint(target);
    const Vec2 turn = join + (target - join) * .49f + Vec2(i % 2 ? 17.f : -13.f, 6.f - 9.f * part);
    const auto mid = w.GroundPoint(turn);
    std::vector<Vec3> path = RoundCorners({start, mid, end});
    // Beyond each sign the lane skirts the outer buildings. Only the approach
    // is a selectable route; distant scenery never captures a different exit.
    Vec2 bend, beyond;
    if (part < .34f) {
      bend = {157, 297};
      beyond = {177, 421};
    } else if (part > .67f) {
      bend = {584, 214};
      beyond = {712, 234};
    } else {
      bend = {339, 292};
      beyond = {399, 418};
    }
    auto visual = path;
    auto tail = RoundCorners({end, w.GroundPoint(bend), w.GroundPoint(beyond)});
    visual.insert(visual.end(), tail.begin() + 1, tail.end());
    road(visual, width, .023f + .004f * i);
    std::string type = routes[i].kind;
    std::transform(type.begin(), type.end(), type.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const std::string icon = type == "boss"    ? "gate"
                             : type == "elite" ? "crystal"
                             : type == "rest"  ? "torch"
                                               : "sign";
    const auto tangent = (end - mid).getNormalized();
    const float shoulder = i % 2 == 0 ? 1.f : -1.f;
    const Vec3 sign = end + Vec3(tangent.z, 0, -tangent.x) * (.60f * width * shoulder);
    const Vec3 scale{.90f, .94f, .90f};
    if (auto* prop = AddProp(w.entrances, icon, sign, scale, 17.f + 9.f * i)) {
      w.LightObject(prop, sign);
      w.Shadow(w.entrances, p3d::Prop(icon), sign, scale, 17.f + 9.f * i, false);
    }
    const float h = icon == "gate" ? 3.2f : 1.75f;
    const float r = width * .58f;
    const Vec3 low{std::min(end.x - r, sign.x - .66f), -.08f, std::min(end.z - r, sign.z - .66f)};
    const Vec3 high{std::max(end.x + r, sign.x + .66f), h, std::max(end.z + r, sign.z + .66f)};
    w.routes.push_back({routes[i], end, AABB(low, high), width * .5f, std::move(path), sign});
  }
}

namespace {
template <typename Visit>
int Pick(const Camera* camera, Vec2 point, Visit visit) {
  const auto size = Director::getInstance()->getWinSize();
  if (!Rect(0, 0, size.width, size.height).containsPoint(point)) return -1;
  const Vec3 a = camera->unprojectGL({point.x, point.y, 0});
  const Vec3 b = camera->unprojectGL({point.x, point.y, 1});
  const Ray ray(a, b - a);
  float best = (b - a).length();
  int result = -1;
  visit([&](int id, const AABB& box) {
    float distance = 0;
    if (ray.intersects(box, &distance) && distance >= 0 && distance < best) {
      best = distance;
      result = id;
    }
  });
  return result;
}
}  // namespace

bool World3D::PickLandmark(Vec2 point) const {
  if (!isVisible() || !impl_->landmark) return false;
  return Pick(impl_->camera, point, [this](auto consider) {
           auto box = impl_->landmark->getAABB();
           if (impl_->hinge) box._max.y += 1.f;
           consider(0, box);
         }) == 0;
}

void World3D::OpenLandmark(bool open) {
  auto& w = *impl_;
  if (!w.hinge || w.lid_open == open) return;
  w.lid_open = open;
  w.hinge->stopAllActions();
  w.hinge->runAction(EaseSineOut::create(RotateTo::create(.36f, Vec3(open ? -78.f : 0.f, 0, 0))));
}

int World3D::PickActor(Vec2 point) const {
  if (!isVisible() || impl_->walking) return -1;
  return Pick(impl_->camera, point, [this](auto consider) {
    for (const auto& [id, b] : impl_->bodies)
      if (b.actor.alive) consider(id, BodyBox(b));
  });
}

int World3D::PickRoute(Vec2 point) const {
  if (!isVisible() || impl_->walking || impl_->stage != Stage::kFork) return -1;
  const auto size = Director::getInstance()->getWinSize();
  if (!Rect(0, 0, size.width, size.height).containsPoint(point)) return -1;
  const int sign = Pick(impl_->camera, point, [this](auto consider) {
    for (const auto& r : impl_->routes) consider(r.route.id, r.bounds);
  });
  if (sign >= 0) return sign;
  // Pick the paving as well as the physical sign. Intersect the ray with the
  // common floor and measure its distance from each paved branch's centerline.
  const auto ground = impl_->GroundPoint(point);
  if (impl_->routes.empty() ||
      (ground - impl_->routes.front().path.front()).lengthSquared() < 1.35f * 1.35f)
    return -1;
  float best = std::numeric_limits<float>::infinity();
  int choice = -1;
  for (const auto& route : impl_->routes) {
    for (size_t i = 1; i < route.path.size(); ++i) {
      const auto& a = route.path[i - 1];
      const auto& b = route.path[i];
      const Vec2 axis{b.x - a.x, b.z - a.z}, offset{ground.x - a.x, ground.z - a.z};
      const float along = offset.dot(axis) / std::max(.0001f, axis.lengthSquared());
      if (along < 0.f || along > 1.f) continue;
      const float dist = (offset - axis * along).lengthSquared();
      if (dist < best && dist <= route.half_width * route.half_width) {
        best = dist;
        choice = route.route.id;
      }
    }
  }
  return choice;
}

Vec2 World3D::HeadPoint(int id) const {
  auto it = impl_->bodies.find(id);
  if (it == impl_->bodies.end()) return {-1000, -1000};
  const auto& b = it->second;
  return impl_->camera->projectGL(b.root->getPosition3D() + b.pivot->getPosition3D() +
                                  Vec3(0, b.height + .07f, 0));
}

Rect World3D::ActorBounds(int id) const {
  const auto it = impl_->bodies.find(id);
  if (it == impl_->bodies.end()) return Rect::ZERO;
  const AABB box = BodyBox(it->second);
  float left = 1e6f, bottom = 1e6f, right = -1e6f, top = -1e6f;
  for (float x : {box._min.x, box._max.x})
    for (float y : {box._min.y, box._max.y})
      for (float z : {box._min.z, box._max.z}) {
        const auto p = impl_->camera->projectGL({x, y, z});
        left = std::min(left, p.x);
        right = std::max(right, p.x);
        bottom = std::min(bottom, p.y);
        top = std::max(top, p.y);
      }
  return {left, bottom, right - left, top - bottom};
}

Vec2 World3D::RoutePoint(int id) const {
  for (const auto& r : impl_->routes)
    if (r.route.id == id) return impl_->camera->projectGL(r.sign + Vec3(0, 1.78f, 0));
  return {-1000, -1000};
}

void World3D::Highlight(int id) {
  if (impl_->highlighted == id) return;
  impl_->highlighted = id;
  impl_->MarkSelection();
}

void World3D::Play(int source, int target, const std::string& action, const std::string& vfx,
                   int amount) {
  PlayGroup(source, {{target, amount}}, action, vfx);
}

void World3D::PlayGroup(int source, const std::vector<std::pair<int, int>>& targets,
                        const std::string& action, const std::string& vfx) {
  impl_->cues.push_back({source, targets, action, vfx});
}

void World3D::SetPlaybackSpeed(float speed) {
  auto& w = *impl_;
  speed = std::clamp(speed, .25f, 4.f);
  if (w.speed == speed) return;
  w.speed = speed;
  for (auto& pair : w.bodies) {
    auto* action = pair.second.model->getActionByTag(130);
    if (auto* take = dynamic_cast<Animate3D*>(action)) take->setSpeed(w.speed);
    if (auto* walk = dynamic_cast<RepeatForever*>(pair.second.model->getActionByTag(132)))
      static_cast<Animate3D*>(walk->getInnerAction())->setSpeed(w.speed);
  }
}

void World3D::Skip() {
  auto& w = *impl_;
  w.cues.clear();
  w.effects->removeAllChildren();
  w.overlay->removeAllChildren();
  for (auto& [id, b] : w.bodies) {
    b.model->stopAllActions();
    b.pivot->setPosition3D(Vec3::ZERO);
    if (b.actor.alive)
      w.Animate(b, "Idle");
    else
      w.HoldDeath(b);
  }
  w.MarkSelection();
  if (w.walking) {
    w.walking = false;
    auto done = std::move(w.arrived);
    if (done) done();
  }
}

void World3D::WalkTo(int id, std::function<void()> done) {
  auto& w = *impl_;
  if (w.walking) return;
  auto r = std::find_if(w.routes.begin(), w.routes.end(),
                        [id](const Entrance& route) { return route.route.id == id; });
  if (w.stage != Stage::kFork || r == w.routes.end() || !isVisible()) {
    if (done) done();
    return;
  }
  auto it = std::find_if(w.bodies.begin(), w.bodies.end(),
                         [](const auto& pair) { return pair.second.actor.ally; });
  if (it == w.bodies.end()) {
    const Actor traveler{0, "hero", true, true};
    w.AddBody(traveler, 0);
    w.order.push_back(0);
    w.Arrange();
    it = w.bodies.find(0);
  }
  auto& b = it->second;
  w.walker = b.actor.id;
  w.walk_time = 0;
  w.walking = true;
  w.fork_camera_moved = true;
  w.walk_path = r->path;
  w.walk_path.insert(w.walk_path.begin(), b.root->getPosition3D());
  w.arrived = std::move(done);
  w.Animate(b, "Walk");
}

void World3D::update(float dt) {
  if (!isVisible()) return;
  auto& w = *impl_;
  const float step = std::max(0.f, dt) * w.speed;
  w.fire_time += dt;
  for (size_t i = 0; i < w.flames.size(); ++i) {
    auto& f = w.flames[i];
    const float wave = .55f * std::sin(w.fire_time * 5.3f + i * 1.93f) +
                       .29f * std::sin(w.fire_time * 9.1f + i * .83f);
    f.point->setIntensity(2.0f + .17f * wave);
    f.pool->setOpacity(static_cast<unsigned char>(169 + 11 * wave));
    f.bloom->setScale(.073f + .007f * wave);
    if (f.tongue) {
      const float stretch = .10f * wave + .046f * std::sin(w.fire_time * 8.9f + i);
      f.tongue->setScaleX(f.tongue_scale * (1 - stretch * .58f));
      f.tongue->setScaleY(f.tongue_scale * (1 + stretch));
      f.tongue->setOpacity(static_cast<unsigned char>(242 + 11 * wave));
    }
  }
  w.AdvanceCue(step);
  for (auto& [id, b] : w.bodies) {
    if (!b.actor.alive && !b.down && w.cues.empty()) w.SettleDead(b);
    b.remaining -= step;
    if (b.remaining > 0) continue;
    if (b.down)
      w.HoldDeath(b);
    else
      w.Animate(b, w.walking && id == w.walker ? "Walk" : "Idle");
  }
  if (!w.walking) return;
  w.walk_time = std::min(1.f, w.walk_time + step / .85f);
  const float t = w.walk_time * w.walk_time * (3 - 2 * w.walk_time);
  const auto it = w.bodies.find(w.walker);
  if (it != w.bodies.end() && w.walk_path.size() >= 2) {
    float length = 0;
    for (size_t i = 1; i < w.walk_path.size(); ++i)
      length += (w.walk_path[i] - w.walk_path[i - 1]).length();
    float distance = t * length;
    for (size_t i = 1; i < w.walk_path.size(); ++i) {
      const auto delta = w.walk_path[i] - w.walk_path[i - 1];
      const float segment = delta.length();
      if (distance <= segment || i + 1 == w.walk_path.size()) {
        const auto pos =
            w.walk_path[i - 1] + delta * std::min(1.f, distance / std::max(.0001f, segment));
        it->second.root->setPosition3D(pos);
        it->second.model->setRotation3D({0, std::atan2(delta.x, delta.z) * 180.f / kPi, 0});
        w.LightObject(it->second.model, pos);
        break;
      }
      distance -= segment;
    }
  }
  w.CameraPose(t);
  if (w.walk_time >= 1) {
    w.walking = false;
    auto done = std::move(w.arrived);
    if (done) done();
  }
}

}  // namespace arena::presentation3d
