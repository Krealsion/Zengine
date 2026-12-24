#include <zengine/grid.hpp>

#include <algorithm>
#include <cmath>
#include <deque>
#include <queue>
#include <utility>

namespace zen {

namespace {
constexpr Cell steps[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
}

std::optional<Cell> Grid::cell_at(Vector2 point) const {
  if (tile <= 0) return std::nullopt;
  const double col = std::floor((point.x - at.x) / tile), row = std::floor((point.y - at.y) / tile);
  // Asked before it is made a whole number, which a point far away does not fit in.
  if (!(col >= 0 && row >= 0 && col < cols && row < rows)) return std::nullopt;
  return Cell{int(col), int(row)};
}

std::vector<int> Grid::distances_to(Cell goal, const std::function<bool(Cell)>& blocked) const {
  std::vector<int> far(std::size_t(std::max(count(), 0)), -1);
  if (!inside(goal)) return far;
  std::deque<Cell> next{goal};
  far[std::size_t(index(goal))] = 0;
  while (!next.empty()) {
    const Cell c = next.front();
    next.pop_front();
    for (const Cell s : steps) {
      const Cell n{c.col + s.col, c.row + s.row};
      if (!inside(n) || far[std::size_t(index(n))] >= 0 || (blocked && blocked(n))) continue;
      far[std::size_t(index(n))] = far[std::size_t(index(c))] + 1;
      next.push_back(n);
    }
  }
  return far;
}

std::vector<int> Grid::costs_to(Cell goal, const std::function<int(Cell)>& cost) const {
  std::vector<int> far(std::size_t(std::max(count(), 0)), -1);
  if (!inside(goal)) return far;
  // From the goal outward, the cheapest first (Dijkstra). What a tile costs is the same from
  // whichever side, so the first way that comes to it is its cheapest.
  using Entry = std::pair<int, int>; // the sum so far, and the index
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> next;
  far[std::size_t(index(goal))] = 0;
  next.push({0, index(goal)});
  while (!next.empty()) {
    const auto [so_far, i] = next.top();
    next.pop();
    const Cell c = cell(i);
    for (const Cell s : steps) {
      const Cell n{c.col + s.col, c.row + s.row};
      if (!inside(n) || far[std::size_t(index(n))] >= 0) continue;
      const int own = cost ? cost(n) : 1;
      if (own < 1) continue;
      far[std::size_t(index(n))] = so_far + own;
      next.push({so_far + own, index(n)});
    }
  }
  return far;
}

std::optional<Cell> Grid::downhill(const std::vector<int>& distances, Cell from,
                                   Cell facing) const {
  if (!inside(from) || distances.size() != std::size_t(std::max(count(), 0))) return std::nullopt;
  const int here = distances[std::size_t(index(from))];
  if (here <= 0) return std::nullopt; // the goal, or cut off from it
  std::optional<Cell> best;
  int lowest = here;
  for (const Cell s : steps) {
    const Cell n{from.col + s.col, from.row + s.row};
    if (!inside(n)) continue;
    const int there = distances[std::size_t(index(n))];
    if (there < 0 || there > lowest || there == here) continue;
    if (there < lowest || s == facing) best = n, lowest = there;
  }
  return best;
}

} // namespace zen
