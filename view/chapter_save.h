#pragma once
#include <filesystem>
#include <string>

#include "chapter/advisor.h"

namespace arena {
class ChapterSave {
 public:
  explicit ChapterSave(int slot = 1);
  static std::filesystem::path Directory();
  bool Load(act::Run&);
  int Unlocked() const;
  bool Begin(const act::Run&);
  bool Store() const;
  bool SaveCheckpoint() const;
  bool HasCheckpoint() const;
  bool LoadCheckpoint(act::Run&);
  bool Abandon();
  bool Record(act::Input, const act::Run&);

 private:
  std::filesystem::path CheckpointPath() const;
  bool Credit(const act::Run&) const;
  std::filesystem::path path_;
  std::string log_;
  int count_ = 0;
};
}  // namespace arena
