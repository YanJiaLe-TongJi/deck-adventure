#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "chapter_profile.h"

#include "core/exploration/exploration.h"
#include "third_party/rapidjson/document.h"

namespace market::streaming {
using exploration::ChapterMapConfig;
using exploration::NodeId;
using exploration::Vec3;

struct ChunkAsset {
  std::string mesh;  // Relative to Assets/chunks, no traversal or absolute paths.
  std::uint64_t triangles = 0;
};
struct ChunkSpec {
  std::string id, name;
  ChunkAsset asset;
  std::vector<NodeId> nodes;
  Vec3 aabb_min, aabb_max;
  std::vector<std::string> adjacent_chunks;
};
struct PortalPad {
  Vec3 center;
  float radius = 0;
  std::string group;
};
struct ChunkManifest {
  std::vector<ChunkSpec> chunks;
  ChunkAsset backdrop_cards;
  std::unordered_map<NodeId, PortalPad> portal_pads;
};

inline std::vector<size_t> IndexNodes(const ChunkManifest& manifest, const ChapterMapConfig& map) {
  constexpr auto missing = std::numeric_limits<size_t>::max();
  std::vector<size_t> owner(map.nodes.size(), missing);
  std::unordered_map<std::string, size_t> ids;
  if (manifest.chunks.empty()) throw std::invalid_argument("Empty chunk manifest");
  for (size_t i = 0; i < manifest.chunks.size(); ++i) {
    const auto& chunk = manifest.chunks[i];
    if (chunk.id.empty() || chunk.nodes.empty() || !ids.emplace(chunk.id, i).second)
      throw std::invalid_argument("Duplicate or empty chunk");
    for (const auto node : chunk.nodes) {
      if (node < 0 || static_cast<size_t>(node) >= owner.size() || owner[node] != missing)
        throw std::invalid_argument("Invalid or duplicate chunk node");
      owner[node] = i;
    }
  }
  if (std::find(owner.begin(), owner.end(), missing) != owner.end())
    throw std::invalid_argument("Chunk manifest does not cover the map");
  return owner;
}

inline void DeriveChunkAdjacency(ChunkManifest& manifest, const ChapterMapConfig& map) {
  const auto owner = IndexNodes(manifest, map);
  for (auto& c : manifest.chunks) c.adjacent_chunks.clear();
  const auto link = [&](NodeId from, NodeId to) {
    const auto a = owner.at(from), b = owner.at(to);
    if (a != b) manifest.chunks[a].adjacent_chunks.push_back(manifest.chunks[b].id);
  };
  for (const auto& e : map.edges) {
    link(e.from, e.to);
    if (!e.directed) link(e.to, e.from);
  }
  for (auto& c : manifest.chunks) {
    auto& n = c.adjacent_chunks;
    std::sort(n.begin(), n.end());
    n.erase(std::unique(n.begin(), n.end()), n.end());
  }
}

inline ChunkManifest CanyonFallback(const ChapterMapConfig& map) {
  struct Preset { const char* id; const char* name; std::initializer_list<const char*> keys; };
  const Preset presets[] = {
      {"chunk_01_valley", "Valley", {"start", "ice_floes", "boulder_bank", "frozen_falls",
                                     "ice_bridge", "chain_gate", "crevasse_flats"}},
      {"chunk_02_lowercliff", "Lower Cliff", {"cliff_stairs", "lower_trestle", "wind_tower",
                                                "cliff_rope_bridge"}},
      {"chunk_03_midchasm", "Mid Chasm", {"rock_gallery", "shipwreck_cave", "gorge_pass",
                                            "canyon_bridge"}},
      {"chunk_04_icedamwall", "Ice Dam Wall", {"upper_trestle", "cliff_camp", "ice_dam",
                                                 "fortress_wall"}},
      {"chunk_05_summit", "Trifort Summit", {"east_iron_gate", "chasm_viaduct", "west_shrine",
                                                      "demon_keep", "summit_arcade", "summit_cavern"}},
  };
  ChunkManifest manifest;
  manifest.backdrop_cards.mesh = "backdrop_cards.obj";
  for (const auto& preset : presets) {
    ChunkSpec c;
    c.id = preset.id;
    c.name = preset.name;
    c.asset.mesh = c.id + ".obj";
    for (const auto* key : preset.keys) {
      const auto node = std::find_if(map.nodes.begin(), map.nodes.end(),
                                     [&](const auto& n) { return n.key == key; });
      if (node == map.nodes.end()) throw std::invalid_argument("Missing canyon preset node");
      const auto p = node->Anchor();
      const float radius = node->kind == exploration::NodeKind::kBoss ? 7.2f : 5.4f;
      if (c.nodes.empty()) c.aabb_min = c.aabb_max = p;
      c.nodes.push_back(static_cast<NodeId>(node - map.nodes.begin()));
      c.aabb_min = {std::min(c.aabb_min.x, p.x - radius), -3.5f,
                    std::min(c.aabb_min.z, p.z - radius)};
      c.aabb_max = {std::max(c.aabb_max.x, p.x + radius), std::max(c.aabb_max.y, p.y + 4.f),
                    std::max(c.aabb_max.z, p.z + radius)};
    }
    manifest.chunks.push_back(std::move(c));
  }
  DeriveChunkAdjacency(manifest, map);
  return manifest;
}

namespace detail {
inline const rapidjson::Value& Field(const rapidjson::Value& obj, const char* key) {
  if (!obj.IsObject() || !obj.HasMember(key)) throw std::invalid_argument(key);
  return obj[key];
}
inline std::string Text(const rapidjson::Value& value) {
  if (!value.IsString() || !value.GetStringLength()) throw std::invalid_argument("Expected text");
  std::string text(value.GetString(), value.GetStringLength());
  if (text.find('\0') != text.npos) throw std::invalid_argument("NUL in manifest text");
  return text;
}
inline std::string Id(const rapidjson::Value& value) {
  return value.IsUint() && value.GetUint() ? std::to_string(value.GetUint()) : Text(value);
}
inline Vec3 Point(const rapidjson::Value& value) {
  if (value.IsObject()) return Point(Field(value, "cocos_m"));
  if (!value.IsArray() || value.Size() != 3) throw std::invalid_argument("Expected XYZ array");
  const auto number = [](const rapidjson::Value& v) {
    if (!v.IsNumber() || std::abs(v.GetDouble()) > std::numeric_limits<float>::max())
      throw std::invalid_argument("Invalid XYZ coordinate");
    return v.GetFloat();
  };
  return {number(value[0]), number(value[1]), number(value[2])};
}
inline ChunkAsset Asset(const rapidjson::Value& value) {
  auto mesh = Text(Field(value, "mesh"));
  std::replace(mesh.begin(), mesh.end(), '\\', '/');
  for (std::string_view prefix : {"Assets/chunks/", "chunks/"})
    if (mesh.compare(0, prefix.size(), prefix) == 0) { mesh.erase(0, prefix.size()); break; }
  const auto path = std::filesystem::u8path(mesh);
  if (mesh.empty() || mesh.front() == '/' || path.has_root_path() || mesh.find(':') != mesh.npos ||
      path.extension() != ".obj" ||
      std::any_of(path.begin(), path.end(), [](const auto& p) { return p == "." || p == ".."; }))
    throw std::invalid_argument("Invalid chunk mesh path");
  const auto& triangles = Field(value, "triangles");
  if (!triangles.IsUint() || triangles.GetUint() > 1000000)
    throw std::invalid_argument("Invalid chunk triangle count");
  return {std::move(mesh), triangles.GetUint()};
}
}  // namespace detail

inline ChunkManifest ParseChunkManifest(std::string_view json, const ChapterMapConfig& map) {
  rapidjson::Document doc;
  if (json.empty() || json.find('\0') != json.npos ||
      doc.Parse<rapidjson::kParseValidateEncodingFlag>(json.data(), json.size()).HasParseError())
    throw std::invalid_argument("Invalid chunks_manifest.json");
  const auto& array = detail::Field(doc, "chunks");
  const bool forge = IsForgeMap(map);
  const bool town = map.id == "river_town_northgate";
  if ((doc.HasMember("chapter") &&
       (!doc["chapter"].IsInt() || doc["chapter"].GetInt() != (forge ? 3 : town ? 1 : 2))) ||
      (doc.HasMember("units") && detail::Text(doc["units"]) != "metres") ||
      (doc.HasMember("mesh_axes") &&
       detail::Text(doc["mesh_axes"]).find("Cocos") == std::string::npos))
    throw std::invalid_argument("Wrong chapter, units or coordinate system in chunk manifest");
  if (!array.IsArray() || array.Size() > map.nodes.size()) throw std::invalid_argument("Invalid chunks");
  std::unordered_map<std::string, NodeId> keys;
  for (size_t i = 0; i < map.nodes.size(); ++i) keys.emplace(map.nodes[i].key, static_cast<NodeId>(i));
  ChunkManifest result;
  std::unordered_set<std::string> meshes;
  for (const auto& entry : array.GetArray()) {
    ChunkSpec c;
    c.id = detail::Id(detail::Field(entry, "id"));
    c.name = detail::Text(detail::Field(entry, "name"));
    c.asset = detail::Asset(entry);
    if (!meshes.insert(c.asset.mesh).second) throw std::invalid_argument("Duplicate chunk mesh");
    c.aabb_min = detail::Point(detail::Field(entry, "aabb_min"));
    c.aabb_max = detail::Point(detail::Field(entry, "aabb_max"));
    if (c.aabb_min.x > c.aabb_max.x || c.aabb_min.y > c.aabb_max.y || c.aabb_min.z > c.aabb_max.z)
      throw std::invalid_argument("Inverted chunk AABB");
    const auto& nodes = detail::Field(entry, "nodes");
    const auto& adjacent = detail::Field(entry, "adjacent_chunks");
    if (!nodes.IsArray() || !adjacent.IsArray()) throw std::invalid_argument("Expected chunk arrays");
    for (const auto& row : nodes.GetArray()) {
      const auto& node = row.IsObject() ? detail::Field(row, "key") : row;
      // Stable graph keys are canonical. Numeric IDs are the one-based art node numbers.
      if (node.IsInt() && node.GetInt() > 0) c.nodes.push_back(node.GetInt() - 1);
      else {
        const auto found = keys.find(detail::Text(node));
        if (found == keys.end()) throw std::invalid_argument("Unknown chunk node key");
        if (row.IsObject() && row.HasMember("number") &&
            (!row["number"].IsInt() || row["number"].GetInt() != found->second + 1))
          throw std::invalid_argument("Chunk node number and key disagree");
        if (row.IsObject() && row.HasMember("cocos_m")) {
          const auto position = detail::Point(row["cocos_m"]);
          const auto anchor = map.nodes[found->second].Anchor();
          if (std::abs(position.x - anchor.x) > .025f ||
              std::abs(position.y - anchor.y) > .025f ||
              std::abs(position.z - anchor.z) > .025f)
            throw std::invalid_argument("Canyon chunk anchor disagrees with gameplay map");
        }
        c.nodes.push_back(found->second);
      }
    }
    for (const auto& id : adjacent.GetArray()) c.adjacent_chunks.push_back(detail::Id(id));
    result.chunks.push_back(std::move(c));
  }
  result.backdrop_cards = detail::Asset(detail::Field(doc, "backdrop_cards"));
  if (forge) {
    const auto& pads = detail::Field(doc, "portal_pads");
    if (!pads.IsArray()) throw std::invalid_argument("Missing portal pad array");
    for (const auto& pad : pads.GetArray()) {
      const auto& number = detail::Field(pad, "number");
      const auto& radius = detail::Field(pad, "radius_m");
      const auto center = detail::Point(detail::Field(pad, "cocos_m"));
      const auto group = detail::Text(detail::Field(pad, "network"));
      const auto key = detail::Text(detail::Field(pad, "key"));
      const auto it = keys.find(key);
      if (it == keys.end() || !number.IsInt() || number.GetInt() != it->second + 1 ||
          !radius.IsNumber() || !(radius.GetFloat() >= .4f && radius.GetFloat() <= 6.f) ||
          map.nodes[it->second].portal_group != group ||
          !result.portal_pads.emplace(it->second, PortalPad{center, radius.GetFloat(), group})
               .second)
        throw std::invalid_argument("Invalid or duplicate forge pad: " + key);
    }
    for (const auto& e : map.edges)
      if (e.IsTeleport() && (e.portal_group.empty() || !result.portal_pads.count(e.from) ||
                             !result.portal_pads.count(e.to) ||
                             result.portal_pads.at(e.from).group != e.portal_group ||
                             result.portal_pads.at(e.to).group != e.portal_group))
        throw std::invalid_argument("Teleport does not join matching authored pads");
  }
  // Exporter adjacency is descriptive; the game graph is authoritative (especially one-way edges).
  DeriveChunkAdjacency(result, map);
  return result;
}

struct ManifestLoad {
  ChunkManifest manifest;
  bool external = false;
  std::string diagnostic;
};
inline ManifestLoad LoadCanyonManifest(const std::filesystem::path& path, const ChapterMapConfig& map) {
  std::ifstream in(path, std::ios::binary);
  if (in) {
    try {
      constexpr size_t limit = 256 * 1024;
      std::string json(limit + 1, '\0');
      in.read(json.data(), static_cast<std::streamsize>(json.size()));
      if (in.bad() || static_cast<size_t>(in.gcount()) > limit)
        throw std::invalid_argument("Unreadable or oversized manifest");
      json.resize(static_cast<size_t>(in.gcount()));
      auto manifest = ParseChunkManifest(json, map);
      if (manifest.chunks.size() != 5) throw std::invalid_argument("Expected five canyon chunks");
      return {std::move(manifest), true, {}};
    } catch (const std::invalid_argument& e) {
      if (IsForgeMap(map) || map.id == "river_town_northgate") throw;
      return {CanyonFallback(map), false, e.what()};
    }
  }
  if (IsForgeMap(map) || map.id == "river_town_northgate")
    throw std::invalid_argument("Missing chapter manifest: " + path.u8string());
  return {CanyonFallback(map), false, "manifest missing or unreadable"};
}

enum class ChunkState { kUnloaded, kLoadedVisible };

// Render-only supplement. The graph's resident states and counters never
// include these already-uploaded meshes.
class ChunkViewCoverage {
 public:
  static constexpr float kNodeReach = 54.f, kBoundsPadding = 26.f, kViewReach = 48.f;
  ChunkViewCoverage(const ChunkManifest& manifest, const ChapterMapConfig& map) {
    for (const auto& chunk : manifest.chunks) {
      Bounds b;
      b.min = b.max = map.nodes.at(chunk.nodes.front()).Anchor();
      for (const auto id : chunk.nodes) {
        const auto p = map.nodes.at(id).Anchor();
        b.nodes.push_back(p);
        b.min.x = std::min(b.min.x, p.x); b.min.z = std::min(b.min.z, p.z);
        b.max.x = std::max(b.max.x, p.x); b.max.z = std::max(b.max.z, p.z);
      }
      bounds_.push_back(std::move(b));
    }
  }

