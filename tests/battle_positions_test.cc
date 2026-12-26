#include <cmath>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

#include "scene/chapter1/Source/runtime/battle_positions.h"

namespace {
using namespace market;
struct Pixel {
  float x, y, half_width;
};

// Independent projection in the 960 x 540 playfield used by hand and intent UI.
Pixel Project(const BattlePlacement& stage, exploration::Vec3 point, float height, float push) {
  constexpr float radians = 3.14159265f / 180.f;
  const float yaw = stage.yaw * radians, pitch = stage.pitch * radians;
  const float dx = point.x - stage.target.x, dy = point.y - stage.target.y + height,
              dz = point.z - stage.target.z;
  const float z = dx * std::sin(yaw) + dz * std::cos(yaw);
  const float depth = stage.distance + push - dy * std::sin(pitch) - z * std::cos(pitch);
  if (!(depth > 2.5f)) throw std::runtime_error("Invalid camera depth");
  const float f = 270.f / std::tan(12.f * radians) / depth;
  return {480 + f * (dx * std::cos(yaw) - dz * std::sin(yaw)),
          270 + f * (dy * std::cos(pitch) - z * std::sin(pitch)), .925f * f * stage.scale};
}

void CheckSite(ChapterKind chapter, const exploration::MapNode& node, int count) {
  auto require = [&](bool ok, const char* why) {
    if (!ok) throw std::runtime_error(node.key + "/" + std::to_string(count) + ": " + why);
  };
  const auto* stage = BattlePosition(chapter, node.key, count);
  require(stage && stage->scale > 0 && stage->distance < 33.5f, "missing or invalid battle view");
  for (float push : {0.f, .375f * stage->scale, .75f * stage->scale}) {
    float edge = 0, hero = 0;
    for (int i = 0; i <= count; ++i) {
      auto foot = Project(*stage, stage->feet[i], 0, push);
      auto head = Project(*stage, stage->feet[i], 2.05f * stage->scale, push);
      require(foot.y >= (i ? 170.f : 185.f), "hand or player meter too close");
      require(head.y < 405 && foot.x > 86 && foot.x < 874, "no room for intent");
      require(foot.x - foot.half_width > edge, "overlapping or reversed actor slots");
      if (!i) hero = foot.x;
      if (i == 1) require(foot.x - hero > 120, "no room for an attack");
      edge = foot.x + foot.half_width;
    }
  }
}
}  // namespace

int main() {
  using namespace market;
  size_t visited = 0;
  for (auto kind : {ChapterKind::kRiverTown, ChapterKind::kGlacierCanyon, ChapterKind::kForgeDepths}) {
    const auto map = Profile(kind).Map();
    for (const auto& node : map->nodes) {
      for (int count = 1; count <= 3; ++count) CheckSite(kind, node, count);
      ++visited;
    }
    if (BattlePosition(kind, "unknown", 2) || BattlePosition(kind, map->nodes[0].key, 0) ||
        BattlePosition(kind, map->nodes[0].key, 4))
      throw std::runtime_error("Unexpected fallback indexing");
  }
  if (visited != std::size(kBattleSites)) throw std::runtime_error("Duplicate or stale battle site");
  std::cout << "PASS " << visited << " nodes, " << 3 * visited << " formations\n";
}
