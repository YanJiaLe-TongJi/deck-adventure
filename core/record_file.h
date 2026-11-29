#pragma once
#include <filesystem>
#include <fstream>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace deck {
// Keep an existing accepted recording intact if a new write fails.
inline bool SaveRecording(const std::filesystem::path& path, const std::string& data) {
#ifdef _WIN32
  const auto pid = GetCurrentProcessId();
#else
  const auto pid = getpid();
#endif
  std::filesystem::path staging = path;
  staging += "." + std::to_string(pid) + ".tmp";
  std::ofstream out(staging, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out << data;
  out.close();
  std::error_code error;
  if (out) {
#ifdef _WIN32
    if (MoveFileExW(staging.c_str(), path.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
      return true;
#else
    std::filesystem::rename(staging, path, error);
    if (!error) return true;
#endif
  }
  std::filesystem::remove(staging, error);
  return false;
}

}  // namespace deck
