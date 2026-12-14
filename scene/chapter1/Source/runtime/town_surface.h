#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <optional>
#include <queue>
#include <stdexcept>
#include <vector>

namespace market {
// The terrain, walk mask and region raster all index samples at grid centres.
// Collision uses original risers. Only the rendered/support height interpolates.
template <class Vec2>
class TownSurface {
 public:
  using Access = std::function<bool(Vec2)>;
  static constexpr float kRiser = .186f;
  TownSurface(int w, int h, float west, float south, float step, std::vector<float> heights,
              std::vector<uint8_t> walk, std::vector<uint8_t> districts)
      : w_(w),
        h_(h),
        west_(west),
        south_(south),
        step_(step),
        heights_(std::move(heights)),
        cells_(std::move(walk)),
        region_(std::move(districts)) {
    Validate();
  }
  explicit TownSurface(const std::filesystem::path& dir) {
    const auto load = [&](const char* file, auto& data, bool header) {
      std::ifstream in(dir / file, std::ios::binary);
      if (header) {
        int w, h;
        float west, south, step;
        in.read(reinterpret_cast<char*>(&w), 4);
        in.read(reinterpret_cast<char*>(&h), 4);
        in.read(reinterpret_cast<char*>(&west), 4);
        in.read(reinterpret_cast<char*>(&south), 4);
        in.read(reinterpret_cast<char*>(&step), 4);
        if (!in || w < 1 || w > 2048 || h < 1 || h > 2048 ||
            (w_ && (w != w_ || h != h_ || west != west_ || south != south_ || step != step_)))
          throw std::runtime_error("Inconsistent town terrain grids");
        w_ = w;
        h_ = h;
        west_ = west;
        south_ = south;
        step_ = step;
      }
      data.resize(w_ * h_);
      in.read(reinterpret_cast<char*>(data.data()), data.size() * sizeof(data[0]));
      if (!in || in.peek() != std::char_traits<char>::eof())
        throw std::runtime_error(std::string("Invalid terrain data: ") + file);
    };
    load("height.bin", heights_, true);
    load("walk.bin", cells_, true);
    load("region.bin", region_, false);
    Validate();
    StabilizeSeams();
  }
  int Width() const { return w_; }
  int Height() const { return h_; }
  float West() const { return west_; }
  float South() const { return south_; }
  float Spacing() const { return step_; }
  const auto& Samples() const { return heights_; }
  const auto& WalkMask() const { return cells_; }
  float Ground(Vec2 p) const {
    if (!std::isfinite(p.x) || !std::isfinite(p.y)) return 0;
    const float x = std::clamp((p.x - west_) / step_, 0.f, float(w_ - 1));
    const float y = std::clamp((p.y - south_) / step_, 0.f, float(h_ - 1));
    const int x0 = int(x), y0 = int(y);
    const float u = x - x0, v = y - y0;
    const int ref = (y0 + (v >= .5f)) * w_ + x0 + (u >= .5f);
    const float base = heights_[ref];
    float sum = 0, total = 0;
    for (int j = 0; j <= 1; ++j)
      for (int i = 0; i <= 1; ++i) {
        const int px = x0 + i, py = y0 + j;
        if (px >= w_ || py >= h_) continue;
        const int n = py * w_ + px;
        // Interpolate the connected tread samples. A three-corner cell
        // still has one supported path to its diagonal. Dropping that
        // sample when the nearest corner changes creates a vertical jump.
        // Collision (Adjacent) continues to require both paths.
        if (cells_[ref]) {
          const auto via = [&](int side) {
            return cells_[side] && std::abs(heights_[side] - base) <= kRiser &&
                   std::abs(heights_[n] - heights_[side]) <= kRiser;
          };
          if (!cells_[n] || (!via(ref / w_ * w_ + px) && !via(py * w_ + ref % w_))) continue;
        } else if (std::abs(heights_[n] - base) > kRiser) {
          continue;
        }
        const float weight = (i ? u : 1 - u) * (j ? v : 1 - v);
        sum += weight * heights_[n];
        total += weight;
      }
    return total > 0 ? sum / total : base;
  }
  static float Follow(float visual, float ground, float dt) {
    const float lag = (visual - ground) * std::exp(-24.f * std::max(0.f, dt));
    return ground + std::clamp(lag, -.055f, .055f);
  }
  int District(Vec2 p) const {
    const int i = Index(p);
    return i < 0 ? 0 : region_[i];
  }
  bool Free(Vec2 p) const {
    const int i = Index(p);
    return i >= 0 && cells_[i];
  }
  template <class Passage>
  Passage BoundarySlot(Passage slot, int from, int to) const {
    // The portal's sculpted marker and its painted district seam can differ by
    // a metre on curved/stair approaches. Align the blocker to the actual lane seam.
    const Vec2 authored = slot.end;
    float best = std::numeric_limits<float>::infinity();
    Vec2 last;
    int district = 0;
    for (size_t i = 1; i < slot.route.size(); ++i) {
      const Vec2 a = slot.route[i - 1], delta = slot.route[i] - a;
      const float length = delta.length();
      if (length < .001f) continue;
      const int steps = std::max(1, static_cast<int>(std::ceil(length / .06f)));
      for (int j = 0; j <= steps; ++j) {
        const Vec2 p = a + delta * (static_cast<float>(j) / steps);
        const int n = District(p);
        if (!Free(p) || !n) continue;
        if (n == to && district == from && p.distanceSquared(authored) < best) {
          best = p.distanceSquared(authored);
          slot.end = (p + last) * .5f;
          slot.outward = delta / length;
        }
        last = p;
        district = n;
      }
    }
    return slot;
  }
  bool Step(Vec2 from, Vec2 to, const Access& allowed = {}) const {
    return Trace(from, to, allowed, .0005);
  }
  bool Clear(Vec2 a, Vec2 b, const Access& allowed = {}) const {
    // Keep the smoothed route just clear of corners even after hundreds of
    // floating point steps. The player's radius is already baked into walk.bin.
    return Trace(a, b, allowed, .012);
  }
  // A click represents one graph move. Crossing back over a winding district
  // seam or entering a third district would spend extra AP.
  bool SingleCrossing(Vec2 a, const std::vector<Vec2>& route, int from, int to) const {
    bool crossed = false;
    for (auto b : route) {
      if (!Visit(a, b, .0005, [&](int, int next) {
            const int district = region_[next];
            if (district == to) crossed = true;
            return !district || district == to || (district == from && !crossed);
          }))
        return false;
      a = b;
    }
    return crossed && District(a) == to;
  }
  // Surveyed straight-line waypoints can be under a railing after a clearance
  // rebake. Only the intermediate bends are advisory. Preserve the exact hub,
  // one district crossing and every collision/roadblock test on the detour.
  std::vector<Vec2> LanePath(Vec2 from, Vec2 hub, const std::vector<Vec2>& bends, int source,
                             int destination, const Access& allowed) const {
    const auto distance = [](Vec2 p, Vec2 q) {
      return (p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y);
    };
    if (bends.empty() || !Free(hub) || District(hub) != destination ||
        distance(bends.back(), hub) > .04f * .04f)
      return {};
    const auto detour = [&]() {
      auto path = Path(from, hub, allowed);
      if (!SingleCrossing(from, path, source, destination)) path.clear();
      return path;
    };
    size_t first = 0;
    for (size_t i = 1; i + 1 < bends.size(); ++i)
      if (distance(from, bends[i]) < distance(from, bends[first]) && Clear(from, bends[i], allowed))
        first = i;
    std::vector<Vec2> route;
    Vec2 cursor = from;
    for (size_t i = first; i < bends.size(); ++i) {
      const auto point = i + 1 == bends.size() ? hub : bends[i];
      auto segment = Path(cursor, point, allowed);
      if (segment.empty()) return detour();
      route.insert(route.end(), segment.begin(), segment.end());
      cursor = point;
    }
    if (!SingleCrossing(from, route, source, destination)) return detour();
    return route;
  }
  // Resolve a fixed survey probe on its own tread, never across a riser.
  // User destinations are not snapped by this routine.
  std::optional<Vec2> SurveyFoot(Vec2 mark, int district, float height, float radius) const {
    const int index = Index(mark);
    if (index < 0 || !(radius > 0 && radius <= 1.f)) return {};
    if (Free(mark)) return mark;
    const int n = int(std::ceil(radius / step_));
    float best = radius * radius;
    std::optional<Vec2> result;
    for (int y = std::max(0, index / w_ - n); y <= std::min(h_ - 1, index / w_ + n); ++y)
      for (int x = std::max(0, index % w_ - n); x <= std::min(w_ - 1, index % w_ + n); ++x) {
        const auto i = y * w_ + x;
        if (!cells_[i] || region_[i] != district || std::abs(heights_[i] - height) > .01f) continue;
        const auto p = Centre(i);
        const float d = (p.x - mark.x) * (p.x - mark.x) + (p.y - mark.y) * (p.y - mark.y);
        if (d < best) {
          best = d;
          result = p;
        }
      }
    return result;
  }

