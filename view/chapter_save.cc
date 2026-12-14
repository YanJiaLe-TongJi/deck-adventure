#include "view/chapter_save.h"

#include <cstdlib>
#include <fstream>
#include <mutex>
#include <sstream>

#include "core/record_file.h"

namespace arena {
namespace {
// Serialize opening a new game and retiring its previous checkpoint in this process.
std::mutex save_mutex;
bool Occupied(const std::filesystem::path& path) {
  std::error_code ec;
  const auto status = std::filesystem::symlink_status(path, ec);
  return status.type() != std::filesystem::file_type::not_found;
}
bool ReadFileBytes(const std::filesystem::path& path, std::string& bytes) {
  std::ifstream file(path, std::ios::binary);
  if (!file) return false;
  std::ostringstream contents;
  contents << file.rdbuf();
  bytes = contents.str();
  return contents && !file.bad() && !bytes.empty();
}
}  // namespace
std::filesystem::path ChapterSave::Directory() {
#ifdef _WIN32
  wchar_t local[32768];
  auto n = GetEnvironmentVariableW(L"LOCALAPPDATA", local, 32768);
  return n && n < 32768 ? std::filesystem::path(local) / L"DeckAdventure" : std::filesystem::path{};
#else
  const auto* home = std::getenv("HOME");
  return home ? std::filesystem::path(home) / ".deck-adventure" : std::filesystem::path{};
#endif
}
ChapterSave::ChapterSave(int slot, std::filesystem::path dir) {
  if (!dir.empty())
    path_ = dir /
            (slot == 1 ? "campaign-v2.save" : "campaign-v2-slot" + std::to_string(slot) + ".save");
}
bool ChapterSave::NeedsConfirmation() const {
  return path_.empty() || Occupied(path_) || Occupied(CheckpointPath());
}
ChapterSave::LoadResult ChapterSave::Load(act::Run& r) {
  verified_.reset();
  log_.clear();
  count_ = 0;
  if (path_.empty()) return LoadResult::kCorruptOrIncompatible;
  if (!Occupied(path_))
    return Occupied(CheckpointPath()) ? LoadResult::kCorruptOrIncompatible : LoadResult::kMissing;
  std::string raw, error;
  if (!ReadFileBytes(path_, raw)) return LoadResult::kCorruptOrIncompatible;
  const auto end = raw.rfind("\nSAVE ");
  if (end == std::string::npos) return LoadResult::kCorruptOrIncompatible;
  std::istringstream input(raw);
  act::Run candidate;
  if (!act::Restore(input, candidate, error)) return LoadResult::kCorruptOrIncompatible;
  std::istringstream tail(raw.substr(end + 6));
  if (!(tail >> count_)) return LoadResult::kCorruptOrIncompatible;
  log_ = raw.substr(0, end + 1);
  verified_ = std::make_shared<act::Run>(candidate);
  r = std::move(candidate);
  return LoadResult::kOk;
}
int ChapterSave::Unlocked() const {
  if (path_.empty()) return 0;
  int level = 0;
  std::ifstream file(std::filesystem::path(path_) += ".ascension");
  return file >> level ? std::clamp(level, 0, act::kMaxAscension) : 0;
}
bool ChapterSave::Credit(const act::Run& r) const {
  if (r.screen != act::Screen::Won || path_.empty()) return true;
  int earned = std::min(act::kMaxAscension, r.player.ascension + 1);
  return earned <= Unlocked() ||
         deck::SaveRecording(std::filesystem::path(path_) += ".ascension", std::to_string(earned));
}
bool ChapterSave::Begin(const act::Run& r, bool confirmed) {
  std::lock_guard<std::mutex> lock(save_mutex);
  if (path_.empty() || (!confirmed && NeedsConfirmation())) return false;
  auto candidate = *this;
  candidate.verified_.reset();
  candidate.log_ = act::RunHeader(r);
  candidate.count_ = 0;
  auto opening = std::make_shared<act::Run>(r);
  if (!candidate.Write(confirmed)) return false;
  candidate.verified_ = std::move(opening);
  *this = std::move(candidate);
  // Only a validated, committed opening may retire the previous manual backup.
  std::error_code ec;
  std::filesystem::remove(CheckpointPath(), ec);
  return true;
}
bool ChapterSave::Record(act::Input a, const act::Run& r) {
  std::lock_guard<std::mutex> lock(save_mutex);
  if (!verified_ || log_.empty()) return false;
  auto next = std::make_shared<act::Run>(*verified_);
  if (!act::Execute(*next, a)) return false;
  const auto key = act::Fingerprint(*next);
  if (key != act::Fingerprint(r)) return false;
  log_ += std::to_string(int(a.type)) + " " + std::to_string(a.index) + " " +
          std::to_string(a.target) + " " + std::to_string(key) + "\n";
  verified_ = std::move(next);
  ++count_;
  return Write(true) && Credit(r);
}
std::filesystem::path ChapterSave::CheckpointPath() const {
  return std::filesystem::path(path_) += ".checkpoint";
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
  if (!verified_ || !HasCheckpoint()) return false;
  auto copy = *this;
  copy.path_ = CheckpointPath();
  act::Run restored;
  if (copy.Load(restored) != LoadResult::kOk || restored.screen != act::Screen::Fight ||
      copy.log_.substr(0, copy.log_.find('\n')) != log_.substr(0, log_.find('\n')))
    return false;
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
  verified_.reset();
  log_.clear();
  count_ = 0;
  return true;
}
bool ChapterSave::Store() const {
  std::lock_guard<std::mutex> lock(save_mutex);
  return Write(true);
}
bool ChapterSave::Write(bool replace) const {
  if (path_.empty() || log_.empty()) return false;
  std::error_code ec;
  std::filesystem::create_directories(path_.parent_path(), ec);
  if (ec) return false;
  const auto encoded = log_ + "SAVE " + std::to_string(count_) + "\n";
  return deck::SaveVerifiedRecording(
      path_, encoded,
      [&](const std::filesystem::path& temp) {
        std::string raw, error;
        if (!ReadFileBytes(temp, raw) || raw != encoded) return false;
        // Begin validates the complete opening. Loaded logs have already passed
        // Restore, and Record has replayed every appended action on that verified
        // state. Exact readback therefore validates the entire candidate without
        // re-simulating the whole campaign at every turn.
        if (verified_) return true;
        act::Run checked;
        std::istringstream input(raw);
        return act::Restore(input, checked, error);
      },
      replace);
}
}  // namespace arena
