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
  return Store();
}
bool ChapterSave::Record(act::Input a, const act::Run& r) {
  log_ += std::to_string(int(a.type)) + " " + std::to_string(a.index) + " " +
          std::to_string(a.target) + " " + std::to_string(act::Fingerprint(r)) + "\n";
  ++count_;
  return Store() && Credit(r);
}
bool ChapterSave::Store() {
  if (path_.empty()) return false;
  std::error_code ec;
  std::filesystem::create_directories(path_.parent_path(), ec);
  if (ec) return false;
  return deck::SaveRecording(path_, log_ + "SAVE " + std::to_string(count_) + "\n");
}
}  // namespace arena
