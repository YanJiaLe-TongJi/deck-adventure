#include "view/presentation3d/diorama_map_scene_3d.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

#include "2d/CCCameraBackgroundBrush.h"
#include "3d/CCMesh.h"
#include "view/presentation3d/visual_registry.h"
#include "view/zipline_presentation.h"

namespace arena::presentation3d {
using namespace cocos2d;
namespace ex = exploration;
namespace {
constexpr unsigned short kMask = static_cast<unsigned short>(CameraFlag::USER2);
constexpr auto kLight = LightFlag::LIGHT15;
constexpr float kPi = 3.14159265f;
const Vec3 kEye(0, .76f, .65f);
Vec3 World(ex::Vec3 p) { return {p.x, p.y, p.z}; }
float Smooth(float t) { return t * t * (3.f - 2.f * t); }
Color3B Blend(Color3B a, Color3B b, float t) {
  return Color3B(static_cast<GLubyte>(a.r + (b.r - a.r) * t),
                 static_cast<GLubyte>(a.g + (b.g - a.g) * t),
                 static_cast<GLubyte>(a.b + (b.b - a.b) * t));
}

// The Blender export groups triangles by material in 16-bit Cocos batches.
// Preserve UV seams and repeating paving UVs. Sprite3D's shader flips V.
class MapMesh final : public Sprite3D {
 public:
  static MapMesh* Terrain(const std::string& file, bool lit = true) {
    const auto data = FileUtils::getInstance()->getDataFromFile(file);
    if (data.getSize() < 8 || std::memcmp(data.getBytes(), "VLY2", 4)) return nullptr;
    const auto* p = data.getBytes() + 4;
    const auto* end = data.getBytes() + data.getSize();
    auto u32 = [&p]() {
      uint32_t v;
      std::memcpy(&v, p, 4);
      p += 4;
      return v;
    };
    auto i16 = [&p]() {
      int16_t v;
      std::memcpy(&v, p, 2);
      p += 2;
      return v;
    };
    auto i32 = [&p]() {
      int32_t v;
      std::memcpy(&v, p, 4);
      p += 4;
      return v;
    };
    const auto chunks = u32();
    if (!chunks || chunks > 512) return nullptr;
    auto* result = new MapMesh();
    result->init();
    result->autorelease();
    std::vector<Texture2D*> textures;
    for (uint32_t batch = 0; batch < chunks; ++batch) {
      if (end - p < 12) return nullptr;
      const uint32_t material = u32(), count = u32(), indices = u32();
      if (!count || count > 65535 || !indices || indices % 3 ||
          uint64_t(count) * 17 + uint64_t(indices) * 2 > static_cast<uint64_t>(end - p))
        return nullptr;
      // The unlit terrain and combat shadow quads share Cocos's position/UV input layout.
      std::vector<float> pos(count * 3), normals(lit ? count * 3 : 0), uv(count * 2);
      for (uint32_t i = 0; i < count; ++i) {
        for (int k = 0; k < 3; ++k) pos[i * 3 + k] = i16() / 128.f;
        if (lit) {
          for (int k = 0; k < 3; ++k) normals[i * 3 + k] = static_cast<int8_t>(*p++) / 124.f;
        } else {
          p += 3;
        }
        uv[2 * i] = i32() / 65536.f;
        uv[2 * i + 1] = 1.f - i32() / 65536.f;
      }
      Mesh::IndexArray triangles(indices);
      std::memcpy(triangles.data(), p, indices * 2);
      p += indices * 2;
      if (*std::max_element(triangles.begin(), triangles.end()) >= count) return nullptr;
      result->addMesh(Mesh::create(pos, normals, uv, triangles));
      const auto stem = file.substr(0, file.find_last_of('/') + 1) + "material-" +
                        std::to_string(material);
      const auto path = FileUtils::getInstance()->isFileExist(stem + ".jpg") ? stem + ".jpg"
                                                                            : stem + ".png";
      auto* texture = Director::getInstance()->getTextureCache()->addImage(path);
      if (!texture) return nullptr;
      if (!texture->hasMipmaps()) texture->generateMipmap();
      Texture2D::TexParams sample;
      sample.sAddressMode = sample.tAddressMode = backend::SamplerAddressMode::REPEAT;
      sample.minFilter = backend::SamplerFilter::LINEAR_MIPMAP_LINEAR;
      texture->setTexParameters(sample);
      textures.push_back(texture);
    }
    if (p != end) return nullptr;
    result->genMaterial(lit);
    for (size_t i = 0; i < textures.size(); ++i)
      result->getMeshByIndex(static_cast<int>(i))->setTexture(textures[i]);
    result->setLightMask(lit ? static_cast<unsigned>(kLight) : 0);
    return result;
  }

