#pragma once
#include <filesystem>
#include <string>

#include "chapter/advisor.h"

namespace arena {
class ChapterSave {
 public:
  ChapterSave();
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
