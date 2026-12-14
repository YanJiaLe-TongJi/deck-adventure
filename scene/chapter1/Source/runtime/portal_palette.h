#pragma once
#include <string_view>

#include "core/exploration/exploration.h"

namespace market {
struct PortalColor {
  const char* name;
  exploration::Vec3 rgb;
  unsigned hex;
};
inline PortalColor NetworkColor(std::string_view name) {
  if (name == "azure") return {"青蓝", {.294f, .784f, .847f}, 0x4bc8d8};
  if (name == "amber") return {"琥珀", {.847f, .604f, .235f}, 0xd89a3c};
  if (name == "violet") return {"秘紫", {.659f, .435f, .831f}, 0xa86fd4};
  return {"失效", {.45f, .45f, .45f}, 0x737373};
}
}  // namespace market
