#pragma once

#include <zen/switchboard/switchboard.hpp>

namespace zen {

/// What each game's program knows about itself.
struct Built {
  const char* name;
  loom::WeaveId (*game)(loom::Switchboard&); ///< the game, when its code is in the program
  const char* weaves; ///< "<library>|<role>;...", beside such a program
};

int player_main(int argc, char** argv, const Built& built);

} // namespace zen
