#include "clock.hpp"

#include <zengine/input.hpp>

#include <SDL3/SDL.h>

#include <chrono>
#include <cmath>

namespace zen {

namespace {
constexpr std::int64_t nanoseconds = 60'000'000'000; // in a minute

SDL_Time now_ns() {
  SDL_Time now = 0;
  SDL_GetCurrentTime(&now);
  return now;
}
std::int64_t minute_of(SDL_Time t) { return t / nanoseconds - (t % nanoseconds < 0 ? 1 : 0); }
} // namespace

ClockSays machine_clock() {
  ClockSays says{minute_of(now_ns()), 0};
  // Asked of the whole minute: SDL takes the offset from two times that are cut to milliseconds.
  SDL_DateTime here;
  if (SDL_TimeToDateTime(says.minute * nanoseconds, &here, true)) says.ahead = here.utc_offset / 60;
  return says;
}

std::optional<ClockSet> read_clock(std::string_view words) {
  using namespace std::chrono;
  const auto one_of = [&](std::string_view these) -> char {
    if (words.empty() || !these.contains(words.front())) return 0;
    const char c = words.front();
    words.remove_prefix(1);
    return c;
  };
  bool all = true;
  const auto digits = [&](std::size_t many) {
    int n = 0;
    for (std::size_t i = 0; i < many; ++i) {
      const char c = one_of("0123456789");
      all = all && c != 0;
      n = n * 10 + (c ? c - '0' : 0);
    }
    return n;
  };
  const auto then = [&](std::string_view these) { all = all && one_of(these) != 0; };

  const int y = digits(4);
  then("-");
  const int m = digits(2);
  then("-");
  const int d = digits(2);
  then(" T");
  const int hour = digits(2);
  then(":");
  const int minute = digits(2);
  const int second = one_of(":") ? digits(2) : 0;
  const year_month_day day{year(y), month(unsigned(m)), std::chrono::day(unsigned(d))};
  if (!all || y < 1 || !day.ok() || hour > 23 || minute > 59 || second > 59) return {};
  ClockSays says;
  if (const char sign = one_of("+-")) {
    const int hours = digits(2);
    then(":");
    const int minutes = digits(2);
    if (!all || hours > 14 || minutes > 59) return {};
    says.ahead = (sign == '-' ? -1 : 1) * (hours * 60 + minutes);
  } else {
    (void)one_of("Z");
  }
  if (!words.empty()) return {};
  says.minute = std::int64_t(sys_days(day).time_since_epoch().count()) * 24 * 60 + hour * 60 + minute - says.ahead;
  return ClockSet{says, double(second)};
}

std::int64_t ClockTeller::minute(double gone) const {
  return _set ? _set->says.minute + std::int64_t(std::floor((_set->seconds + gone) / 60)) : minute_of(now_ns());
}

double ClockTeller::seconds_left(double gone) const {
  const double in = _set ? _set->seconds + gone : double(now_ns() % nanoseconds) / 1e9;
  return 60 - std::fmod(in, 60);
}

void ClockTeller::tell(std::vector<msg::InputEvent>& events, double gone) {
  if (!news(gone)) return;
  _told = _set ? ClockSays{minute(gone), _set->says.ahead} : machine_clock();
  events.push_back({std::int64_t(Event::Kind::Clock), _told->minute, double(_told->ahead), 0, ""});
}

} // namespace zen
