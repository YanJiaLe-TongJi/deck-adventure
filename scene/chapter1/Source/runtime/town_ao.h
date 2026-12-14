#pragma once

#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/mesh_batch.h"

namespace market {
// All extents are edges in east/north metres. Older blocks stored the first
// row at the south edge of the original market square.
struct TownAO {
  float west = -19, south = -16, width = 38, height = 38;
  bool north_first = false, packed_height = false;
  bool Covers(float x, float y) const {
    return x >= west && y >= south && x <= west + width && y <= south + height;
  }
  bool SameExtent(const TownAO& b) const {
    return std::abs(west - b.west) < .0001f && std::abs(south - b.south) < .0001f &&
           std::abs(width - b.width) < .0001f && std::abs(height - b.height) < .0001f;
  }
  // Collision and lighting can be published in separate bakes. In a matching
  // raster the current walk surface owns the foot height. Preserve the actual
  // baked visibility, invalid codes, and non-walkable receivers under eaves.
  size_t AlignWalkable(uint8_t* image, size_t bytes, int stride, int columns, int rows,
                       const std::vector<float>& ground, const std::vector<uint8_t>& walk) const {
    if (!packed_height || !image || (stride != 3 && stride != 4) || columns < 1 || rows < 1 ||
        ground.size() != walk.size() || ground.size() / columns != size_t(rows) ||
        ground.size() % columns || bytes / stride != ground.size() || bytes % stride)
      return 0;
    size_t corrected = 0;
    for (int y = 0; y < rows; ++y) {
      auto* pixel = image + size_t(north_first ? rows - 1 - y : y) * columns * stride;
      for (int x = 0; x < columns; ++x, pixel += stride) {
        const size_t i = size_t(y) * columns + x;
        if (!walk[i] || (!pixel[1] && !pixel[2])) continue;
        const double code = (double(ground[i]) + 16.) * (65535. / 64.);
        if (!(code >= .5 && code <= 65535.)) continue;
        const int q = int(code + .5);
        if ((pixel[1] * 256 + pixel[2]) == q) continue;
        pixel[1] = uint8_t(q >> 8);
        pixel[2] = uint8_t(q);
        ++corrected;
      }
    }
    return corrected;
  }

  template <class Json>
  bool Parse(const Json& light) {
    if (!light.IsObject() || !light.HasMember("floor_ao_bounds")) return false;
    const auto& b = light["floor_ao_bounds"];
    if (!deck::MeshBatch::Vector(b, 4) || b.Size() != 4 || !(b[2].GetFloat() > 0) ||
        !(b[3].GetFloat() > 0))
      return false;
    bool flip = false;
    if (light.HasMember("floor_ao_rows")) {
      const auto& row = light["floor_ao_rows"];
      if (!row.IsString()) return false;
      const std::string_view order(row.GetString(), row.GetStringLength());
      if (order != "south_to_north" && order != "north_to_south") return false;
      flip = order == "north_to_south";
    }
    bool packed = false;
    if (light.HasMember("floor_ao_channels")) {
      const auto& channels = light["floor_ao_channels"];
      if (!channels.IsObject()) return false;
      if (channels.HasMember("gb")) {
        const auto& format = channels["gb"];
        if (!format.IsString()) return false;
        packed = std::string_view(format.GetString(), format.GetStringLength()) ==
                 "receiver metres = uint16_be * 64/65535 - 16";
      }
    }
    *this = {b[0].GetFloat(), b[1].GetFloat(), b[2].GetFloat(), b[3].GetFloat(), flip, packed};
    return true;
  }
};

struct ReceiverStamp {
  std::uint32_t stage, mesh, heights, walk, png;
  template <class Json>
  bool Matches(const Json& doc) const {
    const auto is = [&](const char* key, std::uint32_t value) {
      return doc.HasMember(key) && doc[key].IsUint() && doc[key].GetUint() == value;
    };
    return doc.IsObject() && is("stage_crc32", stage) && is("mesh_crc32", mesh) &&
           is("samples_crc32", heights) && is("walk_crc32", walk) && is("png_crc32", png);
  }
};
}  // namespace market
