#pragma once

// Luck that can be replayed. Every state shares the game's one Random, as `random`, and where it
// has got to is kept with the rest of the game: a rewound game rolls the same dice again.
//
// Draw once in a statement, or in curly brackets: `Vector2{random.unit(), random.unit()}`. Which of
// two draws in round brackets comes first is each compiler's own affair, and a game that is built
// for another system, or for Loom's box, would go another way from the same seed.

#include <zengine/keep.hpp>
#include <zengine/types.hpp>

#include <cstdint>
#include <utility>
#include <vector>

namespace zen {

class Random {
public:
  Random() = default;
  explicit Random(std::uint64_t seed) : _at(seed) {}

  /// The next 64 bits (SplitMix64).
  std::uint64_t next() {
    std::uint64_t z = (_at += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
  }

  /// From 0 up to 1, 0 included and 1 not.
  double unit() { return double(next() >> 11) * 0x1p-53; }
  /// Anywhere between the two.
  double between(double low, double high) { return low + (high - low) * unit(); }
  /// A whole number from `low` to `high`, both included.
  int whole(int low, int high) {
    if (high < low) std::swap(low, high);
    return low + int(next() % (std::uint64_t(std::int64_t(high) - low) + 1));
  }
  /// True this much of the time: 0 never, 1 always.
  bool chance(double of_one) { return unit() < of_one; }
  /// One long, pointing anywhere.
  Vector2 direction() { return Vector2::from_angle(between(0, 2 * pi)); }
  /// A point anywhere in the box.
  Vector2 inside(const Rectangle& box) {
    const double x = between(box.left(), box.right());
    return {x, between(box.top(), box.bottom())};
  }

  /// One of a vector's elements. The vector must not be empty.
  template <class T>
  T& pick(std::vector<T>& from) { return from[std::size_t(next() % from.size())]; }
  template <class T>
  const T& pick(const std::vector<T>& from) { return from[std::size_t(next() % from.size())]; }
  template <class T>
  void shuffle(std::vector<T>& these) {
    for (std::size_t i = these.size(); i > 1; --i)
      std::swap(these[i - 1], these[std::size_t(next() % i)]);
  }

  ZEN_KEEP(_at);

private:
  std::uint64_t _at = 0;
};

} // namespace zen
