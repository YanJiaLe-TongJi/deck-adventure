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
  bool Begin(const act::Run&);
  bool Record(act::Input, const act::Run&);

 private:
  bool Store();
  std::filesystem::path path_;
  std::string log_;
  int count_ = 0;
};
}  // namespace arena
