#pragma once

#include <charconv>
#include <string_view>
#include <sstream>
#include <unordered_map>

#include "wartable_layout.h"

namespace market::wartable {
struct Corner {
  Position p, n;
  Point uv;
};
using Triangle = std::array<Corner, 3>;
inline Position Sub(Position a, Position b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Position Cross(Position a, Position b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Dot(Position a, Position b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Position Normal(Position p) {
  const float length = std::sqrt(Dot(p, p));
  return length > 1e-8f ? Position{p.x / length, p.y / length, p.z / length} : Position{0, 1, 0};
}
inline int ResolveIndex(std::string_view s, size_t count) {
  if (s.empty()) return -1;
  int value = 0;
  const auto result = std::from_chars(s.data(), s.data() + s.size(), value);
  if (result.ec != std::errc() || result.ptr != s.data() + s.size() || !value) return -1;
  const auto i = value < 0 ? static_cast<long long>(count) + value : value - 1;
  return i >= 0 && i < static_cast<long long>(count) ? static_cast<int>(i) : -1;
}

inline std::vector<Triangle> ReadObj(std::istream& file,
                                     std::vector<unsigned>* material_indices = nullptr,
                                     std::vector<std::string>* material_names = nullptr) {
  struct Ref {
    int p, uv = -1, n = -1;
  };
  struct Face {
    std::array<Ref, 3> corners;
    int group;
    unsigned material;
    Position normal;
  };
  std::vector<Position> pos, normals;
  std::vector<Point> uv;
  std::vector<Face> faces;
  std::unordered_map<std::string, int> groups;
  std::unordered_map<std::string, unsigned> materials;
  unsigned material = 0;
  if (material_names) material_names->assign(1, "");
  int smoothing = 1;  // Smooth missing normals unless the author explicitly set s off.
  // Chapter exports contain millions of numeric tokens. Reuse face storage
  // and parse the line in place without constructing a locale per vertex.
  std::vector<Ref> corners;
  for (std::string line; std::getline(file, line);) {
    std::string_view row(line);
    row=row.substr(0,row.find('#'));
    const auto word=[&]() -> std::string_view {
      constexpr std::string_view spaces=" \t\r\n\v\f";
      const size_t begin=row.find_first_not_of(spaces);
      if (begin==row.npos) return {};
      row.remove_prefix(begin);
      const auto value=row.substr(0,row.find_first_of(spaces));
      row.remove_prefix(value.size());
      return value;
    };
    const auto number=[&](float& result) {
      auto s=word();
      if (!s.empty() && s.front()=='+') s.remove_prefix(1);
      if (s.empty()) return false;
      const auto end=s.data()+s.size();
      const auto parsed=std::from_chars(s.data(),end,result);
      return parsed.ec==std::errc() && parsed.ptr==end && std::isfinite(result);
    };
    const auto op=word();
    if (op=="v" || op=="vn") {
      Position p;
      if (!number(p.x) || !number(p.y) || !number(p.z)) return {};
      (op=="v" ? pos : normals).push_back(p);
    } else if (op=="vt") {
      Point p;
      if (!number(p.x) || !number(p.y)) return {};
      uv.push_back({p.x,1-p.y});
    } else if (op=="usemtl" && material_names) {
      const std::string name(word());
      if (!name.empty()) {
        const auto [it,added]=materials.try_emplace(name,unsigned(material_names->size()));
        if (added) material_names->push_back(name);
        material=it->second;
      }
    } else if (op=="s") {
      const std::string group(word());
      smoothing=group=="off" || group=="0" ? 0 :
          groups.try_emplace(group,static_cast<int>(groups.size())+2).first->second;
    } else if (op=="f") {
      corners.clear();
      for (auto token=word(); !token.empty(); token=word()) {
        const auto first = token.find('/');
        const auto second = first == token.npos ? token.npos : token.find('/', first + 1);
        Ref r{ResolveIndex(token.substr(0, first), pos.size())};
        if (r.p < 0) return {};
        if (first != token.npos) {
          const auto value =
              token.substr(first + 1, second == token.npos ? token.npos : second - first - 1);
          r.uv = ResolveIndex(value, uv.size());
          if (!value.empty() && r.uv < 0) return {};
        }
        if (second != token.npos) {
          r.n = ResolveIndex(token.substr(second + 1), normals.size());
          if (r.n < 0) return {};
        }
        corners.push_back(r);
      }
      if (corners.size() < 3 || faces.size() + corners.size() > 1000000) return {};
      const auto triangle = [&](Ref a, Ref b, Ref c) {
        const Position normal = Cross(Sub(pos[b.p], pos[a.p]), Sub(pos[c.p], pos[a.p]));
        if (Dot(normal, normal) > 1e-18f) faces.push_back({{a, b, c}, smoothing, material, normal});
      };
      if (corners.size() == 3) {
        triangle(corners[0], corners[1], corners[2]);
        continue;
      }
      // Ear clip in the polygon's own plane so concave n-gons don't grow
      // phantom material across notches. Ignore zero-area ears/duplicates.
      Position sum{};
      for (size_t j = 0; j < corners.size(); ++j) {
        const auto c = Cross(pos[corners[j].p], pos[corners[(j + 1) % corners.size()].p]);
        sum.x += c.x;
        sum.y += c.y;
        sum.z += c.z;
      }
      const auto axis = Normal(sum);
      const auto side = [&](Ref a, Ref b, Ref c) {
        return Dot(Cross(Sub(pos[b.p], pos[a.p]), Sub(pos[c.p], pos[a.p])), axis);
      };
      while (corners.size() > 3) {
        bool clipped = false;
        for (size_t j = 0; j < corners.size(); ++j) {
          const auto a = corners[(j + corners.size() - 1) % corners.size()], b = corners[j],
                     c = corners[(j + 1) % corners.size()];
          const float area = side(a, b, c);
          if (area < -1e-9f) continue;
          if (area > 1e-9f) {
            bool inside = false;
            for (const auto d : corners) {
              if (d.p == a.p || d.p == b.p || d.p == c.p) continue;
              if (side(a, b, d) >= 0 && side(b, c, d) >= 0 && side(c, a, d) >= 0) {
                inside = true;
                break;
              }
            }
            if (inside) continue;
            triangle(a, b, c);
          }
          corners.erase(corners.begin() + j);
          clipped = true;
          break;
        }
        if (!clipped) break;
      }
      if (corners.size() == 3) triangle(corners[0], corners[1], corners[2]);
    }
  }
  const auto key = [](const Face& f, Ref r) {
    return (static_cast<uint64_t>(f.group) << 32) | static_cast<uint32_t>(r.p);
  };
  std::unordered_map<uint64_t, Position> sums;
  for (const auto& f : faces)
    if (f.group)
      for (const auto& r : f.corners) {
        if (r.n >= 0) continue;
        auto& v = sums[key(f, r)];
        v.x += f.normal.x;
        v.y += f.normal.y;
        v.z += f.normal.z;
      }
  std::vector<Triangle> mesh;
  mesh.reserve(faces.size());
  if (material_indices) {
    material_indices->clear();
    material_indices->reserve(faces.size());
  }
  for (const auto& f : faces) {
    Triangle t;
    for (int j = 0; j < 3; ++j) {
      const auto r = f.corners[j];
      t[j] = {pos[r.p],
              Normal(r.n >= 0  ? normals[r.n]
                     : f.group ? sums.at(key(f, r))
                               : f.normal),
              r.uv >= 0 ? uv[r.uv] : Point{0, 0}};
    }
    mesh.push_back(t);
    if (material_indices) material_indices->push_back(f.material);
  }
  return mesh;
}
}  // namespace market::wartable
