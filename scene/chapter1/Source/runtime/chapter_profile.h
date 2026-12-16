#pragma once
#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <istream>
#include <vector>
#include <stdexcept>
#include <string>

#include "core/exploration/exploration.h"

namespace market {
enum class ChapterKind { kRiverTown = 1, kGlacierCanyon = 2, kForgeDepths = 3 };

struct ChapterProfile {
  ChapterKind kind;
  const wchar_t* folder;
  const char* title;
  const char* table_theme;
  const char* backdrop;
  float near_plane, far_plane, yaw, focus_distance, depth_range;
  bool legacy_town = false;
  bool Town() const { return kind == ChapterKind::kRiverTown; }
  bool Chunked() const { return !legacy_town; }
  bool Forge() const { return kind == ChapterKind::kForgeDepths; }
  std::shared_ptr<const exploration::ChapterMapConfig> Map() const {
    switch (kind) {
      case ChapterKind::kRiverTown:
        return legacy_town ? exploration::TownChapterMap() : exploration::TownV5ChapterMap();
      case ChapterKind::kGlacierCanyon:
        return exploration::SecondChapterMap();
      case ChapterKind::kForgeDepths:
        return exploration::ThirdChapterMap();
    }
    throw std::invalid_argument("Unknown chapter");
  }
  exploration::TravelMode Mode(bool combat) const {
    return Chunked() && !combat ? exploration::TravelMode::kScenicRoam
                                : exploration::TravelMode::kCampaign;
  }
};

inline constexpr ChapterProfile Profile(ChapterKind kind) {
  switch (kind) {
    case ChapterKind::kRiverTown:
      return {kind,
              L"第一章河谷镇合模验收版",
              "河谷镇 · 第一章探索试玩",
              "river_town",
              "town_360.png",
              2.5f,
              240.f,
              0.f,
              34.f,
              120.f};
    case ChapterKind::kGlacierCanyon:
      return {kind,
              L"第二章雪岭冰关合模验收版",
              "大冰峡 · 第二章探索",
              "alpine_winter",
              "ch2_peaks_backdrop.png",
              2.5f,
              240.f,
              0.f,
              34.f,
              120.f};
    case ChapterKind::kForgeDepths:
      return {kind,
              L"第三章矮人熔炉地窟合模验收版",
              "矮人熔炉地窟 · 第三章探索",
              "molten_forge",
              "cavern_360.png",
              2.5f,
              240.f,
              0.f,
              34.f,
              120.f};
  }
  throw std::invalid_argument("Expected --chapter 1, 2 or 3");
}

inline constexpr ChapterProfile LegacyTownProfile() {
  return {ChapterKind::kRiverTown, L"第一章河谷镇合模验收版", "河谷镇 · 第一章探索试玩",
          "river_town", "sky.png", .75f, 159.f, 0.f, 25.f, 70.f, true};
}

inline ChapterKind ChapterFromName(std::wstring stem) {
  std::transform(stem.begin(), stem.end(), stem.begin(),
                 [](wchar_t c) { return std::towlower(c); });
  if (stem.rfind(L"townwalk", 0) == 0) return ChapterKind::kRiverTown;
  if (stem.rfind(L"glacierwalk", 0) == 0) return ChapterKind::kGlacierCanyon;
  if (stem.rfind(L"forgewalk", 0) == 0 || stem.find(L"第三章") != stem.npos)
    return ChapterKind::kForgeDepths;
  if (stem.find(L"glacier") != stem.npos || stem.find(L"第二章") != stem.npos)
    return ChapterKind::kGlacierCanyon;
  return ChapterKind::kRiverTown;
}

// Read the optional build-local UTF-8 search path list. CMake on Windows
// emits CRLF even when the paths are read through a binary stream.
inline std::vector<std::filesystem::path> PackageRoots(std::istream& in) {
  std::vector<std::filesystem::path> roots;
  for (std::string line; std::getline(in, line);) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.rfind("\xef\xbb\xbf", 0) == 0) line.erase(0, 3);
    if (!line.empty()) roots.push_back(std::filesystem::u8path(line).lexically_normal());
  }
  return roots;
}

inline ChapterKind ChapterArgument(const std::wstring& value) {
  if (value == L"1") return ChapterKind::kRiverTown;
  if (value == L"2") return ChapterKind::kGlacierCanyon;
  if (value == L"3") return ChapterKind::kForgeDepths;
  throw std::invalid_argument("Expected --chapter 1, 2 or 3");
}

inline bool IsForgeMap(const exploration::ChapterMapConfig& config) {
  return config.id == "dwarven_forge_depths";
}
}  // namespace market
