#pragma once

// What the game and the riddler say to each other. Both include this header, and neither knows
// more of the other than this.

#include <zen/weave/weave.hpp>

#include <cstdint>
#include <string>

/// To the riddler: ask me something.
struct NextRiddle {
  std::int64_t after = 0; ///< the number of the last one, 0 before the first
  ZEN_SHAPE(NextRiddle, 1, ZEN_FIELDS(after));
};

/// Back to whoever asked.
struct Riddle {
  std::int64_t number = 0;
  std::string words;
  std::string answer;
  ZEN_SHAPE(Riddle, 1, ZEN_FIELDS(number, words, answer));
};
