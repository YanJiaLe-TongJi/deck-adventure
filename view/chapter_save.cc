#include "view/chapter_save.h"

#include <windows.h>

#include <fstream>
#include <sstream>

#include "core/record_file.h"

namespace arena {
std::filesystem::path ChapterSave::Directory() {
  wchar_t local[32768];
  auto n = GetEnvironmentVariableW(L"LOCALAPPDATA", local, 32768);
  return n && n < 32768 ? std::filesystem::path(local) / L"DeckAdventure" : std::filesystem::path{};
}
ChapterSave::ChapterSave(int slot) {
  auto dir = Directory();
  if (!dir.empty())
    path_ = dir /
            (slot == 1 ? "campaign-v2.save" : "campaign-v2-slot" + std::to_string(slot) + ".save");
}
bool ChapterSave::Load(act::Run& r) {
  if (path_.empty()) return false;
  std::ifstream file(path_, std::ios::binary);
  if (!file) return false;
  std::ostringstream contents;
  contents << file.rdbuf();
  auto raw = contents.str();
  std::istringstream input(raw);
  std::string error;
  if (!act::Restore(input, r, error)) return false;
  auto end = raw.rfind("\nSAVE ");
  if (end == std::string::npos) return false;
  std::istringstream tail(raw.substr(end + 6));
  tail >> count_;
  log_ = raw.substr(0, end + 1);
  Credit(r);
  return true;
}
int ChapterSave::Unlocked() const {
  if (path_.empty()) return 0;
  int level = 0;
  std::ifstream file(path_.wstring() + L".ascension");
  return file >> level ? std::clamp(level, 0, act::kMaxAscension) : 0;
}
bool ChapterSave::Credit(const act::Run& r) const {
  if (r.screen != act::Screen::Won || path_.empty()) return true;
  int earned = std::min(act::kMaxAscension, r.player.ascension + 1);
  return earned <= Unlocked() ||
         deck::SaveRecording(path_.wstring() + L".ascension", std::to_string(earned));
}
bool ChapterSave::Begin(const act::Run& r) {
  log_ = act::RunHeader(r);
  count_ = 0;
  std::error_code ec;
  if (path_.empty()) return false;
  std::filesystem::remove(CheckpointPath(), ec);
  if (ec) return false;
  return Store();
}
bool ChapterSave::Record(act::Input a, const act::Run& r) {
  log_ += std::to_string(int(a.type)) + " " + std::to_string(a.index) + " " +
          std::to_string(a.target) + " " + std::to_string(act::Fingerprint(r)) + "\n";
  ++count_;
  return Store() && Credit(r);
}
std::filesystem::path ChapterSave::CheckpointPath() const {
  return path_.wstring() + L".checkpoint";
}
bool ChapterSave::HasCheckpoint() const {
  std::error_code ec;
  return !path_.empty() && std::filesystem::is_regular_file(CheckpointPath(), ec);
}
bool ChapterSave::SaveCheckpoint() const {
  auto copy = *this;
  if (path_.empty()) return false;
  copy.path_ = CheckpointPath();
  return copy.Store();
}
bool ChapterSave::LoadCheckpoint(act::Run& run) {
  if (!HasCheckpoint()) return false;
  auto copy = *this;
  copy.path_ = CheckpointPath();
  act::Run restored;
  if (!copy.Load(restored) || restored.screen != act::Screen::Fight) return false;
  copy.path_ = path_;
  if (!copy.Store()) return false;
  *this = std::move(copy);
  run = std::move(restored);
  return true;
}
bool ChapterSave::Abandon() {
  if (path_.empty()) return false;
  std::error_code ec;
  std::filesystem::remove(CheckpointPath(), ec);
  if (ec) return false;
  std::filesystem::remove(path_, ec);
  if (ec) return false;
  log_.clear();
  count_ = 0;
  return true;
}
bool ChapterSave::Store() const {
  if (path_.empty()) return false;
  std::error_code ec;
  std::filesystem::create_directories(path_.parent_path(), ec);
  if (ec) return false;
  return deck::SaveRecording(path_, log_ + "SAVE " + std::to_string(count_) + "\n");
}
}  // namespace arena
