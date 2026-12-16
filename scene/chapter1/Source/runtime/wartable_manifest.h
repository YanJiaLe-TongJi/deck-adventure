#pragma once

#include <optional>
#include <unordered_map>

#include "wartable_layout.h"

namespace market::wartable {
inline constexpr std::string_view kGlacierChapter = "glacier_canyon_citadel";
inline constexpr std::string_view kForgeChapter = "dwarven_forge_depths";
inline bool IsForge(std::string_view chapter_id) { return chapter_id == kForgeChapter; }
inline bool ForgeTheme(std::string_view name) {
  // Both names occur in v6 exports from the forge art pipeline.
  return name == "molten_forge" || name == "forge_depths";
}
inline bool IsGlacier(std::string_view chapter_id) { return chapter_id == kGlacierChapter; }

struct LandmarkOverride {
  std::optional<Position> position;
  std::optional<float> radius, yaw;
  std::string model, texture;
};
using LandmarkOverrides = std::unordered_map<std::string, LandmarkOverride>;

struct RailGuide {
  int from, to;
  bool directed;
  std::vector<Position> points;
};

// The printed rail centre lines are in the scroll's own raster, which can
// differ from the exploration map. Older tables have no printed guides.
template <class Json>
std::vector<RailGuide> ReadRailGuides(const Json& doc) {
  std::vector<RailGuide> result;
  if (!doc.IsObject() || !doc.HasMember("minecart_lines") || !doc["minecart_lines"].IsArray() ||
      !doc.HasMember("map") || !doc["map"].IsObject() || !doc["map"].HasMember("raster_size"))
    return result;
  const auto& size = doc["map"]["raster_size"];
  if (!size.IsArray() || size.Size() != 2 || !size[0].IsUint() || !size[1].IsUint() ||
      !size[0].GetUint() || !size[1].GetUint())
    return result;
  for (const auto& row : doc["minecart_lines"].GetArray()) {
    if (!row.IsObject() || !row.HasMember("from_id") || !row["from_id"].IsInt() ||
        !row.HasMember("to_id") || !row["to_id"].IsInt() || !row.HasMember("directed") ||
        !row["directed"].IsBool() || !row.HasMember("rail_points_px"))
      continue;
    const int a = row["from_id"].GetInt(), b = row["to_id"].GetInt();
    const auto& pixels = row["rail_points_px"];
    if (a < 1 || b < 1 || a == b || !pixels.IsArray() || pixels.Size() < 2 || pixels.Size() > 4096)
      continue;
    RailGuide guide{a - 1, b - 1, row["directed"].GetBool(), {}};
    for (const auto& p : pixels.GetArray()) {
      if (!p.IsArray() || p.Size() != 2 || !p[0].IsNumber() || !p[1].IsNumber()) break;
      const float x = p[0].GetFloat() / size[0].GetUint(), y = p[1].GetFloat() / size[1].GetUint();
      if (!(x >= 0 && x <= 1 && y >= 0 && y <= 1)) break;
      const Position point{(x - .5f) * kWidth, kRoute, (y - .5f) * kDepth};
      if (!guide.points.empty() && PlanarDistance(point, guide.points.back()) < 1e-5f) break;
      guide.points.push_back(point);
    }
    if (guide.points.size() == pixels.Size()) result.push_back(std::move(guide));
  }
  return result;
}

inline std::string LandmarkFile(std::string_view name, std::string_view extension) {
  constexpr std::string_view root = "Assets/wartable/";
  constexpr std::string_view folder = "landmarks/";
  if (name.substr(0, root.size()) == root) name.remove_prefix(root.size());
  if (name.substr(0, folder.size()) == folder) name.remove_prefix(folder.size());
  if (name.size() > extension.size() && name.substr(name.size() - extension.size()) == extension)
    name.remove_suffix(extension.size());
  if (name.empty() || name.size() > 80 ||
      name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") !=
          std::string_view::npos)
    return {};
  return std::string(name);
}

template <class Json>
LandmarkOverrides ReadLandmarks(const Json& nodes) {
  LandmarkOverrides overrides;
  if (!nodes.IsArray()) return overrides;
  for (const auto& row : nodes.GetArray()) {
    if (!row.IsObject() || !row.HasMember("id") || !row["id"].IsString()) continue;
    auto& entry = overrides[row["id"].GetString()];
    if (row.HasMember("table_pos")) {
      const auto& p = row["table_pos"];
      if (p.IsArray() && p.Size() == 2 && p[0].IsNumber() && p[1].IsNumber()) {
        const float x = p[0].GetFloat(), z = p[1].GetFloat();
        if (std::abs(x) < kWidth * .5f && std::abs(z) < kDepth * .5f)
          entry.position = Position{x, kGround, z};
      }
    }
    if (row.HasMember("base_radius") && row["base_radius"].IsNumber()) {
      const float r = row["base_radius"].GetFloat();
      if (r > .025f && r < .45f) entry.radius = r;
    }
    if (row.HasMember("yaw_degrees") && row["yaw_degrees"].IsNumber())
      entry.yaw = std::clamp(row["yaw_degrees"].GetFloat(), -180.f, 180.f);
    for (const auto* key : {"model", "landmark", "obj"})
      if (row.HasMember(key) && row[key].IsString() && entry.model.empty())
        entry.model = LandmarkFile(row[key].GetString(), ".obj");
    for (const auto* key : {"texture", "albedo"})
      if (row.HasMember(key) && row[key].IsString() && entry.texture.empty())
        entry.texture = LandmarkFile(row[key].GetString(), ".png");
  }
  return overrides;
}
}  // namespace market::wartable
