// The game, played without a window.

#include "game.cpp"

#include <zengine/rehearsal.hpp>

ZEN_TEST("the ball bounces") {
  Rehearsal<MyGame> game;
  game.run(3);
  ZEN_CHECK(game.state<MyGame>()->bounces > 1);
  ZEN_CHECK(game.sees("Bounces: "));
  game.click("Start over");
  ZEN_CHECK_SAME(game.state<MyGame>()->bounces, 0);
}
