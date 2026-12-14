#pragma once
#include <filesystem>
#include <memory>
#include <string>

#include "chapter/advisor.h"

namespace arena {
class ChapterSave {
 public:
  enum class LoadResult { kMissing, kCorruptOrIncompatible, kOk };
  static std::filesystem::path Directory();
  explicit ChapterSave(int slot = 1, std::filesystem::path directory = Directory());
  LoadResult Load(act::Run&);
  bool NeedsConfirmation() const;
  int Unlocked() const;
  bool Begin(const act::Run&, bool confirmed = false);
  bool Store() const;
  bool SaveCheckpoint() const;
  bool HasCheckpoint() const;
  bool LoadCheckpoint(act::Run&);
  bool Abandon();
  bool Record(act::Input, const act::Run&);

 private:
  std::filesystem::path CheckpointPath() const;
  bool Credit(const act::Run&) const;
  bool Write(bool replace) const;
  std::filesystem::path path_;
  // The last independently replayed prefix. Keep it across transient IO
  // errors so a later autosave can include the entire unsaved tail.
  std::shared_ptr<const act::Run> verified_;
  std::string log_;
  std::uint64_t count_ = 0;
};
}  // namespace arena
