#include "view/hd2d/terrain_stage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace arena::hd2d {
using cocos2d::BlendFunc;
using cocos2d::Color4F;
using cocos2d::FadeTo;
using cocos2d::Mat4;
using cocos2d::Mesh;
using cocos2d::ParticleSystem;
using cocos2d::ParticleSystemQuad;
using cocos2d::Renderer;
using cocos2d::RepeatForever;
using cocos2d::Sequence;
using cocos2d::Sprite3D;
using cocos2d::Texture2D;
using cocos2d::Vec2;
using cocos2d::Vec3;
namespace {
class Terrace final : public Sprite3D {
 public:
  bool SurfaceMesh(const std::vector<float>& vertices, const std::vector<float>& normals,
                   const std::vector<float>& uvs, const Mesh::IndexArray& indices,
                   Texture2D* texture) {
    auto* mesh = Mesh::create(vertices, normals, uvs, indices);
    if (!mesh) return false;
    addMesh(mesh);
    genMaterial(true);
    mesh->setTexture(texture);
    setLightMask(static_cast<unsigned>(kStageLight));
    setCameraMask(kWorldMask);
    return true;
  }

  bool Build(const TerrainPatch& p, Texture2D* texture, float tile) {
    const float x0 = p.xz.getMinX(), x1 = p.xz.getMaxX();
    const float z0 = p.xz.getMinY(), z1 = p.xz.getMaxY();
    const float near_y = p.near_y, far_y = p.far_y, base = p.bottom_y;
    std::vector<float> vertices, normals, uvs;
    Mesh::IndexArray indices;
    auto face = [&](std::array<Vec3, 4> points, std::array<Vec2, 4> texcoords) {
      Vec3 normal;
      Vec3::cross(points[1] - points[0], points[2] - points[0], &normal);
      normal.normalize();
      const auto first = static_cast<unsigned short>(vertices.size() / 3);
      for (size_t i = 0; i < 4; ++i) {
        const auto& v = points[i];
        vertices.insert(vertices.end(), {v.x, v.y, v.z});
        normals.insert(normals.end(), {normal.x, normal.y, normal.z});
        uvs.insert(uvs.end(), {texcoords[i].x / tile, texcoords[i].y / tile});
      }
      for (int i : {0, 1, 2, 0, 2, 3}) indices.push_back(static_cast<unsigned short>(first + i));
    };
    const Vec3 a(x0, near_y, z1), b(x1, near_y, z1), c(x1, far_y, z0), d(x0, far_y, z0);
    const float along = std::hypot(z1 - z0, near_y - far_y);
    face({a, b, c, d}, {Vec2(x0, z0 + along), {x1, z0 + along}, {x1, z0}, {x0, z0}});
    auto wall = [&](Vec3 left, Vec3 right) {
      const float span = std::hypot(right.x - left.x, right.z - left.z);
      face({Vec3(left.x, base, left.z), {right.x, base, right.z}, right, left},
           {Vec2(0, 0), {span, 0}, {span, right.y - base}, {0, left.y - base}});
    };
    wall(a, b);
    wall(b, c);
    wall(c, d);
    wall(d, a);
    return SurfaceMesh(vertices, normals, uvs, indices, texture);
  }
};

class WorldParticles final : public ParticleSystemQuad {
 public:
  static WorldParticles* Create() {
    auto* node = new WorldParticles();
    if (!node->initWithTotalParticles(48)) {
      node->release();
      return nullptr;
    }
    node->autorelease();
    node->_quadCommand.setTransparent(true);
    return node;
  }
  void draw(Renderer* renderer, const Mat4& transform, uint32_t flags) override {
    ParticleSystemQuad::draw(renderer, transform, flags | FLAGS_RENDER_AS_3D);
  }
};
}  // namespace

Vec3 TerrainPatch::Surface(float x, float z) const {
  const float t = std::clamp((z - xz.getMinY()) / xz.size.height, 0.f, 1.f);
  return {x, far_y + (near_y - far_y) * t, z};
}

Vec3 TerrainPatch::Normal() const {
  return Vec3(0, xz.size.height, far_y - near_y).getNormalized();
}

Sprite3D* MakeTerrain(const TerrainPatch& patch, Texture2D* tile, float units_per_tile) {
  if (!tile || units_per_tile <= 0 || patch.xz.size.width <= 0 || patch.xz.size.height <= 0 ||
      std::min(patch.near_y, patch.far_y) < patch.bottom_y)
    return nullptr;
  SetPixelSampler(tile, true);
  auto* stage = new Terrace();
  if (!stage->init() || !stage->Build(patch, tile, units_per_tile)) {
    stage->release();
    return nullptr;
  }
  stage->autorelease();
  return stage;
}

