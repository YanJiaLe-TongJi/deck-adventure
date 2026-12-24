#pragma once

#include <windows.h>

#include <set>

#include "market_render.h"

namespace market {
using ExplorationKeys = std::set<EventKeyboard::KeyCode>;

inline bool ShiftHeld(const ExplorationKeys& keys) {
  using Key = EventKeyboard::KeyCode;
  return keys.count(Key::KEY_SHIFT) || keys.count(Key::KEY_LEFT_SHIFT) ||
         keys.count(Key::KEY_RIGHT_SHIFT);
}

inline bool Sprinting(const ExplorationKeys& keys, bool simulated) {
  if (simulated) return ShiftHeld(keys);
  // The physical state is authoritative on Win32. Cocos may miss a release
  // when the window loses focus, or receive only one of two Shift releases.
  DWORD process = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &process);
  return process == GetCurrentProcessId() && (GetAsyncKeyState(VK_SHIFT) & 0x8000);
}

inline Vec2 MovementInput(const ExplorationKeys& keys) {
  using Key = EventKeyboard::KeyCode;
  const auto held = [&](Key k) { return keys.count(k) != 0; };
  Vec2 v(float(held(Key::KEY_D) || held(Key::KEY_RIGHT_ARROW)) -
             float(held(Key::KEY_A) || held(Key::KEY_LEFT_ARROW)),
         float(held(Key::KEY_W) || held(Key::KEY_UP_ARROW)) -
             float(held(Key::KEY_S) || held(Key::KEY_DOWN_ARROW)));
  if (v.lengthSquared() > 1.f) v.normalize();
  return v;
}
}  // namespace market
