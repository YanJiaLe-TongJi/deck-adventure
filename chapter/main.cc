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
  if (argc == 5 && args[1] == "solve") {
    std::uint64_t seed = 0;
    string raw = args[2].u8string(), region = args[3].u8string();
    auto parsed = std::from_chars(raw.data(), raw.data() + raw.size(), seed);
    if (parsed.ec != std::errc() || parsed.ptr != raw.data() + raw.size() ||
        (region != "grove" && region != "docks"))
      return 2;
    std::ostringstream recording;
    string result;
    bool ok = WriteWinningRun(recording, seed, region == "grove" ? Region::Grove : Region::Docks,
                              32, result);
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
  std::cout << "deck_act1 solve <seed> <grove|docks> <output.act1>\n"
               "deck_act1 replay <output.act1>\n";
  return 2;
}
