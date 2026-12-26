#pragma once

#include <algorithm>
#include <cmath>
#include <deque>

namespace duel {
// Fixed atlas contract. Rows 0/1/2 are idle/attack/hurt. All coordinates are
// aligned to one pivot at (96,160) in each transparent 192 by 192 frame.
enum class Clip { Idle, Attack, Hurt };
constexpr float kContact = .151f;  // first extended blade cell
constexpr float kHitStop = .052f, kHeavyStop = .082f;

class Track {
 public:
  void Offset(float seconds) { idle_ = seconds; }
  // Holding an atlas cell must not slow down the queue, input or card flight.
  void Cue(Clip next, float delay = 0, float hold = 0, bool blocked = false) {
    auto i = std::upper_bound(next_.begin(), next_.end(), delay,
                              [](float t, const Event& e) { return t < e.in; });
    next_.insert(i, {next, delay, hold, blocked});
  }
  int Step(float dt) {
    idle_ = std::fmod(idle_ + dt, 1.2f);
    age_ += dt;
    for (auto& e : next_) e.in -= dt;
    while (!next_.empty() && next_.front().in <= .00001f) {
      clip_ = next_.front().clip;
      hold_ = next_.front().hold;
      blocked_ = next_.front().blocked;
      age_ = std::max(0.f, -next_.front().in);
      next_.pop_front();
    }
    float t = age_;
    if (hold_ > 0 && clip_ != Clip::Idle) {
      // At the contact tick, show the extended blade and the first deep recoil.
      if (clip_ == Clip::Attack) t -= std::min(hold_, std::max(0.f, t - kContact));
      if (clip_ == Clip::Hurt) t = .041f + std::max(0.f, t - hold_);
    }
    if (t >= Duration()) clip_ = Clip::Idle;
    if (clip_ == Clip::Idle) t = idle_;
    return 8 * int(clip_) + std::min(7, int((8 * t) / Duration()));
  }
  Clip Pose() const { return clip_; }
  float Age() const { return age_; }
  bool Blocked() const { return clip_ == Clip::Hurt && blocked_; }
  bool Busy() const { return clip_ != Clip::Idle || !next_.empty(); }

 private:
  struct Event {
    Clip clip;
    float in, hold;
    bool blocked;
  };
  std::deque<Event> next_;
  bool blocked_ = false;
  Clip clip_ = Clip::Idle;
  float age_ = 0, idle_ = 0, hold_ = 0;
  float Duration() const {
    return clip_ == Clip::Attack ? .40f : clip_ == Clip::Hurt ? .32f : 1.20f;
  }
};
}  // namespace duel
