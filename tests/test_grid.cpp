// Tiles, how far each is from a goal, and the steps there, against answers worked out by hand.

#include <zengine/grid.hpp>
#include <zengine/rehearsal.hpp>

#include <string>

using namespace zen;

namespace {
/// Every tile stepped on from `from` to the goal, itself first.
std::string walked(const Grid& g, const std::vector<int>& far, Cell from) {
  std::string out;
  Cell facing;
  for (std::optional<Cell> at = from; at; at = g.downhill(far, from, facing)) {
    out += (out.empty() ? "" : " ") + std::to_string(at->col) + "," + std::to_string(at->row);
    if (*at != from) facing = {at->col - from.col, at->row - from.row};
    from = *at;
  }
  return out;
}
} // namespace

ZEN_TEST("a grid knows the tile under a point, its box and its middle") {
  const Grid g{.cols = 4, .rows = 3, .at = {10, 20}, .tile = 10};
  ZEN_CHECK(g.cell_at({10, 20}) == Cell(0, 0) && g.cell_at({19.99, 29.99}) == Cell(0, 0));
  ZEN_CHECK(g.cell_at({20, 20}) == Cell(1, 0) && g.cell_at({49.9, 49.9}) == Cell(3, 2));
  ZEN_CHECK(!g.cell_at({50, 25}) && !g.cell_at({9.9, 25}) && !g.cell_at({15, 50}));
  ZEN_CHECK(!g.cell_at({1e300, 25}) && !g.cell_at({-1e300, 25}) && !Grid{}.cell_at({0, 0}));
  ZEN_CHECK(!Grid({.cols = 2, .rows = 2, .tile = 0}).cell_at({0, 0}));
  ZEN_CHECK(g.box({1, 2}) == Rectangle(20, 40, 10, 10) && g.center({1, 2}) == Vector2(25, 45));
  ZEN_CHECK(g.index({3, 2}) == 11 && g.cell(11) == Cell(3, 2) && g.count() == 12);
}

ZEN_TEST("the shortest way goes straight on where it can, and through the gap in a wall") {
  const Grid g{.cols = 4, .rows = 3};
  ZEN_CHECK_SAME(walked(g, g.distances_to({3, 2}), {0, 0}), "0,0 1,0 2,0 3,0 3,1 3,2");
  //   . # G .
  //   . # . .
  //   . . . .
  const auto wall = [](Cell c) { return c.col == 1 && c.row < 2; };
  const auto far = g.distances_to({2, 0}, wall);
  ZEN_CHECK_SAME(walked(g, far, {0, 0}), "0,0 0,1 0,2 1,2 2,2 2,1 2,0");
  ZEN_CHECK_SAME(far[std::size_t(g.index({0, 0}))], 6);
  ZEN_CHECK_SAME(far[std::size_t(g.index({1, 0}))], -1);
}

ZEN_TEST("who is cut off, off the grid or at the goal has no next step; a blocked goal has a way") {
  const Grid g{.cols = 4, .rows = 3};
  const auto closed = [](Cell c) { return c.col == 1; };
  ZEN_CHECK(!g.downhill(g.distances_to({3, 0}, closed), {0, 0}));
  const auto open = g.distances_to({3, 0});
  ZEN_CHECK(!g.downhill(open, {3, 0}) && !g.downhill(open, {9, 9}));
  ZEN_CHECK(!g.downhill({0, 1}, {0, 0})); // what another grid gave
  ZEN_CHECK_SAME(walked(g, g.distances_to({1, 0}, closed), {0, 0}), "0,0 1,0");
  ZEN_CHECK(g.distances_to({9, 0}) == std::vector<int>(12, -1));
}

ZEN_TEST("of two steps as good it takes the one that faces the way it goes") {
  const Grid g{.cols = 5, .rows = 5};
  const auto far = g.distances_to({4, 4});
  ZEN_CHECK(g.downhill(far, {0, 0}) == Cell(1, 0));
  ZEN_CHECK(g.downhill(far, {0, 0}, {0, 1}) == Cell(0, 1));
  ZEN_CHECK(g.downhill(far, {4, 0}, {1, 0}) == Cell(4, 1)); // the only one that is nearer
}

ZEN_TEST("walkers go round what is hard to cross, when that is the cheaper way") {
  const Grid g{.cols = 5, .rows = 3};
  const Cell goal{4, 1}, tar{2, 1};
  const auto far = g.costs_to(goal, [&](Cell c) { return c == tar ? 9 : 1; });
  ZEN_CHECK_SAME(far[std::size_t(g.index({1, 1}))], 5); // itself, then up, right, right and down
  ZEN_CHECK_SAME(far[std::size_t(g.index(tar))], 10);
  ZEN_CHECK(walked(g, far, {0, 1}).find("2,1") == std::string::npos);
  ZEN_CHECK(g.downhill(far, tar) == Cell(3, 1)); // out of it, though that is not one less
  const auto thin = g.costs_to(goal, [&](Cell c) { return c == tar ? 2 : 1; });
  ZEN_CHECK_SAME(walked(g, thin, {0, 1}), "0,1 1,1 2,1 3,1 4,1");
  const auto walled = g.costs_to(goal, [](Cell c) { return c.col == 2 ? 0 : 1; });
  ZEN_CHECK_SAME(walled[std::size_t(g.index({0, 1}))], -1);
  ZEN_CHECK(g.costs_to(goal, [](Cell) { return 1; }) == g.distances_to(goal));
}
