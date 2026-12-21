#pragma once

// Sound. `play("hit.wav")` plays a file from the game's assets; `play(Tone{...})` plays one made
// from a few numbers, for when there is no file yet and the game wants to be felt anyway.

#include <string>

namespace zen {

/// A sound that needs no file: a wave sliding from one pitch to another.
struct Tone {
  enum class Wave { Square, Sine, Triangle, Saw, Noise };
  double from = 440;     ///< pitch at the start, in hertz
  double to = 0;         ///< pitch at the end; 0 stays where it started
  double seconds = 0.1;
  Wave wave = Wave::Square;
  double volume = 1;
};

/// How a file is played.
struct Playing {
  double volume = 1;
  double pitch = 1;    ///< 2 is an octave up, and twice as fast
  double side = 0;     ///< -1 all left, 1 all right
  bool loops = false;
  std::string channel; ///< with a name, it takes the place of what plays there: for music
};

} // namespace zen
