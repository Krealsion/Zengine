#pragma once

// What the machine's clock says, for a game, which does not ask it (zengine/wall_clock.hpp).
// Whoever steps a game has one of these for it, and puts its news among the events of the step it
// is about to send:
//
//   clock.tell(step.events);
//
// There is news when the minute is another than the game was last told: the time went on, the
// machine woke from a night's sleep, or its clock or its zone was set. A game at rest takes an
// update for it, one a minute, so that what shows the time or the day can rest as well.

#include <zengine/messages.hpp>

#include <optional>
#include <string_view>
#include <vector>

namespace zen {

/// A minute, counted from 1970 in UTC, and how many minutes the player's own time is ahead of that.
struct ClockSays {
  std::int64_t minute = 0, ahead = 0;
  bool operator==(const ClockSays&) const = default;
};
/// The machine's clock, and its zone as it is set now.
ClockSays machine_clock();

/// A clock that is set to say this at first, for a test or a picture.
struct ClockSet {
  ClockSays says;
  double seconds = 0; ///< into that minute
};
/// "2026-12-31 23:58", as a clock on the wall says it. ":59" after it is the second, and "+01:00"
/// how far it is ahead of UTC. Nothing when it is no such time.
std::optional<ClockSet> read_clock(std::string_view words);

class ClockTeller {
public:
  /// The machine's clock, or one that was set.
  explicit ClockTeller(std::optional<ClockSet> set = {}) : _set(set) {}
  // `gone` below is how many seconds a clock that was set has run since; the machine's knows.
  /// Whether the minute is another than the game was last told.
  bool news(double gone = 0) const { return !_told || minute(gone) != _told->minute; }
  /// Add what the clock says to these events, when it is news.
  void tell(std::vector<msg::InputEvent>& events, double gone = 0);
  /// The game knows no more what it was told: it was made anew, or is as it was a while ago.
  void again() { _told.reset(); }
  /// Until the next minute.
  double seconds_left(double gone = 0) const;

private:
  std::int64_t minute(double gone) const;
  std::optional<ClockSet> _set;
  std::optional<ClockSays> _told;
};

} // namespace zen
