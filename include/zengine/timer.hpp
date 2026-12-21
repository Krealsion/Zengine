#pragma once

// Time, counted in a game's own seconds. A timer stops when the game is paused, goes back when it
// is rewound, and is kept by ZEN_KEEP like a number.
//
//   zen::Timer spawn{2.0};
//   ...
//   if (spawn.every(dt)) foes.push_back(new_foe());

#include <zengine/keep.hpp>

#include <algorithm>
#include <cmath>

namespace zen {

class Timer {
public:
  Timer() = default;
  explicit Timer(double seconds) : _length(seconds) {}

  /// Count `dt` more. True in the one frame that reaches the end; then it stays done. A timer of no
  /// length is done from the start, so this is never true of it.
  bool tick(double dt) {
    if (_paused || done()) return false;
    _passed += dt;
    return done();
  }
  /// Count `dt` more, beginning again at each end reached. Says how many ends that was: one now
  /// and then, none in between, and more than one only when `dt` is longer than the timer.
  int every(double dt) {
    if (_paused || _length <= 0) return 0;
    _passed += dt;
    const double ends = std::floor(_passed / _length);
    _passed -= ends * _length;
    return int(ends);
  }

  bool done() const { return _passed >= _length; }
  void restart() { _passed = 0; }
  void restart(double seconds) {
    _length = seconds;
    _passed = 0;
  }
  /// Be done now.
  void finish() { _passed = _length; }
  void pause() { _paused = true; }
  void resume() { _paused = false; }
  bool paused() const { return _paused; }

  double length() const { return _length; }
  double passed() const { return _passed; }
  double left() const { return std::max(0.0, _length - _passed); }
  /// How far along it is, 0 to 1.
  double progress() const {
    return _length > 0 ? std::clamp(_passed / _length, 0.0, 1.0) : 1.0;
  }

  ZEN_KEEP(_length, _passed, _paused);

private:
  double _length = 0;
  double _passed = 0;
  bool _paused = false;
};

/// Shapes for a movement that takes `t` from 0 to 1. Pair them with a Timer's progress:
/// `lerp(from, to, ease::out(timer.progress()))`.
namespace ease {
inline double in(double t) { return t * t * t; }
inline double out(double t) { return 1 - in(1 - t); }
inline double in_out(double t) { return t < 0.5 ? 4 * in(t) : 1 - 4 * in(1 - t); }
/// Past the end a little, and back.
inline double back(double t) {
  const double u = t - 1;
  return 1 + 2.7 * u * u * u + 1.7 * u * u;
}
inline double bounce(double t) {
  if (t < 1 / 2.75) return 7.5625 * t * t;
  if (t < 2 / 2.75) return t -= 1.5 / 2.75, 7.5625 * t * t + 0.75;
  if (t < 2.5 / 2.75) return t -= 2.25 / 2.75, 7.5625 * t * t + 0.9375;
  return t -= 2.625 / 2.75, 7.5625 * t * t + 0.984375;
}
/// There and back again: 0 at both ends, 1 in the middle.
inline double pulse(double t) { return std::sin(std::clamp(t, 0.0, 1.0) * 3.14159265358979); }
} // namespace ease

} // namespace zen
