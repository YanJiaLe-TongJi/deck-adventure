#pragma once
#include <atomic>
#include <cstdint>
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
inline std::atomic<std::uint64_t> next_recording{0};
template <class Validate>
bool SaveVerifiedRecording(const std::filesystem::path& path, const std::string& data,
                           Validate validate, bool replace = true) {
#ifdef _WIN32
  const auto pid = GetCurrentProcessId();
#else
  const auto pid = getpid();
#endif
  std::filesystem::path staging = path;
  staging += "." + std::to_string(pid) + "." + std::to_string(next_recording.fetch_add(1)) + ".tmp";
  std::ofstream out(staging, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out << data;
  out.close();
  std::error_code error;
  if (out && validate(staging)) {
#ifdef _WIN32
    if (MoveFileExW(staging.c_str(), path.c_str(),
                    (replace ? MOVEFILE_REPLACE_EXISTING : 0) | MOVEFILE_WRITE_THROUGH))
      return true;
#else
    if (!replace) {
      std::filesystem::create_hard_link(staging, path, error);
      if (!error) {
        std::filesystem::remove(staging, error);
        return true;
      }
    } else {
      std::filesystem::rename(staging, path, error);
    }
    if (!error) return true;
#endif
  }
  std::filesystem::remove(staging, error);
  return false;
}

inline bool SaveRecording(const std::filesystem::path& path, const std::string& data) {
  return SaveVerifiedRecording(path, data, [](const auto&) { return true; });
}
}  // namespace deck
