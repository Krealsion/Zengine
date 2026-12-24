#pragma once

// The day and the time where the player is, for a calendar, a greeting, or a snowfall in December.
//
//   const auto today = std::chrono::floor<std::chrono::days>(wall_clock.here());
//   root.add<Text>([this] { return std::format("{:%H:%M}", wall_clock.here()); });
//
// Every state has it as `wall_clock`. A game does not ask the machine: it is told, among what the
// player did, in the step it is about to make. So a run that is done again sees the same times, a
// test says what time it is, and a game that can ask nothing of the machine it runs on, as one in
// Loom's box, has it too. It is in minutes, and has no name of a place in it, since a game may be
// somebody else's.

#include <zengine/keep.hpp>

#include <chrono>
#include <cstdint>

namespace zen {

class WallClock {
public:
  using minutes = std::chrono::minutes;

  /// Whether the game was told the time. Where nobody tells it, everything below is the first
  /// minute of 1970.
  bool known() const { return _known; }
  /// The day and the minute where the player is, as a clock on the wall there says it. It leaps when
  /// summer time begins, goes back when that ends, and either when somebody sets the machine's clock.
  std::chrono::local_time<minutes> here() const {
    return std::chrono::local_time<minutes>(minutes(_utc + _ahead));
  }
  /// The same minute in UTC, which knows no summer time.
  std::chrono::sys_time<minutes> utc() const { return std::chrono::sys_time<minutes>(minutes(_utc)); }
  /// How far `here` is ahead of UTC now.
  minutes ahead() const { return minutes(_ahead); }

  bool operator==(const WallClock&) const = default;

private:
  friend class StageCore;
  /// Be told. A minute that is in no year from 1 to 9999, or an offset no place has, is no news.
  void say(std::int64_t utc, double ahead) {
    constexpr std::int64_t first = -1035591840, last = 4223370239; // 0001-01-02 to 9999-12-30
    if (utc < first || utc > last || !(ahead >= -24 * 60 && ahead <= 24 * 60)) return;
    _known = true, _utc = utc, _ahead = std::int64_t(ahead);
  }
  bool _known = false;
  std::int64_t _utc = 0, _ahead = 0; // minutes
  ZEN_KEEP(_known, _utc, _ahead);
};

} // namespace zen
