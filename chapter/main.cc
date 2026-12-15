#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "chapter/advisor.h"
#include "chapter/valley.h"
#include "core/record_file.h"

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
  const std::vector<std::filesystem::path> args(argv, argv + argc);
  using namespace act;
  try {
    LoadValleyMapFile(std::filesystem::absolute(args.front()).parent_path() /
                      "Resources/maps/chapter1_map.json");
  } catch (const std::exception& error) {
    std::cerr << "Cannot load chapter map: " << error.what() << "\n";
    return 2;
  }
  if ((argc == 5 || argc == 6) && args[1] == "solve") {
    std::uint64_t seed = 0;
    string raw = args[2].u8string(), region = args[3].u8string();
    auto parsed = std::from_chars(raw.data(), raw.data() + raw.size(), seed);
    if (parsed.ec != std::errc() || parsed.ptr != raw.data() + raw.size() ||
        (region != "grove" && region != "docks" && region != "auto" && region != "valley" &&
         region != "town"))
      return 2;
    int level = 0;
    if (argc == 6) {
      auto raw_level = args[5].u8string();
      auto read = std::from_chars(raw_level.data(), raw_level.data() + raw_level.size(), level);
      if (read.ec != std::errc() || read.ptr != raw_level.data() + raw_level.size() || level < 0 ||
          level > kMaxAscension)
        return 2;
    }
    std::ostringstream recording;
    string result;
    const bool ok = region == "town" ? WriteWinningTownRun(recording, seed, 32, result, level)
                                     : WriteWinningRun(recording, seed,
                                                       region == "auto"    ? StartingRegion(seed)
                                                       : region == "grove" ? Region::Grove
                                                                           : Region::Docks,
                                                       32, result, level, region == "valley");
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
    for (const auto& id : final.used_encounters) {
      if (final.exploration &&
          id == final.exploration->config().nodes[final.exploration->config().boss].content)
        std::cout << id << " ";
      for (const auto& e : Encounters())
        if (e.rank == Rank::Boss && e.id == id) std::cout << id << " ";
    }
    std::cout << "\n";
    return 0;
  }
  std::cout
      << "deck_act1 solve <seed> <town|valley|auto|grove|docks> <output.act1> [ascension 0-10]\n"
         "deck_act1 replay <output.act1>\n";
  return 2;
}
