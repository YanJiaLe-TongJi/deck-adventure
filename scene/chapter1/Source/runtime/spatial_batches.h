#pragma once

#include <map>
#include <tuple>
#include "canyon_obj.h"
#include "chunk_streamer.h"
#include "view_frustum.h"

namespace market::streaming {
// The export groups by authoring object. A single snow/rock material can have
// triangles on four sides of the entire map. Keep the graph's ownership and
// face counts intact, but pack GPU batches by their actual spatial owner.
// An entire triangle moves together, including its original normals and UVs.
using ChunkBatches = std::vector<std::vector<canyon_mesh::Batch>>;
namespace detail {
using Tri = wartable::Triangle;
using Iter = std::vector<Tri>::iterator;
inline Vec3 CentreOf(const Tri& tri) {
  const auto a = tri[0].p, b = tri[1].p, c = tri[2].p;
  return {(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3, (a.z + b.z + c.z) / 3};
}

// Spatially order each material once. Use a draw boundary only when the
// visible work saved can amortize another GL submission. Smaller clusters
// stay in a single VBO and supply conservative bounds within that draw.
inline void Partition(Iter begin, Iter end, const canyon_mesh::Material& material,
                      std::vector<canyon_mesh::Batch>& out, bool emit = true, int depth = 0) {
  const auto n = end - begin;
  if (n == 0) return;
  if (n > 16 && depth < 24) {
    WorldBounds centres;
    for (auto it = begin; it != end; ++it) centres.Include(CentreOf(*it));
    const auto lo = centres.lo, hi = centres.hi;
    const float x = hi.x - lo.x, y = hi.y - lo.y, z = hi.z - lo.z;
    const float span = std::max({x, y, z});
    if (span > 1.f) {
      const auto axis = [&](Vec3 p) { return span == x ? p.x : span == z ? p.z : p.y; };
      const float pivot = (axis(hi) + axis(lo)) * .5f;
      auto mid =
          std::partition(begin, end, [&](const Tri& t) { return axis(CentreOf(t)) < pivot; });
      if (mid != begin && mid != end) {
        // Rough draw cost in triangle-metres. The 16-bit index limit is
        // always a hard boundary even for a densely detailed small prop.
        const bool split = emit && (n > 65535 / 3 || (span >= 8.f && n * span > 32000.f));
        Partition(begin, mid, material, out, split, depth + 1);
        Partition(mid, end, material, out, split, depth + 1);
        if (split) return;
      }
    }
  }
  if (emit) out.push_back({material, {begin, end}});
}
}  // namespace detail

inline ChunkBatches PackForView(ChunkBatches& source, const ChunkStreamer& stream,
                                const exploration::ChapterMapConfig& map) {
  using namespace canyon_mesh;
  using Key =
      std::tuple<std::string, std::string, Alpha, float, float, float, float, float, float, float>;
  std::vector<std::map<Key, size_t>> indices(source.size());
  ChunkBatches result(source.size());
  std::vector<std::pair<Vec3, size_t>> anchors;
  for (size_t n = 0; n < map.nodes.size(); ++n)
    anchors.push_back({map.nodes[n].Anchor(), stream.ChunkFor(static_cast<int>(n))});
  for (auto& chunk : source)
    for (auto& batch : chunk) {
      const auto& m = batch.material;
      size_t last = result.size(), slot = 0;
      for (const auto& tri : batch.tris) {
        const auto p = detail::CentreOf(tri);
        size_t owner = 0;
        float best = std::numeric_limits<float>::max();
        for (const auto& [a, i] : anchors) {
          const float x = p.x - a.x, y = (p.y - a.y) * .4f, z = p.z - a.z;
          const float score = x * x + y * y + z * z;
          if (score < best) {
            best = score;
            owner = i;
          }
        }
        if (last != owner) {
          const Key key{m.name,    m.texture, m.alpha,      m.opacity,    m.color.x,
                        m.color.y, m.color.z, m.emission.x, m.emission.y, m.emission.z};
          const auto [at, fresh] = indices[owner].emplace(key, result[owner].size());
          if (fresh) result[owner].push_back({m, {}});
          slot = at->second;
          last = owner;
        }
        result[owner][slot].tris.push_back(tri);
      }
      std::vector<wartable::Triangle>().swap(batch.tris);
    }
  for (auto& chunk : result) {
    std::vector<Batch> groups;
    for (auto& b : chunk) {
      if (b.tris.empty()) continue;
      if (b.material.alpha == Alpha::Mist || b.material.emission.x > .45f)
        groups.push_back(std::move(b));
      else
        detail::Partition(b.tris.begin(), b.tris.end(), b.material, groups);
    }
    chunk = std::move(groups);
  }
  return result;
}
}  // namespace market::streaming
