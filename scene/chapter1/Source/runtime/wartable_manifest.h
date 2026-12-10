#pragma once

#include <optional>
#include <unordered_map>

#include "wartable_layout.h"

namespace market::wartable {
inline constexpr std::string_view kGlacierChapter = "glacier_canyon_citadel";
inline bool IsGlacier(std::string_view chapter_id) { return chapter_id == kGlacierChapter; }

struct LandmarkOverride {
  std::optional<Position> position;
  std::optional<float> radius, yaw;
  std::string model, texture;
};
using LandmarkOverrides = std::unordered_map<std::string, LandmarkOverride>;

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
