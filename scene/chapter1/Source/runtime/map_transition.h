#pragma once

#include <algorithm>
#include <string>
#include <utility>

namespace market {

class MapTransition {
 public:
  enum class Phase { kExplore, kOpenCover, kOpenReveal, kDesk, kCloseCover, kCloseReveal };
  enum class Cut { kNone, kToDesk, kToTown };
  static constexpr float kOpenCover = .20f, kOpenReveal = .22f;
  static constexpr float kCloseCover = .15f, kCloseReveal = .17f, kLanding = .24f;

  struct Slice {
    float seconds;
    Cut cut = Cut::kNone;
  };

  bool Open() {
    if (phase_ != Phase::kExplore) return false;
    Enter(Phase::kOpenCover);
    return true;
  }
  bool Close(std::string destination = {}) {
    if (phase_ != Phase::kDesk) return false;
    destination_ = std::move(destination);
    Enter(Phase::kCloseCover);
    return true;
  }
  void LandOnDesk() { landing_ = kLanding; }
  std::string TakeDestination() { return std::exchange(destination_, {}); }
  Phase Current() const { return phase_; }
  bool Active() const { return phase_ != Phase::kExplore && phase_ != Phase::kDesk; }
  bool Desk() const {
    return phase_ == Phase::kOpenReveal || phase_ == Phase::kDesk || phase_ == Phase::kCloseCover;
  }

  float Curtain() const {
    switch (phase_) {
      case Phase::kOpenCover:
      case Phase::kCloseCover: return InOut(Progress());
      case Phase::kOpenReveal:
      case Phase::kCloseReveal: return 1 - Out(Progress());
      default: return 0;
    }
  }
  float Hud() const { return 1 - Curtain(); }
  float TownLift() const {
    return phase_ == Phase::kOpenCover || phase_ == Phase::kCloseReveal ? Curtain() : 0;
  }
  float DeskDeparture() const { return phase_ == Phase::kCloseCover ? Curtain() : 0; }
  float DeskLanding() const { return Cube(landing_ / kLanding); }

  // Stop at each phase boundary so callers can cut the scene and start the
  // roll or walking at the exact midpoint, even if a frame straddles it.
  Slice Advance(float budget) {
    if (!Active()) {
      landing_ = std::max(0.f, landing_ - budget);
      return {budget};
    }
    const float remaining = Duration() - age_;
    const float used = std::min(remaining, budget);
    age_ += used;
    landing_ = std::max(0.f, landing_ - used);
    if (remaining - used > .000001f) return {used};
    switch (phase_) {
      case Phase::kOpenCover: Enter(Phase::kOpenReveal); return {used, Cut::kToDesk};
      case Phase::kOpenReveal: Enter(Phase::kDesk); break;
      case Phase::kCloseCover:
        Enter(Phase::kCloseReveal);
        landing_ = 0;
        return {used, Cut::kToTown};
      case Phase::kCloseReveal: Enter(Phase::kExplore); break;
      default: break;
    }
    return {used};
  }

 private:
  static float Cube(float x) { return x * x * x; }
  static float InOut(float t) { return t < .5f ? 4 * Cube(t) : 1 - 4 * Cube(1 - t); }
  static float Out(float t) { return 1 - Cube(1 - t); }
  float Duration() const {
    switch (phase_) {
      case Phase::kOpenCover: return kOpenCover;
      case Phase::kOpenReveal: return kOpenReveal;
      case Phase::kCloseCover: return kCloseCover;
      case Phase::kCloseReveal: return kCloseReveal;
      default: return 1;
    }
  }
  float Progress() const { return age_ / Duration(); }
  void Enter(Phase phase) {
    phase_ = phase;
    age_ = 0;
  }

  Phase phase_ = Phase::kExplore;
  float age_ = 0, landing_ = 0;
  std::string destination_;
};
}  // namespace market
