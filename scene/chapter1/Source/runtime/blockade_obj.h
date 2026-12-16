#pragma once
#include <array>
#include <charconv>
#include <cmath>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace market {
struct BlockadeCorner {
  std::array<float, 3> position{}, normal{};
  std::array<float, 2> uv{};
  bool has_uv = false, has_normal = false;
};
using BlockadeTriangle = std::array<BlockadeCorner, 3>;

inline bool ObjIndex(std::string_view field, size_t count, size_t& index) {
  int value = 0;
  if (field.empty()) return false;
  const auto end = field.data() + field.size();
  const auto result = std::from_chars(field.data(), end, value);
  if (result.ec != std::errc{} || result.ptr != end || value == 0) return false;
  if (value > 0) {
    index = static_cast<size_t>(value - 1);
    return index < count;
  }
  const auto back = static_cast<size_t>(-static_cast<long long>(value));
  if (back > count) return false;
  index = count - back;
  return true;
}

// OBJ parts may be mixed within the same file. Preserve absent UVs/normals
// rather than sampling a corner of the atlas for an untextured face.
inline std::vector<BlockadeTriangle> ParseBlockadeObj(std::istream& input) {
  std::vector<std::array<float, 3>> positions, normals;
  std::vector<std::array<float, 2>> texcoords;
  std::vector<BlockadeTriangle> triangles;
  bool first_line = true;
  for (std::string line; std::getline(input, line);) {
    if (first_line && line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
    first_line = false;
    if (const auto comment = line.find('#'); comment != line.npos) line.resize(comment);
    std::istringstream fields(line);
    std::string op;
    fields >> op;
    auto read = [&](auto& values) {
      for (auto& v : values)
        if (!(fields >> v) || !std::isfinite(v)) return false;
      return true;
    };
    if (op == "v" || op == "vn") {
      std::array<float, 3> v{};
      if (!read(v)) return {};
      (op == "v" ? positions : normals).push_back(v);
    } else if (op == "vt") {
      std::array<float, 2> uv{};
      if (!read(uv)) return {};
      texcoords.push_back(uv);
    } else if (op == "f") {
      std::vector<BlockadeCorner> face;
      for (std::string token; fields >> token;) {
        const std::string_view s(token);
        const size_t first = s.find('/');
        const size_t second = first == s.npos ? s.npos : s.find('/', first+1);
        size_t i;
        if (!ObjIndex(s.substr(0, first), positions.size(), i)) return {};
        BlockadeCorner p;
        p.position = positions[i];
        if (first != s.npos) {
          const auto uv = s.substr(first+1, second == s.npos ? s.npos : second-first-1);
          if (!uv.empty()) {
            if (!ObjIndex(uv, texcoords.size(), i)) return {};
            p.uv = texcoords[i];
            p.has_uv = true;
          } else if (second == s.npos) {
            return {};
          }
          if (second != s.npos) {
            if (!ObjIndex(s.substr(second+1), normals.size(), i)) return {};
            p.normal = normals[i];
            p.has_normal = true;
          }
        }
        face.push_back(p);
      }
      if (face.size() < 3 || triangles.size() + face.size() - 2 > 65535 / 3) return {};
      for (size_t i = 1; i+1 < face.size(); ++i)
        triangles.push_back({face[0], face[i], face[i+1]});
    }
  }
  return triangles;
}
}  // namespace market
