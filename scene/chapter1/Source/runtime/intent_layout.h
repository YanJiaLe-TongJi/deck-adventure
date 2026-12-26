#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace market {
// The HD-2D battle overlay uses a 960 x 540 logical viewport. Keep targets in
// screen order, fitting the entire row between the hand and the status bar.
struct IntentRow {
  float y;
  std::vector<float> centers;
};

inline IntentRow FitIntents(const std::vector<float>& ordered_heads, float lowest_foot,
                            float highest_head, float gap = 158.f) {
  IntentRow row{std::clamp(highest_head + 15.f, 157.f, 421.f), {}};
  if (ordered_heads.empty()) return row;
  if (highest_head + 6.f > row.y && lowest_foot >= 231.f)
    row.y = std::min(421.f, lowest_foot - 74.f);

  // Remove the minimum gap, then pool adjacent inversions at their mean.
  // This keeps separated labels anchored and centers crowded groups on their
  // actual actors, including when a foe dies or the formation is reversed.
  const float inset = gap * .5f + 3.f;
  struct Group {
    float mean;
    std::size_t count;
  };
  std::vector<Group> groups;
  for (std::size_t i = 0; i < ordered_heads.size(); ++i) {
    Group next{ordered_heads[i] - i * gap, 1};
    while (!groups.empty() && groups.back().mean > next.mean) {
      const auto prev = groups.back();
      groups.pop_back();
      next.mean = (prev.mean * prev.count + next.mean * next.count) / (prev.count + next.count);
      next.count += prev.count;
    }
    groups.push_back(next);
  }
  const float limit = std::max(inset, 960.f - inset - gap * (ordered_heads.size() - 1));
  for (const auto& group : groups)
    for (std::size_t n = 0; n < group.count; ++n)
      row.centers.push_back(std::clamp(group.mean, inset, limit) + gap * row.centers.size());
  return row;
}
}  // namespace market
