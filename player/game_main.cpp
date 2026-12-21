// The whole of a game's program: everything else is in the player, or in the game's own code.

#include "main.hpp"

#if defined(ZENGINE_BUILT_IN)
loom::WeaveId zen_mount_game(loom::Switchboard& bus);
#define ZENGINE_THE_GAME &zen_mount_game
#else
#define ZENGINE_THE_GAME nullptr
#endif

#if !defined(ZENGINE_WEAVES)
#define ZENGINE_WEAVES ""
#endif

int main(int argc, char** argv) {
  return zen::player_main(argc, argv, {ZENGINE_GAME_NAME, ZENGINE_THE_GAME, ZENGINE_WEAVES});
}