  bool Contains(size_t chunk, Vec3 hero, Vec3 target) const {
    const auto& b = bounds_[chunk];
    const auto horizontal2 = [](Vec3 a, Vec3 p) {
      const float dx = a.x - p.x, dz = a.z - p.z;
      return dx * dx + dz * dz;
    };
    // A conservative XZ view envelope independent of Q/E orbit and camera lag.
    const Vec3 closest{std::clamp(target.x, b.min.x - kBoundsPadding, b.max.x + kBoundsPadding), 0,
                       std::clamp(target.z, b.min.z - kBoundsPadding, b.max.z + kBoundsPadding)};
    return horizontal2(target, closest) <= kViewReach * kViewReach ||
           std::any_of(b.nodes.begin(), b.nodes.end(), [&](Vec3 p) {
             return horizontal2(hero, p) <= kNodeReach * kNodeReach ||
                    horizontal2(target, p) <= kNodeReach * kNodeReach;
           });
  }

 private:
  struct Bounds { Vec3 min, max; std::vector<Vec3> nodes; };
  std::vector<Bounds> bounds_;
};

class ChunkStreamer {
 public:
  ChunkStreamer(ChunkManifest manifest, const ChapterMapConfig& map)
      : manifest_(std::move(manifest)), owner_(IndexNodes(manifest_, map)), local_(owner_.size()),
        states_(manifest_.chunks.size(), ChunkState::kUnloaded) {
    for (size_t i = 0; i < owner_.size(); ++i) local_[i].push_back(owner_[i]);
    for (const auto& e : map.edges) {
      local_.at(e.from).push_back(owner_.at(e.to));
      if (!e.directed) local_.at(e.to).push_back(owner_.at(e.from));
    }
    for (auto& slots : local_) {
      std::sort(slots.begin(), slots.end());
      slots.erase(std::unique(slots.begin(), slots.end()), slots.end());
    }
  }

