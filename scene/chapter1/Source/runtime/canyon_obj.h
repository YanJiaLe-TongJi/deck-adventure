#pragma once

#include <filesystem>
#include <fstream>
#include <string_view>

#include "wartable_obj.h"

namespace market::canyon_mesh {
namespace fs = std::filesystem;
enum class Alpha { Opaque, Cutout, Mist };

struct Material {
  std::string texture;
  std::string name;
  wartable::Position color{1, 1, 1};
  wartable::Position emission{};
  float opacity = 1;
  Alpha alpha = Alpha::Opaque;
};
// Forge emissions are often neutral Ke values. Geometry identity comes
// exclusively from exported texture/material semantics, never RGB or Ke.
enum class ForgeSurface {
  Rock,
  Metal,
  LavaSurface,
  Furnace,
  FlameCard,
  PortalAzure,
  PortalAmber,
  PortalViolet,
  Lantern,
  Water,
  Wood,
  Cutout
};
inline bool ForgeToken(std::string_view token, std::string_view tag) {
  if (token.substr(0, 4) == "ch3_") token.remove_prefix(4);
  return token.substr(0, tag.size()) == tag &&
         (token.size() == tag.size() || token[tag.size()] == '.' || token[tag.size()] == '_');
}
inline ForgeSurface ForgeSemantic(const Material& m) {
  using F = ForgeSurface;
  // Some exporters reuse a swatch for several materials (in particular
  // flame cards). Keep the explicit material tag even with a generic map_Kd.
  const auto is = [&](std::string_view value) {
    return ForgeToken(m.texture, value) || ForgeToken(m.name, value);
  };
  if (is("flame_card") || is("fire_strip") || is("FireStrip")) return F::FlameCard;
  if (is("azurite_inlay") || is("portal_azure")) return F::PortalAzure;
  if (is("amber_inlay") || is("portal_amber")) return F::PortalAmber;
  if (is("fluorite_inlay") || is("portal_violet")) return F::PortalViolet;
  if (is("mine_lantern") || is("lamp_mica") || is("lantern")) return F::Lantern;
  if (is("kiln_throat") || is("furnace")) return F::Furnace;
  if (is("molten_lava") || is("lava") || is("magma") || is("thin_tap") ||
      is("slag_crust") || is("molten_slag"))
    return F::LavaSurface;  // Includes lava_chute. Spent slag remains solid.
  if (is("quench_water")) return F::Water;
  if (is("rail_tie") || is("wood")) return F::Wood;
  if (is("metal") || is("forged_panel") || is("chequer_tread") || is("iron_terraces") ||
      is("oxide_bronze") || is("aged_copper") || is("engraved_brass") || is("polished_edge") ||
      is("old_verdigris") || is("heel_grate") || is("sooted_iron") || is("seal_engraving"))
    return F::Metal;
  return m.alpha == Alpha::Cutout ? F::Cutout : F::Rock;
}
struct Batch {
  Material material;
  std::vector<wartable::Triangle> tris;
};

inline std::unordered_map<std::string, Material> ReadMtl(std::istream& input) {
  std::unordered_map<std::string, Material> materials;
  Material* current = nullptr;
  for (std::string line, op, value; std::getline(input, line);) {
    std::istringstream row(line);
    row.imbue(std::locale::classic());
    row >> op;
    if (op == "newmtl" && row >> value) {
      current = &materials[value];
      current->name = value;
    }
    if (!current) continue;
    if (op == "Kd") row >> current->color.x >> current->color.y >> current->color.z;
    if (op == "Ke") row >> current->emission.x >> current->emission.y >> current->emission.z;
    if (op == "d") row >> current->opacity;
    if (op == "map_d") current->alpha = Alpha::Cutout;
    if (op == "map_Kd" && row >> value) {
      // The exporter places all PNGs in the sibling textures folder.
      const auto file = fs::u8path(value).filename();
      if (file.extension() == ".png") current->texture = file.u8string();
    }
  }
  for (auto& [_, material] : materials) {
    if (material.texture == "mist_ribbon.png" || material.texture == "ch2_abyss_mist_card.png")
      material.alpha = Alpha::Mist;
    else if (material.texture.compare(0, 9, "pine_card") == 0)
      material.alpha = Alpha::Cutout;
  }
  return materials;
}

inline std::vector<Batch> Read(const fs::path& path) {
  std::ifstream obj(path, std::ios::binary);
  if (!obj) return {};
  auto mtl_path = path;
  mtl_path.replace_extension(".mtl");
  std::ifstream mtl(mtl_path, std::ios::binary);
  const auto materials = ReadMtl(mtl);
  std::vector<unsigned> slots;
  std::vector<std::string> names;
  auto tris = wartable::ReadObj(obj, &slots, &names);
  if (tris.empty()) return {};
  std::vector<Batch> batches(names.size());
  for (size_t i = 0; i < names.size(); ++i) {
    const auto found = materials.find(names[i]);
    if (found != materials.end()) batches[i].material = found->second;
  }
  for (size_t i = 0; i < tris.size(); ++i) batches[slots[i]].tris.push_back(tris[i]);
  return batches;
}
}  // namespace market::canyon_mesh
