// Replay the same effects as the game. One event per line:
// seconds   Sound ordinal   pan (-1..1)   gain (0..1.2)   variant
// e.g. mix events.txt combat.wav 8.5
#include "mixer.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {
using duel::audio::kRate;
struct Event {
  int frame;
  duel::audio::Cue cue;
};

void Header(std::ostream& o, int frames) {
  const uint32_t bytes = 4u * frames, size = bytes + 36;
  const uint32_t fmt[] = {16, 0x00020001, kRate, 4 * kRate, 0x00100004};
  o.write("RIFF", 4).write(reinterpret_cast<const char*>(&size), 4);
  o.write("WAVEfmt ", 8).write(reinterpret_cast<const char*>(fmt), sizeof(fmt));
  o.write("data", 4).write(reinterpret_cast<const char*>(&bytes), 4);
}

int Render(std::filesystem::path input, std::filesystem::path output, double length) {
  std::ifstream in(input);
  if (!in || !std::isfinite(length) || length < 0 || length > 7200) return 2;
  std::vector<Event> events;
  int line = 0;
  for (std::string s; std::getline(in, s);) {
    ++line;
    if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) s.erase(0, 3);
    if (s.find_first_not_of(" \t\r") == s.npos) continue;
    if (s[s.find_first_not_of(" \t\r")] == '#') continue;
    std::istringstream row(s);
    double t;
    int kind;
    duel::audio::Cue cue{};
    if (!(row >> t >> kind >> cue.pan >> cue.gain >> cue.variant) ||
        kind < 0 || kind >= duel::audio::kSounds || t < 0 || t > 7200 ||
        !std::isfinite(t) || !std::isfinite(cue.pan) || !std::isfinite(cue.gain)) {
      std::cerr << "Invalid event on line " << line << '\n';
      return 3;
    }
    cue.sound = duel::Sound(kind);
    events.push_back({int(std::lround(t * kRate)), cue});
  }
  std::stable_sort(events.begin(), events.end(),
      [](const Event& a, const Event& b) { return a.frame < b.frame; });
  const int frames = length ? int(std::lround(length * kRate)) :
      (events.empty() ? 0 : events.back().frame) + kRate;
  std::ofstream out(output, std::ios::binary);
  if (!out) return 4;
  Header(out, frames);
  duel::audio::Mixer mixer;
  int16_t pcm[4096];
  int cursor = 0, peak = 0;
  size_t i = 0;
  while (cursor < frames) {
    while (i < events.size() && events[i].frame <= cursor) mixer.Fire(events[i++].cue);
    int n = std::min(2048, frames - cursor);
    if (i < events.size()) n = std::min(n, events[i].frame - cursor);
    mixer.Render(pcm, n);
    for (int k = 0; k < 2 * n; ++k) peak = std::max(peak, std::abs(int(pcm[k])));
    out.write(reinterpret_cast<const char*>(pcm), 4 * n);
    cursor += n;
  }
  out.close();
  std::cout << "PCM stereo 48000Hz, " << frames << " frames, " << i << "/"
            << events.size() << " cues, peak " << peak << "/32767\n";
  return out ? 0 : 5;
}
}  // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
  if (argc != 3 && argc != 4) {
    std::cerr << "usage: mix events.txt audio.wav [seconds]\n";
    return 1;
  }
  try {
    return Render(argv[1], argv[2], argc == 4 ? std::stod(argv[3]) : 0.);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 6;
  }
}
