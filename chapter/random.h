#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace act {
// SplitMix64. All random decisions take their stream by value as part of the run.
struct Random {
  std::uint64_t state = 0;
  std::uint64_t Next() {
    auto x = (state += 0x9e3779b97f4a7c15ULL);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
  }
  int Below(int n) { return static_cast<int>(Next() % static_cast<unsigned>(n)); }
  template <class T>
  void Shuffle(std::vector<T>& v) {
    for (int i = static_cast<int>(v.size()); i > 1; --i) {
      int j = Below(i);
      std::swap(v[i - 1], v[j]);
    }
  }
};

}  // namespace act
