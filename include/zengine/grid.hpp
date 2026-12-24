#pragma once

// Square tiles laid on a plane, how far each is from a goal, and the next step there.
//
//     Grid board{.cols = 16, .rows = 10, .at = {24, 60}, .tile = 56};
//     if (const auto cell = board.cell_at(input.mouse())) build(*cell);
//     way_out = board.distances_to(exit, [&](Cell c) { return wall_at(c); }); // when a wall changes
//     if (const auto next = board.downhill(way_out, here)) go(board.center(*next)); // each step
//
// Everybody who walks to one goal shares one look at the board, however many they are. Tiles have
// four neighbours, and nobody walks from corner to corner. Which of two ways as long is taken is
// always the same, on every system.
//
// <zengine.hpp> leaves this one out, as a game may well have a Cell and a Grid of its own.

#include <zengine/keep.hpp>
#include <zengine/types.hpp>

#include <functional>
#include <optional>
#include <vector>

namespace zen {

/// A tile by its column and its row, both from 0.
struct Cell {
  int col = 0, row = 0;
  constexpr bool operator==(const Cell&) const = default;
  ZEN_KEEP(col, row);
};

/// `cols` by `rows` tiles, each `tile` wide and high, the top left corner of the first at `at`.
struct Grid {
  int cols = 0, rows = 0;
  Vector2 at;
  double tile = 1;

  constexpr bool inside(Cell c) const {
    return c.col >= 0 && c.row >= 0 && c.col < cols && c.row < rows;
  }
  /// The tile under a point, or nothing beside the grid.
  std::optional<Cell> cell_at(Vector2 point) const;
  constexpr Rectangle box(Cell c) const {
    return {at.x + c.col * tile, at.y + c.row * tile, tile, tile};
  }
  constexpr Vector2 center(Cell c) const { return box(c).center(); }

  /// Tiles counted row by row, for a list with one entry for each, as the two below give.
  constexpr int count() const { return cols * rows; }
  constexpr int index(Cell c) const { return c.row * cols + c.col; }
  constexpr Cell cell(int index) const { return {index % cols, index / cols}; }

  /// How many steps each tile is from `goal`, by `index`; -1 where there is no way. `blocked` says
  /// where nobody can walk. The goal is 0 even when it is blocked, so a way may end in it.
  std::vector<int> distances_to(Cell goal, const std::function<bool(Cell)>& blocked = {}) const;

  /// The same where one tile is harder to cross than another. `cost` says what stepping into a tile
  /// costs: 1 for open ground, more for ground they would rather go round, and less than 1 where
  /// nobody can walk. What a tile has here is the sum along its cheapest way, its own cost included
  /// and the goal's not. With every cost 1 it is `distances_to`.
  std::vector<int> costs_to(Cell goal, const std::function<int(Cell)>& cost) const;

  /// Where to step from `from`: the neighbour nearest the goal, by what one of the two above gave.
  /// Nothing at the goal, and where there is no way to it. Of neighbours as near it is the one that
  /// `facing` leads to, {1, 0} for right, so that whoever walks goes straight on where they can;
  /// otherwise the first of right, down, left and up.
  std::optional<Cell> downhill(const std::vector<int>& distances, Cell from,
                               Cell facing = {}) const;
};

} // namespace zen
