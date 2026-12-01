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
  bool Record(act::Input, const act::Run&);

 private:
  bool Store();
  bool Credit(const act::Run&) const;
  std::filesystem::path path_;
  std::string log_;
  int count_ = 0;
};
}  // namespace arena