  static MapMesh* Rings(const std::vector<Vec3>& centres, float radius, float width) {
    std::vector<float> pos;
    Mesh::IndexArray triangles;
    constexpr int sides = 32;
    for (Vec3 c : centres) {
      const auto base = static_cast<unsigned short>(pos.size() / 3);
      for (int i = 0; i < sides; ++i) {
        const float a = 2 * kPi * i / sides;
        for (float r : {radius, radius - width})
          pos.insert(pos.end(), {c.x + r * std::cos(a), c.y, c.z + r * std::sin(a)});
      }
      for (int i = 0; i < sides; ++i) {
        auto a = static_cast<unsigned short>(base + i * 2),
             b = static_cast<unsigned short>(base + ((i + 1) % sides) * 2);
        triangles.insert(triangles.end(),
                         {a, static_cast<unsigned short>(a + 1), b, b,
                          static_cast<unsigned short>(a + 1), static_cast<unsigned short>(b + 1)});
      }
    }
    auto* ring = new MapMesh();
    ring->init();
    ring->addMesh(Mesh::create(pos, {}, {}, triangles));
    ring->genMaterial(false);
    ring->setLightMask(0);
    ring->autorelease();
    return ring;
  }
};

void Animate(Sprite3D* piece, const std::string& key, const std::string& action, bool repeat) {
  if (!piece) return;
  piece->stopAllActions();
  if (auto* clip = p3d::MakeAnimation(key, action)) {
    if (repeat)
      piece->runAction(RepeatForever::create(clip));
    else
      piece->runAction(clip);
  }
}
Sprite3D* Model(Node* parent, const std::string& file, Vec3 foot, float height,
                float max_span = std::numeric_limits<float>::max()) {
  auto* model = Sprite3D::create(file);
  if (!model) return nullptr;
  const auto box = model->getAABB();
  const auto extent = box._max - box._min;
  const float scale = std::min(height / std::max(.01f, extent.y),
                               max_span / std::max({.01f, extent.x, extent.z}));
  model->setScale(scale);
  model->setPosition3D(foot - Vec3(0, box._min.y * scale, 0));
  model->setLightMask(static_cast<unsigned>(kLight));
  parent->addChild(model);
  return model;
}
}  // namespace

DioramaMapScene3D* DioramaMapScene3D::Attach(Scene* scene) {
  auto* v = new DioramaMapScene3D();
  if (!v->init()) {
    delete v;
    return nullptr;
  }
  v->autorelease();
  const auto size = Director::getInstance()->getWinSize();
  v->camera_ = Camera::createPerspective(38.f, size.width / size.height, .5f, 900.f);
  v->camera_->setCameraFlag(CameraFlag::USER2);
  v->camera_->setDepth(-2);
  v->sky_ = CameraBackgroundColorBrush::create({.20f, .29f, .37f, 1}, 1);
  v->camera_->setBackgroundBrush(v->sky_);
  v->addChild(v->camera_);
  scene->addChild(v, -2);
  v->scheduleUpdate();
  v->Hide();
  return v;
}
Vec3 DioramaMapScene3D::At(int id) const { return World(config_->nodes.at(id).Anchor()); }
void DioramaMapScene3D::Pose(Vec3 focus, float distance) {
  camera_->setPosition3D(focus + kEye * distance);
  camera_->lookAt(focus, Vec3::UNIT_Y);
}
void DioramaMapScene3D::ZoomAt(Vec2 screen, float wheel) {
  if (arrived_ || !baked_landscape_ || !wheel) return;
  const float next = std::clamp(map_scale_ * std::pow(.84f, wheel), .25f, 1.f);
  if (next == map_scale_) return;
  if (next < map_scale_) {
    const Vec3 origin = camera_->unprojectGL({screen.x, screen.y, 0});
    const Vec3 ray = camera_->unprojectGL({screen.x, screen.y, 1}) - origin;
    if (std::abs(ray.y) < .0001f) return;
    Vec3 hit = origin + ray * ((map_focus_.y - origin.y) / ray.y);
    const auto& box = baked_landscape_->getAABB();
    hit.x = std::clamp(hit.x, box._min.x, box._max.x);
    hit.z = std::clamp(hit.z, box._min.z, box._max.z);
    map_focus_ = map_focus_.lerp(hit, 1.f - next / map_scale_);
  } else {
    map_focus_ = map_focus_.lerp(home_, (next - map_scale_) / (1.f - map_scale_));
  }
  map_scale_ = next;
  Pose(map_focus_, home_distance_ * map_scale_);
}
void DioramaMapScene3D::Build() {
  if (scenery_) scenery_->removeFromParent();
  markers_.clear();
  blocks_.clear();
  trails_.clear();
  scenery_ = Node::create();
  addChild(scenery_);
  baked_landscape_ = nullptr;
  if (!config_->baked_scenery.empty()) {
    baked_landscape_ = MapMesh::Terrain(config_->baked_scenery, false);
    if (baked_landscape_)
      scenery_->addChild(baked_landscape_);
    else
      CCLOG("Cannot load baked landscape %s", config_->baked_scenery.c_str());
  }
  if (auto* terrain = MapMesh::Terrain(config_->scenery))
    scenery_->addChild(terrain);
  else
    CCLOG("Cannot load exploration diorama %s", config_->scenery.c_str());
  ambient_ = AmbientLight::create({142, 153, 163});
  sun_ = DirectionLight::create({.42f, -.85f, -.30f}, {242, 215, 164});
  const Vec3 plaza = At(config_->boss);
  fire_ = PointLight::create(plaza + Vec3(-4, 5, 0), {255, 115, 43}, 21);
  for (BaseLight* lamp : std::initializer_list<BaseLight*>{ambient_, sun_, fire_}) {
    lamp->setLightFlag(kLight);
    scenery_->addChild(lamp);
  }
  Vec3 low = At(0), high = low;
  for (size_t i = 0; i < config_->nodes.size(); ++i) {
    const auto pos = At(static_cast<int>(i));
    low = Vec3(std::min(low.x, pos.x), std::min(low.y, pos.y), std::min(low.z, pos.z));
    high = Vec3(std::max(high.x, pos.x), std::max(high.y, pos.y), std::max(high.z, pos.z));
    const float radius = baked_landscape_ ? 1.35f : 2.15f;
    auto* marker = MapMesh::Rings({Vec3::ZERO}, radius, radius * .30f);
    auto* rim = MapMesh::Rings({Vec3::ZERO}, radius * 1.11f, radius * .49f);
    rim->setColor({60, 52, 48});
    rim->setPosition3D({0, -.025f, 0});
    marker->addChild(rim);
    marker->setPosition3D(pos + Vec3(0, .48f, 0));
    scenery_->addChild(marker);
    markers_.push_back(marker);
  }
  home_ = (low + high) * .5f;
  if (baked_landscape_) {
    const auto& bounds = baked_landscape_->getAABB();
    home_.x = (bounds._min.x + bounds._max.x) * .5f;
    home_.z = (bounds._min.z + bounds._max.z) * .5f;
    home_.y += 1.6f;
  }
  const auto size = Director::getInstance()->getWinSize();
  const float vertical = std::tan(19.f * kPi / 180.f), aspect = size.width / size.height;
  home_distance_ = 35.f;
  for (const auto& node : config_->nodes) {
    const Vec3 delta = World(node.Anchor()) - home_;
    const float along = delta.dot(kEye);
    const float up = delta.y * kEye.z - delta.z * kEye.y;
    home_distance_ = std::max(
        home_distance_,
        along + std::max(std::abs(up) / vertical, std::abs(delta.x) / (vertical * aspect)) * 1.34f +
            7.f);
  }
  if (baked_landscape_) {
    // The exit and snow peaks stand beyond the last playable encounter.
    const auto& box = baked_landscape_->getAABB();
    const float back = home_.z - box._min.z;
    const float rise = box._max.y - home_.y;
    home_distance_ = std::max(home_distance_, rise * kEye.y - back * kEye.z +
                              (rise * kEye.z + back * kEye.y) / (vertical * .91f));
  }
  map_focus_ = home_;
  map_scale_ = 1.f;
  for (const auto& edge : config_->edges) {
    auto path = config_->Road(edge.from, edge.to);
    std::vector<Vec3> dots;
    float next = 1.4f;
    for (size_t i = 1; i < path.size(); ++i) {
      const Vec3 a = World(path[i - 1]), b = World(path[i]);
      const float length = a.distance(b);
      while (next < length) {
        dots.push_back(a.lerp(b, next / length) + Vec3(0, .43f, 0));
        next += 2.6f;
      }
      next -= length;
    }
    if (dots.empty()) dots.push_back((At(edge.from) + At(edge.to)) * .5f + Vec3(0, .43f, 0));
    auto* trail = MapMesh::Rings(dots, .34f, .33f);
    trail->setColor({255, 219, 117});
    scenery_->addChild(trail);
    trails_.push_back(trail);
    Node* block = nullptr;
    if (edge.breakable) {
      block = Node::create();
      block->setName(edge.roadblock_prop_id);
      scenery_->addChild(block);
      block->setPosition3D(World(edge.roadblock_position));
      Model(block, p3d::Prop(edge.roadblock_prop_id), Vec3::ZERO, 2.8f,
            baked_landscape_ ? 3.1f : std::numeric_limits<float>::max());
      const float radius = baked_landscape_ ? 1.55f : 2.15f;
      auto* outline = MapMesh::Rings({Vec3::ZERO}, radius, radius * .30f);
      outline->setPositionY(.23f);
      outline->setColor({229, 86, 62});
      block->addChild(outline);
      // Turn the obstruction across the local road tangent, including bends near a gate.
      float nearest = std::numeric_limits<float>::max();
      for (size_t i = 1; i < path.size(); ++i) {
        const Vec3 a = World(path[i - 1]), b = World(path[i]), d = b - a;
        if (d.lengthSquared() < .001f) continue;
        const auto p =
            a + d * std::clamp((block->getPosition3D() - a).dot(d) / d.lengthSquared(), 0.f, 1.f);
        const float gap = p.distanceSquared(block->getPosition3D());
        if (gap < nearest) {
          nearest = gap;
          block->setRotation3D({0, CC_RADIANS_TO_DEGREES(std::atan2(d.x, d.z)), 0});
        }
      }
    }
    blocks_.push_back(block);
  }
  hero_ = Model(scenery_, p3d::Actor("ironclad").model, At(config_->start),
                baked_landscape_ ? 2.3f : 4.7f);
  boss_ = Model(scenery_, p3d::Actor(config_->boss_visual).model, plaza,
                baked_landscape_ ? 3.8f : 6.4f);
  Animate(hero_, "ironclad", "Idle", true);
  Animate(boss_, config_->boss_visual, "Idle", true);
  beacon_ = Model(scenery_, p3d::Prop("brazier"), plaza + Vec3(-4, 0, 0), 2.6f);
  wave_ = MapMesh::Rings({Vec3::ZERO}, 1.f, .065f);
  wave_->setColor({255, 55, 40});
  wave_->setPosition3D(plaza + Vec3(0, 1.1f, 0));
  scenery_->addChild(wave_);
  wave_->setVisible(false);
  scenery_->setCameraMask(kMask, true);
}
void DioramaMapScene3D::Light(float level) {
  const Color3B ambient[] = {{107, 120, 137}, {88, 76, 91}, {72, 62, 83}};
  const Color3B sun[] = {{193, 174, 144}, {194, 125, 74}, {165, 86, 83}};
  const Color3B sky[] = {{56, 75, 91}, {76, 65, 74}, {52, 43, 60}};
  const int i = level < 1 ? 0 : 1;
  const float t = std::clamp(level - i, 0.f, 1.f);
  ambient_->setColor(Blend(ambient[i], ambient[i + 1], t));
  sun_->setColor(Blend(sun[i], sun[i + 1], t));
  if (baked_landscape_) {
    const Color3B grades[] = {{255, 255, 255}, {222, 180, 161}, {182, 139, 151}};
    baked_landscape_->setColor(Blend(grades[i], grades[i + 1], t));
  }
  fire_->setIntensity(.45f + level * .78f);
  const auto horizon = Blend(sky[i], sky[i + 1], t);
  sky_->setColor(Color4F(horizon.r / 255.f, horizon.g / 255.f, horizon.b / 255.f, 1.f));
  if (beacon_) beacon_->setColor(Blend({172, 139, 108}, {255, 148, 54}, std::min(1.f, level)));
}
void DioramaMapScene3D::Show(const ex::ExplorationEngine& map, bool battle_site) {
  if (config_ != map.shared_config()) {
    config_ = map.shared_config();
    Build();
  }
  setVisible(true);
  camera_->setVisible(true);
  for (BaseLight* lamp : std::initializer_list<BaseLight*>{ambient_, sun_, fire_})
    lamp->setEnabled(true);
  if (arrived_) return;
  const auto legal = map.GetLegalMoves();
  for (size_t i = 0; i < markers_.size(); ++i) {
    const int id = static_cast<int>(i);
    const bool open = std::find(legal.begin(), legal.end(), id) != legal.end();
    const bool cleared = map.states()[i] == ex::NodeState::kCleared;
    auto color = id == map.current()   ? Color3B(95, 235, 229)
                 : open                ? Color3B(255, 214, 102)
                 : id == config_->boss ? Color3B(241, 116, 83)
                 : cleared             ? Color3B(128, 154, 150)
                                       : Color3B(198, 183, 151);
    markers_[i]->setVisible(!battle_site);
    markers_[i]->setColor(color);
    markers_[i]->setScale(open || id == map.current() ? 1.15f : .74f);
  }
  for (size_t i = 0; i < blocks_.size(); ++i) {
    if (blocks_[i]) blocks_[i]->setVisible(map.blocked()[i]);
    const auto& e = config_->edges[i];
    trails_[i]->setVisible(!battle_site && !map.blocked()[i] &&
                           (e.from == map.current() || (!e.directed && e.to == map.current())));
  }
  if (hero_) {
    hero_->setVisible(!battle_site);
    hero_->setPosition3D(At(map.current()));
  }
  if (boss_) {
    boss_->setVisible(!battle_site);
    boss_->setPosition3D(At(config_->boss));
  }
  Light(static_cast<float>(std::min(2, map.overtime_steps())));
  if (battle_site) {
    const auto& framing = config_->nodes.at(map.current()).battle_camera;
    if (framing) {
      camera_->setPosition3D(World(framing->eye));
      camera_->lookAt(World(framing->focus), Vec3::UNIT_Y);
    } else {
      Pose(At(map.current()), std::clamp(home_distance_ * .18f, 20.f, 34.f));
    }
  } else {
    Pose(map_focus_, home_distance_ * map_scale_);
  }
}
void DioramaMapScene3D::Hide() {
  setVisible(false);
  camera_->setVisible(false);
  if (ambient_)
    for (BaseLight* lamp : std::initializer_list<BaseLight*>{ambient_, sun_, fire_})
      lamp->setEnabled(false);
}
Vec2 DioramaMapScene3D::ScreenPoint(int id) const {
  return camera_->projectGL(At(id) + Vec3(0, 1.25f, 0));
}
int DioramaMapScene3D::PickNode(Vec2 screen) const { return Pick(screen, false); }
int DioramaMapScene3D::PickRoadblock(Vec2 screen) const { return Pick(screen, true); }
int DioramaMapScene3D::Pick(Vec2 screen, bool roadblocks) const {
  if (!isVisible() || !config_ || arrived_) return -1;
  const Vec3 origin = camera_->unprojectGL({screen.x, screen.y, 0});
  const Vec3 ray = (camera_->unprojectGL({screen.x, screen.y, 1}) - origin).getNormalized();
  int hit = -1;
  float best = std::numeric_limits<float>::max();
  const size_t count = roadblocks ? blocks_.size() : markers_.size();
  for (size_t i = 0; i < count; ++i) {
    if (roadblocks && (!blocks_[i] || !blocks_[i]->isVisible())) continue;
    const Vec3 centre = roadblocks ? blocks_[i]->getPosition3D() : At(static_cast<int>(i));
    const Vec3 offset = centre + Vec3(0, 1.25f, 0) - origin;
    const float along = offset.dot(ray), perpendicular = (offset - ray * along).lengthSquared();
    constexpr float radius = 2.85f;
    if (along <= 0 || perpendicular > radius * radius) continue;
    const float entry = along - std::sqrt(radius * radius - perpendicular);
    if (entry < best) {
      best = entry;
      hit = static_cast<int>(i);
    }
  }
  return hit;
}
void DioramaMapScene3D::Travel(Sprite3D* piece, const std::string& actor,
                               const std::vector<int>& nodes, bool chase) {
  if (!piece || nodes.empty()) return;
  if (chase) {
    for (size_t i = 1; i < nodes.size(); ++i) {
      const int edge = config_->FindEdge(nodes[i - 1], nodes[i]);
      if (edge < 0 || config_->edges[edge].traversal != ex::EdgeTraversal::kZipline) continue;
      Travel(piece, actor, {nodes.begin(), nodes.begin() + i}, true);
      Slide(piece, actor, nodes[i - 1], nodes[i], true);
      Travel(piece, actor, {nodes.begin() + i, nodes.end()}, true);
      return;
    }
  }
  std::vector<Vec3> pts{At(nodes.front())};
  std::vector<float> distances{0.f};
  for (size_t i = 1; i < nodes.size(); ++i) {
    auto road = config_->Road(nodes[i - 1], nodes[i]);
    for (size_t j = 1; j < road.size(); ++j) {
      const auto p = World(road[j]);
      const float gap = pts.back().distance(p);
      if (gap < .01f) continue;
      distances.push_back(distances.back() + gap);
      pts.push_back(p);
    }
  }
  if (pts.size() < 2) return;  // Intercept at the plaza itself.
  const float duration = chase ? std::clamp(distances.back() / 36.f, 1.f, 6.f)
                               : std::clamp(distances.back() / 28.f, .45f, 2.1f);
  cues_.push_back(
      {duration,
       [this, piece, actor, pts, distances, chase](float t) {
         const float d = t * distances.back();
         const size_t j =
             std::min(pts.size() - 1,
                      static_cast<size_t>(std::upper_bound(distances.begin(), distances.end(), d) -
                                          distances.begin()));
         const auto p =
             pts[j - 1].lerp(pts[j], (d - distances[j - 1]) / (distances[j] - distances[j - 1]));
         const auto direction = pts[j] - pts[j - 1];
         piece->setPosition3D(p);
         piece->setRotation3D({0, CC_RADIANS_TO_DEGREES(std::atan2(direction.x, direction.z)), 0});
         if (chase)
           Pose(home_.lerp(p, .42f * Smooth(std::min(1.f, 4 * t))),
                home_distance_ * (1.f - .22f * Smooth(std::min(1.f, 4 * t))));
         if (t >= 1) Animate(piece, actor, "Idle", true);
       },
       [piece, actor] { Animate(piece, actor, "Walk", true); }});
}
void DioramaMapScene3D::Slide(Sprite3D* piece, const std::string& actor, int from, int to,
                              bool chase) {
  if (!piece) return;
  const auto a = config_->nodes[from].Anchor(), b = config_->nodes[to].Anchor();
  const float yaw = CC_RADIANS_TO_DEGREES(std::atan2(b.x - a.x, b.z - a.z));
  cues_.push_back({ex::presentation::kZiplineSeconds,
                   [this, piece, a, b, yaw, chase](float t) {
                     const auto ride = ex::presentation::SampleZipline(a, b, t);
                     const auto p = World(ride.foot);
                     piece->setPosition3D(p);
                     piece->setRotation3D({ride.lean, yaw, 0});
                     const float amount = chase ? .42f : .33f * std::sin(t * kPi);
                     Pose(map_focus_.lerp(p, amount), home_distance_ * map_scale_ * (1.f - .5f * amount));
                   },
                   [piece, actor] { Animate(piece, actor, "Idle", true); }});
}
void DioramaMapScene3D::Play(const std::vector<ex::MapEvent>& events, bool fast,
                             std::function<void(int)> alert, std::function<void()> arrived) {
  if (arrived_) return;
  speed_ = fast ? 2.25f : 1.f;
  elapsed_ = 0;
  beginning_ = true;
  arrived_ = std::move(arrived);
  for (const auto& event : events) {
    if (auto* move = std::get_if<ex::PlayerMovedEvent>(&event)) {
      if (move->traversal == ex::EdgeTraversal::kZipline)
        Slide(hero_, "ironclad", move->from, move->to, false);
      else
        Travel(hero_, "ironclad", {move->from, move->to}, false);
    } else if (auto* change = std::get_if<ex::OvertimeTierChangedEvent>(&event)) {
      const int level = static_cast<int>(change->tier);
      cues_.push_back({level <= 2 ? .58f : .08f,
                       [this, level](float t) {
                         if (level <= 2) Light(level - 1 + Smooth(t));
                       },
                       [alert, level] { alert(level); }});
    } else if (auto* roar = std::get_if<ex::BossRoarCutsceneEvent>(&event)) {
      const Vec3 centre = At(roar->boss_node_id);
      cues_.push_back({.6f,
                       [this, centre](float t) {
                         Pose(home_.lerp(centre, .72f * Smooth(t)),
                              home_distance_ * (1.f - .41f * Smooth(t)));
                       },
                       {}});
      float extent = 1.f;
      for (const auto& n : config_->nodes)
        extent = std::max(extent, centre.distance(World(n.Anchor())) + 6.f);
      cues_.push_back({1.15f,
                       [this, extent](float t) {
                         wave_->setScale(1 + extent * t);
                         wave_->setVisible(t < 1);
                       },
                       [this] { Animate(boss_, config_->boss_visual, "BuffPower", false); }});
      cues_.push_back({.52f,
                       [this, centre](float t) {
                         Pose(centre.lerp(home_, .28f + .72f * Smooth(t)),
                              home_distance_ * (.59f + .41f * Smooth(t)));
                       },
                       [this] { Animate(boss_, config_->boss_visual, "Idle", true); }});
    } else if (auto* intercept = std::get_if<ex::BossChaseInterceptEvent>(&event)) {
      const auto& path = intercept->boss_path_nodes;
      if (path.empty()) continue;
      Travel(boss_, config_->boss_visual, path, true);
      const Vec3 target = At(path.back());
      const Vec3 origin = path.size() > 1 ? home_.lerp(target, .42f) : home_;
      const float start_zoom = path.size() > 1 ? .78f : 1.f;
      cues_.push_back({.48f,
                       [this, target, origin, start_zoom](float t) {
                         Pose(origin.lerp(target, Smooth(t)),
                              home_distance_ * (start_zoom + (.22f - start_zoom) * Smooth(t)));
                       },
                       [this] { Animate(boss_, config_->boss_visual, "MeleeAttack", false); }});
    }
  }
}
void DioramaMapScene3D::update(float dt) {
  if (!arrived_ || !isVisible()) return;
  float time = std::max(0.f, dt) * speed_;
  while (!cues_.empty()) {
    auto& cue = cues_.front();
    if (beginning_ && cue.begin) cue.begin();
    beginning_ = false;
    const float used = std::min(time, cue.duration - elapsed_);
    elapsed_ += used;
    time -= used;
    cue.sample(std::min(1.f, elapsed_ / cue.duration));
    if (elapsed_ < cue.duration) return;
    cues_.pop_front();
    elapsed_ = 0;
    beginning_ = true;
  }
  auto callback = std::exchange(arrived_, {});
  callback();
}
}  // namespace arena::presentation3d
