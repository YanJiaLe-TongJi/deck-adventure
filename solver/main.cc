#include "solver/solver.h"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;
namespace {

using deck::solver::VerifiedReplay;

int Fail(const std::string& message, int code = 1) {
  std::cerr << message << '\n';
  return code;
}

int Usage() {
  std::cerr << "deck_solver solve [--seed 42] [--out winning.deckreplay] "
               "[--max-nodes 100000]\n"
               "deck_solver replay FILE [--trace]\n";
  return 2;
}

template <typename Integer>
bool Number(const fs::path& arg, Integer& dest) {
  const auto& str = arg.native();
  std::string ascii;
  for (auto c : str) {
    if (c < '0' || c > '9') return false;
    ascii.push_back(static_cast<char>(c));
  }
  const char* end = ascii.data() + ascii.size();
  auto parsed = std::from_chars(ascii.data(), end, dest);
  return parsed.ec == std::errc() && parsed.ptr == end;
}

// Keep an existing accepted recording intact if a new write fails.
bool Save(const fs::path& path, const std::string& data) {
#ifdef _WIN32
  const auto pid = GetCurrentProcessId();
#else
  const auto pid = getpid();
#endif
  fs::path staging = path;
  staging += "." + std::to_string(pid) + ".tmp";
  std::ofstream out(staging, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out << data;
  out.close();
  std::error_code error;
  if (out) {
#ifdef _WIN32
    if (MoveFileExW(staging.c_str(), path.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
#else
    fs::rename(staging, path, error);
    if (!error) return true;
#endif
  }
  fs::remove(staging, error);
  return false;
}

void Summary(const VerifiedReplay& replay, const char* operation,
             std::size_t expanded = 0) {
  std::cout << "{\"operation\":\"" << operation << "\",\"won\":true,\"seed\":\""
            << replay.seed << "\",\"initial\":\"" << replay.initial_fingerprint
            << "\",\"steps\":" << replay.actions.size() << ",\"final\":\""
            << (replay.fingerprints.empty() ? replay.initial_fingerprint
                                            : replay.fingerprints.back()) << '"';
  if (std::string(operation) == "solve") std::cout << ",\"expanded\":" << expanded;
  std::cout << "}\n";
}

int Run(const std::vector<fs::path>& args) {
  if (args.size() < 2) return Usage();
  if (args[1] == "solve") {
    std::uint64_t seed = 42;
    std::size_t budget = 100000;
    fs::path output = "winning.deckreplay";
    for (std::size_t i = 2; i < args.size(); i += 2) {
      if (i + 1 == args.size()) return Usage();
      if (args[i] == "--out") {
        output = args[i + 1];
      } else if (args[i] == "--seed") {
        if (!Number(args[i + 1], seed)) return Usage();
      } else if (args[i] == "--max-nodes") {
        if (!Number(args[i + 1], budget)) return Usage();
      } else {
        return Usage();
      }
    }
    const auto win = deck::solver::FindWin(deck::NewBattle(seed), budget);
    if (!win.won) {
      return Fail(win.budget_exhausted ? "search budget exhausted; no win found"
                                       : "no winning path found", 3);
    }
    std::ostringstream buffer;
    if (!deck::solver::WriteReplay(buffer, seed, win)) return Fail("cannot encode replay");
    std::istringstream check(buffer.str());
    auto verified = deck::solver::VerifyReplay(check);
    if (!verified.ok) return Fail(verified.error);
    if (!Save(output, buffer.str())) return Fail("cannot save recording to requested path");
    Summary(verified, "solve", win.expanded);
    return 0;
  }
  if (args[1] == "replay") {
    if (args.size() < 3 || args.size() > 4 ||
        (args.size() == 4 && args[3] != "--trace")) return Usage();
    std::ifstream file(args[2], std::ios::binary);
    if (!file) return Fail("cannot open replay file");
    auto verified = deck::solver::VerifyReplay(file);
    if (!verified.ok) return Fail(verified.error);
    if (args.size() == 4) {
      for (std::size_t i = 0; i < verified.actions.size(); ++i) {
        const auto& action = verified.actions[i];
        std::cout << "{\"step\":" << i + 1 << ",\"action\":\""
                  << deck::solver::ActionName(action.kind) << "\",\"card\":"
                  << action.card_id << ",\"target\":" << action.target << ",\"actor\":"
                  << action.actor << ",\"fingerprint\":\"" << verified.fingerprints[i]
                  << "\"}\n";
      }
    }
    Summary(verified, "replay");
    return 0;
  }
  return Usage();
}
}  // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
  return Run(std::vector<fs::path>(argv, argv + argc));
}