  std::vector<Vec2> Path(Vec2 from, Vec2 to, const Access& allowed = {}) const {
    if (!Free(from) || !Free(to) || (allowed && (!allowed(from) || !allowed(to)))) return {};
    int start = Index(from), goal = Index(to);
    if (Clear(from, to, allowed)) return {to};
    std::vector<int> parent(cells_.size(), -1);
    std::queue<int> open;
    open.push(start);
    parent[start] = start;
    constexpr int moves[][2] = {{1, 0}, {-1, 0}, {0, 1},  {0, -1},
                                {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    while (!open.empty() && parent[goal] < 0) {
      int cur = open.front();
      open.pop();
      int x = cur % w_, y = cur / w_;
      for (auto& m : moves) {
        int nx = x + m[0], ny = y + m[1];
        if (nx < 0 || nx >= w_ || ny < 0 || ny >= h_) continue;
        int next = ny * w_ + nx;
        if (!cells_[next] || parent[next] >= 0 || !Adjacent(cur, next, allowed)) continue;
        parent[next] = cur;
        open.push(next);
      }
    }
    if (parent[goal] < 0) return {};
    std::vector<Vec2> all{to};
    for (int k = goal; k != start; k = parent[k]) all.push_back(Centre(k));
    all.push_back(Centre(start));
    all.push_back(from);
    std::reverse(all.begin(), all.end());
    std::vector<Vec2> route;
    for (size_t i = 0; i + 1 < all.size();) {
      size_t j = i + 1;
      if (!Clear(all[i], all[j], allowed)) return {};
      while (j + 1 < all.size() && Clear(all[i], all[j + 1], allowed)) ++j;
      route.push_back(all[j]);
      i = j;
    }
    return route;
  }

 private:
  // Exact grid traversal is independent of where a frame or a sprint
  // substep divides a line. At a corner test both orthogonal neighbours.
  template <class Test>
  bool Visit(Vec2 a, Vec2 b, double corner, Test accept) const {
    int cell = Index(a);
    const int end = Index(b);
    if (cell < 0 || end < 0) return false;
    const double sx = (double(a.x) - west_) / step_ + .5, sy = (double(a.y) - south_) / step_ + .5;
    const double dx = (double(b.x) - a.x) / step_, dy = (double(b.y) - a.y) / step_;
    const int ix = dx >= 0 ? 1 : -1, iy = dy >= 0 ? 1 : -1;
    const double length = std::sqrt(dx * dx + dy * dy);
    while (cell != end) {
      const int x = cell % w_, y = cell / w_;
      const bool along_x = x != end % w_, along_y = y != end / w_;
      const double tx = along_x ? (x + (ix > 0) - sx) / dx : 2.;
      const double ty = along_y ? (y + (iy > 0) - sy) / dy : 2.;
      const bool both = along_x && along_y && std::abs(tx - ty) * length <= corner;
      const int next = cell + (along_x && (!along_y || tx <= ty || both) ? ix : 0) +
                       (along_y && (!along_x || ty <= tx || both) ? iy * w_ : 0);
      if (cell == next || !accept(cell, next)) return false;
      cell = next;
    }
    return true;
  }
  bool Trace(Vec2 a, Vec2 b, const Access& allowed, double corner) const {
    if (!Free(a) || !Free(b) || (allowed && (!allowed(a) || !allowed(b)))) return false;
    return Visit(a, b, corner, [&](int i, int j) { return Adjacent(i, j, allowed); });
  }
  // Some legacy district rasters contain isolated paint slivers inside a
  // different street (wheel -> bridge crosses a four-cell stripe). Only
  // neutralize sub-square-metre islands bordered by one other district, and
  // never the principal component. The walk mask and barriers stay intact.
  void StabilizeSeams() {
    std::vector<uint8_t> seen(region_.size());
    std::vector<int> queue;
    std::array<size_t, 256> largest{};
    std::vector<std::vector<int>> islands;
    for (int at = 0; at < w_ * h_; ++at) {
      const auto id = region_[at];
      if (!id || seen[at] || !cells_[at]) continue;
      queue.assign(1, at);
      seen[at] = 1;
      int border = 0;
      for (size_t k = 0; k < queue.size(); ++k) {
        const int p = queue[k];
        for (int q : {p - 1, p + 1, p - w_, p + w_}) {
          if (q < 0 || q >= w_ * h_ || std::abs(q % w_ - p % w_) > 1 || !cells_[q] || !region_[q])
            continue;
          if (region_[q] != id) {
            if (!border)
              border = region_[q];
            else if (border != region_[q])
              border = -1;
          } else if (!seen[q]) {
            seen[q] = 1;
            queue.push_back(q);
          }
        }
      }
      largest[id] = std::max(largest[id], queue.size());
      if (border > 0 && float(queue.size()) * step_ * step_ < 1.f) islands.push_back(queue);
    }
    for (const auto& component : islands)
      if (component.size() < largest[region_[component.front()]])
        for (int p : component) region_[p] = 0;
  }
  void Validate() const {
    if (w_ < 1 || w_ > 2048 || h_ < 1 || h_ > 2048 || !std::isfinite(step_) || step_ <= .01f ||
        !std::isfinite(west_) || !std::isfinite(south_) || heights_.size() != size_t(w_ * h_) ||
        region_.size() != heights_.size() || cells_.size() != heights_.size() ||
        std::any_of(heights_.begin(), heights_.end(), [](float v) { return !std::isfinite(v); }))
      throw std::runtime_error("Invalid town terrain");
  }
  bool Adjacent(int cur, int next, const Access& allowed) const {
    const auto fit = [&](int n) {
      return cells_[n] && std::abs(heights_[cur] - heights_[n]) <= kRiser &&
             std::abs(heights_[n] - heights_[next]) <= kRiser && (!allowed || allowed(Centre(n)));
    };
    if (!fit(next)) return false;
    const int x = cur % w_, y = cur / w_, nx = next % w_, ny = next / w_;
    return x == nx || y == ny || (fit(y * w_ + nx) && fit(ny * w_ + x));
  }
  int Index(Vec2 p) const {
    const double x = (double(p.x) - west_) / step_ + .5, y = (double(p.y) - south_) / step_ + .5;
    if (!(x >= 0 && x < w_ && y >= 0 && y < h_)) return -1;
    return int(y) * w_ + int(x);
  }
  Vec2 Centre(int i) const { return {west_ + (i % w_) * step_, south_ + (i / w_) * step_}; }
  int w_ = 0, h_ = 0;
  float west_ = 0, south_ = 0, step_ = 0;
  std::vector<float> heights_;
  std::vector<uint8_t> cells_, region_;
};
}  // namespace market
