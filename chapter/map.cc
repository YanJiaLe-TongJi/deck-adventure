#include "chapter/model.h"

#include <stdexcept>

namespace act {
Map GenerateMap(Random& rng, int rows, int ascension) {
  if (rows < 1 || rows > kRows) throw std::invalid_argument("Invalid chapter row count");
  Map map{};
  // Seven walks may merge or split at a node. Reject an edge that crosses one
  // already laid in this band. Every occupied node lies on a complete walk.
  const int first = rng.Below(kColumns);
  for (int path = 0; path < 7; ++path) {
    int col = path == 0 ? first : path == 1 ? (first + 1 + rng.Below(6)) % 7 : rng.Below(kColumns);
    for (int row = 0; row < rows; ++row) {
      auto& node = map[row][col];
      node.exists = true;
      if (row + 1 == rows) break;
      vector<int> legal;
      for (int to = std::max(0, col - 1); to <= std::min(kColumns - 1, col + 1); ++to) {
        bool crosses = false;
        for (int x = std::max(0, col - 1); x <= std::min(kColumns - 1, col + 1); ++x)
          for (int end : map[row][x].next)
            if ((x - col) * (end - to) < 0) crosses = true;
        if (!crosses) legal.push_back(to);
      }
      int to = legal[rng.Below(static_cast<int>(legal.size()))];
      if (std::find(node.next.begin(), node.next.end(), to) == node.next.end()) {
        node.next.push_back(to);
        std::sort(node.next.begin(), node.next.end());
      }
      col = to;
    }
  }
  vector<std::pair<int, int>> free;
  for (int row = 0; row < rows; ++row)
    for (int col = 0; col < kColumns; ++col) {
      auto& n = map[row][col];
      if (!n.exists) continue;
      if (row == rows - 7)
        n.room = Room::Treasure;
      else if (row == rows - 1)
        n.room = Room::Rest;
      else if (row != 0)
        free.push_back({row, col});
    }
  rng.Shuffle(free);
  auto place = [&](Room room, int desired, int min_row) {
    for (const auto& pos : free) {
      if (!desired) break;
      const auto [r, c] = pos;
      auto& node = map[r][c];
      if (r < min_row || node.room != Room::Battle) continue;
      if (room == Room::Rest && r == rows - 2) continue;
      bool touching = false;
      for (int x = 0; x < kColumns; ++x) {
        const auto& prev = map[r - 1][x];
        if (prev.room == room &&
            std::find(prev.next.begin(), prev.next.end(), c) != prev.next.end())
          touching = true;
      }
      if (r + 1 < rows)
        for (int x : node.next)
          if (map[r + 1][x].room == room) touching = true;
      if (touching && room != Room::Unknown) continue;
      node.room = room;
      --desired;
    }
  };
  place(Room::Elite, ascension >= 1 ? 8 : 5, 5);
  place(Room::Rest, 5 + rng.Below(2), 5);
  place(Room::Shop, 3, 1);
  place(Room::Unknown, std::max(6, static_cast<int>(free.size()) / 4), 1);
  return map;
}
}  // namespace act
