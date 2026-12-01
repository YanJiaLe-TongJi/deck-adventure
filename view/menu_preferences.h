#pragma once
#include <fstream>
#include <sstream>

#include "core/record_file.h"
#include "view/chapter_save.h"

namespace arena {
struct MenuPreferences {
  int slot = 1;
  bool fast = false, hand_count = false, fullscreen = false;
  bool sound = true, enter_ends_turn = true;
  int window_width = 0, window_height = 0;
  void Load() {
    auto dir = ChapterSave::Directory();
    if (dir.empty()) return;
    std::ifstream file(dir / "menu.cfg");
    MenuPreferences data;
    if (file >> data.slot >> data.fast >> data.hand_count >> data.fullscreen >> data.window_width >>
            data.window_height >> data.sound >> data.enter_ends_turn &&
        data.slot >= 1 && data.slot <= 3 && data.window_width >= 0 && data.window_height >= 0)
      *this = data;
  }
  void Store() const {
    auto dir = ChapterSave::Directory();
    if (dir.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) return;
    std::ostringstream out;
    out << slot << ' ' << fast << ' ' << hand_count << ' ' << fullscreen << ' ' << window_width
        << ' ' << window_height << ' ' << sound << ' ' << enter_ends_turn;
    deck::SaveRecording(dir / "menu.cfg", out.str());
  }
};
}  // namespace arena
