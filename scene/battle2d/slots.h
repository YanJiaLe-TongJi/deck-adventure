#pragma once

#include <algorithm>
#include <stdexcept>

namespace duel {
// Logical viewport 960 x 540. The horizon and ground are authored at 1:3.
// Neither opponent count nor local seat changes the camera or the backdrop.
struct Pose { float x, y, height, width; };
inline Pose Player(int seats, int local, int seat) {
  if (seats == 1) return {249, 203, 150, 144};
  if (seat == local) return {315, 204, 150, 144};
  const int rank = seat < local ? seat : seat - 1;
  constexpr Pose behind[] = {{226,224,120,110}, {143,241,108,98}, {68,218,114,103}};
  if (rank < 0 || rank > 2) throw std::runtime_error("Unknown player slot");
  return behind[rank];
}

inline Pose Foe(int count, int i) {
  if (count == 1) return {714,207,178,162};
  if (count == 2) return i ? Pose{813,221,140,130} : Pose{636,204,150,138};
  constexpr Pose row[]={{610,207,126,116}, {741,225,122,112}, {873,207,126,116}};
  if (count != 3 || i<0 || i>2) throw std::runtime_error("Unknown enemy slot");
  return row[i];
}
}  // namespace duel