  // No IO, allocation or scene construction on a move/landing. The renderer may
  // keep hidden GPU buffers warm; kUnloaded means no scene traversal or draw.
  void UpdateForLocation(NodeId current, std::optional<NodeId> target = std::nullopt) {
    const auto& neighborhood = local_.at(current);
    const auto next = target ? owner_.at(*target) : states_.size();
    std::fill(states_.begin(), states_.end(), ChunkState::kUnloaded);
    for (const auto i : neighborhood) states_[i] = ChunkState::kLoadedVisible;
    if (target) states_[next] = ChunkState::kLoadedVisible;
  }

  const ChunkManifest& Manifest() const { return manifest_; }
  size_t ChunkFor(NodeId node) const { return owner_.at(node); }
  ChunkState State(size_t chunk) const { return states_.at(chunk); }
  void SetChunkTriangleCount(size_t chunk, std::uint64_t count) {
    manifest_.chunks.at(chunk).asset.triangles = count;
  }
  void SetBackdropTriangleCount(std::uint64_t count) { manifest_.backdrop_cards.triangles = count; }
  size_t ActiveChunkCount() const {
    return std::count(states_.begin(), states_.end(), ChunkState::kLoadedVisible);
  }
  std::uint64_t ActiveTriangleCount() const { return BackdropTriangleCount() + GeometryTriangles(true); }
  std::uint64_t TotalTriangleCount() const { return BackdropTriangleCount() + GeometryTriangles(false); }
  std::uint64_t BackdropTriangleCount() const { return manifest_.backdrop_cards.triangles; }
  std::vector<std::string> LoadedChunkIds() const {
    std::vector<std::string> ids;
    for (size_t i = 0; i < states_.size(); ++i)
      if (states_[i] == ChunkState::kLoadedVisible) ids.push_back(manifest_.chunks[i].id);
    return ids;
  }

 private:
  std::uint64_t GeometryTriangles(bool active_only) const {
    std::uint64_t count = 0;
    for (size_t i = 0; i < states_.size(); ++i)
      if (!active_only || states_[i] == ChunkState::kLoadedVisible)
        count += manifest_.chunks[i].asset.triangles;
    return count;
  }

  ChunkManifest manifest_;
  std::vector<size_t> owner_;
  std::vector<std::vector<size_t>> local_;
  std::vector<ChunkState> states_;
};
}  // namespace market::streaming
