#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "canyon_obj.h"
#include "chunk_streamer.h"
#include "portal_palette.h"

namespace market::forge {
// Both triangles of a rectangular card have the same bounding centre,
// as do the two intersecting cards in a brazier. Quantize before hashing
// to avoid an accidental frame seam from OBJ coordinate rounding.
inline float FlamePhase(const wartable::Triangle& t) {
  const auto center = [](float a, float b, float c) {
    const auto mm = std::minmax({a, b, c});
    return int(std::round(4.f * (mm.first + mm.second)));
  };
  const int x = center(t[0].p.x, t[1].p.x, t[2].p.x);
  const int z = center(t[0].p.z, t[1].p.z, t[2].p.z);
  return float((unsigned(x) * 15731u + unsigned(z) * 789221u) % 600u) * .01f;
}

// lights.json locates a flame at 48% of its height. When a card is missing,
// project that light onto the highest coal surface directly underneath it.
// The bottom of the painted flame sits slightly inside the basket.
struct FireSocket {
  wartable::Position light;
  bool hearth = false, legacy = false;
  float gap = 0;

  void SampleBed(const wartable::Triangle& tri) {
    if (legacy) return;
    const auto a = tri[0].p, b = tri[1].p, c = tri[2].p;
    const float x = light.x - a.x, z = light.z - a.z;
    const float det = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
    if (std::abs(det) < 1e-6f) return;
    const float u = (x * (c.z - a.z) - z * (c.x - a.x)) / det;
    const float v = (z * (b.x - a.x) - x * (b.z - a.z)) / det;
    if (std::min({u, v, 1 - u - v}) < -.001f) return;
    const float d = light.y - (a.y + u * (b.y - a.y) + v * (c.y - a.y));
    if (d > .18f && d < 1.4f && (!gap || d < gap)) gap = d;
  }
  float Height() const {
    if (legacy) return .88f;
    return gap > 0 ? gap / .40f : (hearth ? 1.36f : 1.8f);
  }
  float Width() const { return legacy ? .61f : Height() * (hearth ? .58f : .72f); }
  wartable::Position Base() const {
    return {light.x, legacy ? light.y : light.y - .48f * Height(), light.z};
  }
};

struct Altar {
  int node;
  exploration::Vec3 center, color;
  float radius;
  bool live;
};

// Disaster cuts last for the chapter. Check the whole graph once, including
// remote altars. GetLegalMoves() is local and also goes empty during combat.
inline std::vector<Altar> Altars(const exploration::ExplorationEngine& rules,
                                 const streaming::ChunkManifest& manifest) {
  const auto& map = rules.config();
  std::vector<bool> open(map.nodes.size());
  for (size_t i = 0; i < map.edges.size(); ++i) {
    const auto& e = map.edges[i];
    if (!e.IsTeleport() || rules.blocked()[i]) continue;
    open[e.from] = true;
    if (!e.directed) open[e.to] = true;
  }
  std::vector<Altar> pads;
  for (int node = 0; node < int(map.nodes.size()); ++node) {
    const auto it = manifest.portal_pads.find(node);
    if (it == manifest.portal_pads.end()) continue;
    const auto& pad = it->second;
    pads.push_back({node, pad.center, NetworkColor(pad.group).rgb, pad.radius, open[node]});
  }
  return pads;
}

// Compatibility for the first export. Reuse only the two flat clinker-bed
// tops, never the shared spent_slag cliff material or the collision mesh.
// A replacement pool takes precedence even if its PNG has not arrived yet.
inline size_t LegacyBeds(std::vector<std::vector<canyon_mesh::Batch>>& chunks) {
  using namespace canyon_mesh;
  std::array<float, 2> coverage{};
  for (const auto& chunk : chunks)
    for (const auto& batch : chunk) {
      if (ForgeSemantic(batch.material) != ForgeSurface::LavaSurface) continue;
      for (const auto& tri : batch.tris) {
        const auto a = tri[0].p, b = tri[1].p, c = tri[2].p;
        const float x = (a.x + b.x + c.x) / 3, z = (a.z + b.z + c.z) / 3;
        if (std::abs(x) > 21 || z < -28 || z > 46) continue;
        coverage[z > 17] +=
            .5f * std::abs(wartable::Cross(wartable::Sub(b, a), wartable::Sub(c, a)).y);
      }
    }
  size_t faces = 0;
  for (auto& chunk : chunks) {
    Batch molten;
    molten.material.name = "molten_lava_legacy";
    molten.material.texture = "molten_lava.png";
    for (auto& batch : chunk) {
      if (!ForgeToken(batch.material.texture, "spent_slag")) continue;
      auto& tris = batch.tris;
      const auto bed = [&](const wartable::Triangle& t) {
        const bool south = t[0].p.z > 17;
        if (coverage[south] > 32.f) return false;
        for (const auto& v : t)
          if (std::abs(v.p.y - (south ? -1.45f : -7.05f)) > .002f || std::abs(v.p.x) > 14 ||
              std::abs(v.p.z - (south ? 31.7f : -7.4f)) > 12)
            return false;
        auto lava = t;
        for (auto& v : lava) v.uv = {v.p.x / 9.f, v.p.z / 9.f};
        molten.tris.push_back(lava);
        return true;
      };
      tris.erase(std::remove_if(tris.begin(), tris.end(), bed), tris.end());
    }
    faces += molten.tris.size();
    if (!molten.tris.empty()) chunk.push_back(std::move(molten));
  }
  return faces;
}

// Periodic, warped cellular ridges. Built once only for a missing lava PNG.
// The shader uses the same two flowing samples for this and the painted tile.
inline constexpr int kTileSize = 256;
inline std::vector<unsigned char> CrustTile() {
  constexpr int cells = 8;
  const auto hash = [](unsigned k) {
    k = (k ^ (k >> 16)) * 0x7feb352du;
    k = (k ^ (k >> 15)) * 0x846ca68bu;
    return float((k ^ (k >> 16)) & 65535) / 65535.f;
  };
  std::vector<unsigned char> pixels;
  pixels.reserve(kTileSize * kTileSize * 4);
  for (int y = 0; y < kTileSize; ++y) {
    for (int x = 0; x < kTileSize; ++x) {
      const float u = float(x) / kTileSize, v = float(y) / kTileSize;
      const float a = u * 2 * wartable::kPi, b = v * 2 * wartable::kPi;
      const float p = u * cells + .26f * std::sin(3 * b + a) + .047f * std::cos(13 * b - 6 * a);
      const float q = v * cells + .21f * std::cos(4 * a - b) + .052f * std::sin(12 * a + 7 * b);
      float first = 10, second = 10;
      for (int j = int(std::floor(q)) - 1; j <= int(std::floor(q)) + 1; ++j)
        for (int i = int(std::floor(p)) - 1; i <= int(std::floor(p)) + 1; ++i) {
          const unsigned id = (i & 7) + (j & 7) * cells;
          const float dx = p - i - .15f - .7f * hash(2 * id + 1);
          const float dy = q - j - .15f - .7f * hash(2 * id + 2);
          const float d = dx * dx + dy * dy;
          second = std::min(second, std::max(d, first));
          first = std::min(first, d);
        }
      const float noise = hash(y * kTileSize + x);
      const float ridge = std::sqrt(second) - std::sqrt(first);
      const float heat = std::exp(-ridge * (6.4f + 2.f * std::sin(5 * a + 3 * b) + 2.f * noise));
      pixels.push_back(uint8_t(32 + 18 * noise + 205 * heat));
      pixels.push_back(uint8_t(16 + 12 * noise + 182 * heat * heat));
      pixels.push_back(uint8_t(19 + 7 * noise + 16 * heat));
      pixels.push_back(255);
    }
  }
  return pixels;
}
}  // namespace market::forge
