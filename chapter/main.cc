#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "chapter/advisor.h"
#include "core/record_file.h"

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
  const std::vector<std::filesystem::path> args(argv, argv + argc);
  using namespace act;
  if ((argc >= 5 && argc <= 7) && args[1] == "solve") {
    std::uint64_t seed = 0;
    string raw = args[2].u8string(), region = args[3].u8string();
    auto parsed = std::from_chars(raw.data(), raw.data() + raw.size(), seed);
    if (parsed.ec != std::errc() || parsed.ptr != raw.data() + raw.size() ||
        (region != "grove" && region != "docks" && region != "auto"))
      return 2;
    int level = 0;
    if (argc >= 6) {
      auto raw_level = args[5].u8string();
      auto read = std::from_chars(raw_level.data(), raw_level.data() + raw_level.size(), level);
      if (read.ec != std::errc() || read.ptr != raw_level.data() + raw_level.size() || level < 0 ||
          level > kMaxAscension)
        return 2;
    }
    // 第七个参数选角色，缺省仍是铁甲，老脚本不用改。
    Character who = Character::Ironclad;
    if (argc == 7) {
      const string name = args[6].u8string();
      if (name == "miasma")
        who = Character::Miasma;
      else if (name != "ironclad")
        return 2;
    }
    std::ostringstream recording;
    string result;
    bool ok = WriteWinningRun(recording, seed,
                              region == "auto"    ? StartingRegion(seed)
                              : region == "grove" ? Region::Grove
                                                  : Region::Docks,
                              32, result, level, who);
    std::cout << result << "\n";
    if (!ok) return 1;
    if (!deck::SaveRecording(args[4], recording.str())) {
      std::cerr << "Cannot write recording\n";
      return 2;
    }
    return 0;
  }
  if (argc == 3 && args[1] == "replay") {
    std::ifstream in(args[2], std::ios::binary);
    Run final;
    string error;
    if (!Replay(in, final, error)) {
      std::cerr << error << "\n";
      return 1;
    }
    std::cout << "PASS  seed=" << final.seed << "  boss=" << final.boss->id
              << "  floor=" << Floor(final) << "  HP=" << final.player.hp << "/"
              << final.player.max_hp << "  bosses=";
    for (const auto& id : final.used_encounters)
      for (const auto& e : Encounters())
        if (e.rank == Rank::Boss && e.id == id) std::cout << id << " ";
    std::cout << "\n";
    return 0;
  }
  std::cout << "deck_act1 solve <seed> <auto|grove|docks> <output.act1> [ascension 0-10] "
               "[ironclad|miasma]\n"
               "deck_act1 replay <output.act1>\n";
  return 2;
}
