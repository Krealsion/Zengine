#pragma once

// A game hears the player, and other weaves. What else it waits for, an answer over a network or
// what a program it started writes, comes on a thread of its own, and a game at rest would not look
// for it. That thread says so here.

#include <memory>

namespace zen {

namespace detail {
class Bell;
} // namespace detail

/// Wakes the game that made it (GameState::waker). It may be copied, called from any thread, and
/// kept longer than the game.
class Waker {
public:
  Waker() = default; ///< wakes nothing
  /// Something is there: the game takes an update soon, also when it rests. While its window is put
  /// away or it is paused it is not updated, and takes that update when it goes on. However often
  /// this is called before then, it is one update, so look there for all that has come.
  void wake() const noexcept;

private:
  friend class StageCore;
  explicit Waker(std::shared_ptr<detail::Bell> bell) : _bell(std::move(bell)) {}
  std::shared_ptr<detail::Bell> _bell;
};

} // namespace zen