Sprite3D* MakeRoad(const std::vector<Vec3>& centerline, Texture2D* tile, float width,
                   float units_per_tile) {
  if (!tile || width <= 0 || units_per_tile <= 0) return nullptr;
  std::vector<Vec3> points, sides;
  for (Vec3 p : centerline) {
    if (!points.empty()) {
      const auto delta = p - points.back();
      const Vec3 side(-delta.z, 0, delta.x);
      if (side.lengthSquared() < .000001f) continue;
      sides.push_back(side.getNormalized());
    }
    points.push_back(p);
  }
  if (points.size() < 2 || points.size() > 32768) return nullptr;
  std::vector<float> vertices, normals, uvs;
  Mesh::IndexArray indices;
  float distance = 0;
  for (size_t i = 0; i < points.size(); ++i) {
    const auto& next = sides[std::min(i, sides.size() - 1)];
    const auto& prev = sides[i == 0 ? 0 : i - 1];
    Vec3 miter = (prev + next).getNormalized();
    if (miter.lengthSquared() < .001f) miter = next;
    const Vec3 half = miter * (.5f * width / std::max(.4f, miter.dot(next)));
    if (i > 0) distance += points[i].distance(points[i - 1]);
    const Vec3 tangent = points[std::min(i + 1, points.size() - 1)] - points[i == 0 ? 0 : i - 1];
    Vec3 normal;
    Vec3::cross(miter, tangent, &normal);
    normal = normal.y > .0001f ? normal.getNormalized() : Vec3::UNIT_Y;
    for (const auto& p : {points[i] - half, points[i] + half}) {
      vertices.insert(vertices.end(), {p.x, p.y + .025f, p.z});
      normals.insert(normals.end(), {normal.x, normal.y, normal.z});
    }
    uvs.insert(uvs.end(),
               {0, distance / units_per_tile, width / units_per_tile, distance / units_per_tile});
    if (i > 0) {
      const size_t base = (i - 1) * 2;
      for (int j : {0, 1, 2, 2, 1, 3}) indices.push_back(static_cast<unsigned short>(base + j));
    }
  }
  auto* road = new Terrace();
  SetPixelSampler(tile, true);
  if (!road->init() || !road->SurfaceMesh(vertices, normals, uvs, indices, tile)) {
    road->release();
    return nullptr;
  }
  road->autorelease();
  return road;
}

WorldSprite* MakeBrazierGlow(Texture2D* radial, Vec3 position, float diameter, bool light_ground) {
  auto* glow = WorldSprite::Create(radial, false);
  if (!glow) return nullptr;
  glow->setColor({255, 147, 55});
  glow->setOpacity(185);
  glow->setBlendFunc(BlendFunc::ADDITIVE);
  glow->setScale(diameter / radial->getContentSize().width);
  glow->setPosition3D(position);
  if (light_ground) {
    // A Sprite's local origin is at its lower-left corner. Use its centre as the lamp origin.
    const auto size = glow->getContentSize();
    auto* lamp = cocos2d::PointLight::create({size.width * .5f, size.height * .5f, 0},
                                             {255, 141, 56}, diameter * 1.65f);
    lamp->setLightFlag(kStageLight);
    lamp->setIntensity(.65f);
    glow->addChild(lamp);
  }
  glow->runAction(RepeatForever::create(
      Sequence::create(FadeTo::create(.41f, 136), FadeTo::create(.29f, 185), nullptr)));
  return glow;
}

ParticleSystemQuad* MakeParticles(Weather weather, Texture2D* texture, Vec3 position,
                                  float half_width) {
  if (!texture) return nullptr;
  auto* p = WorldParticles::Create();
  if (!p) return nullptr;
  const bool snow = weather == Weather::kSnow;
  SetPixelSampler(texture);
  p->setTexture(texture);
  p->setCameraMask(kWorldMask);
  p->setPosition3D(position);
  p->setPositionType(ParticleSystem::PositionType::GROUPED);
  p->setEmitterMode(ParticleSystem::Mode::GRAVITY);
  p->setDuration(-1);
  p->setLife(snow ? 3.2f : 1.5f);
  p->setLifeVar(.4f);
  p->setEmissionRate(snow ? 12.f : 7.f);
  p->setPosVar({half_width, .12f});
  p->setAngle(snow ? -76.f : 86.f);
  p->setAngleVar(16);
  p->setSpeed(snow ? 1.55f : 1.25f);
  p->setSpeedVar(.35f);
  p->setGravity({.06f, snow ? -.16f : .12f});
  p->setStartSize(snow ? .075f : .09f);
  p->setEndSize(.03f);
  p->setStartColor(snow ? Color4F(.81f, .89f, 1, .78f) : Color4F(1, .53f, .12f, .9f));
  p->setEndColor(snow ? Color4F(.86f, .92f, 1, 0) : Color4F(1, .19f, .03f, 0));
  p->setBlendFunc(snow ? BlendFunc::ALPHA_NON_PREMULTIPLIED : BlendFunc::ADDITIVE);
  return p;
}
}  // namespace arena::hd2d
