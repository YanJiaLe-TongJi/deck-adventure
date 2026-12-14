#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <vector>

namespace market {
// Fixed GPU slots. Retain the incumbent across a narrow bisector band, then
// fade its power to zero before changing the position in that slot.
class LightRig {
 public:
  static constexpr size_t kBudget = 24;
  static constexpr float kHysteresis = .55f, kFade = .12f;
  void Reset() { initialized_ = false; }
  size_t Count() const { return count_; }
  size_t Index(size_t i) const { return slots_[i].index; }
  float Power(size_t i) const {
    const float t = slots_[i].weight;
    return t * t * (3 - 2 * t);
  }
  template <class Lights, class Point>
  bool Update(const Lights& lights, const Point& feet, float time) {
    const bool cut = !initialized_ || order_.size() != lights.size() || time < last_time_;
    if (cut) {
      initialized_ = true;
      count_ = std::min(kBudget, lights.size());
      order_.resize(lights.size());
      std::iota(order_.begin(), order_.end(), size_t(0));
      costs_.resize(lights.size());
    }
    for (size_t i = 0; i < lights.size(); ++i) {
      const auto& l = lights[i];
      const float x = feet.x - l.x, y = feet.y - l.y, z = feet.z - l.z;
      costs_[i] = std::sqrt(x * x + y * y + z * z);
    }
    if (!cut)
      for (size_t i = 0; i < count_; ++i) costs_[slots_[i].index] -= kHysteresis;
    const auto end = order_.begin() + count_;
    std::partial_sort(order_.begin(), end, order_.end(), [&](size_t a, size_t b) {
      return costs_[a] != costs_[b] ? costs_[a] < costs_[b] : a < b;
    });
    const float step = std::clamp(time - last_time_, 0.f, .05f) / kFade;
    last_time_ = time;
    bool changed = cut;
    for (size_t i = 0; i < count_; ++i) {
      auto& s = slots_[i];
      if (cut) {
        s = {order_[i], 1};
        continue;
      }
      const float old = s.weight;
      if (std::find(order_.begin(), end, s.index) != end)
        s.weight = std::min(1.f, s.weight + step);
      else {
        s.weight = std::max(0.f, s.weight - step);
        if (s.weight == 0) {
          const auto missing = std::find_if(order_.begin(), end, [&](size_t id) {
            return std::none_of(slots_.begin(), slots_.begin() + count_,
                                [&](const auto& slot) { return slot.index == id; });
          });
          if (missing != end) {
            s.index = *missing;
            changed = true;
          }
        }
      }
      changed |= old != s.weight;
    }
    return changed;
  }
  template <class Lights>
  typename Lights::value_type Sample(const Lights& lights, size_t i) const {
    if (i >= count_) return {};
    auto point = lights[Index(i)];
    point.w *= Power(i);
    return point;
  }

 private:
  struct Slot {
    size_t index = 0;
    float weight = 0;
  };
  std::array<Slot, kBudget> slots_{};
  std::vector<size_t> order_;
  std::vector<float> costs_;
  float last_time_ = 0;
  size_t count_ = 0;
  bool initialized_ = false;
};
}  // namespace market
