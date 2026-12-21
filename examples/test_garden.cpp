#include "garden.cpp"

#include <zengine/rehearsal.hpp>

ZEN_TEST("a save brings the garden back, and what is remembered stays") {
  Rehearsal<Garden> game;
  game.click(Vector2{200, 400});
  ZEN_CHECK_SAME(game.state<Garden>()->plants.size(), 2u);
  game.click("Save");

  game.click(Vector2{300, 400});
  game.click(Vector2{400, 400});
  ZEN_CHECK_SAME(game.state<Garden>()->plants.size(), 4u);

  game.run(2.1); // what is to be remembered is noted every two seconds
  game.click("Load");
  // The state was made again to load the save, so it is asked for again.
  ZEN_CHECK_SAME(game.state<Garden>()->plants.size(), 2u);
  ZEN_CHECK_SAME(game.state<Garden>()->most, 4);
}

ZEN_TEST("the garden goes on in new code, and does not start again") {
  Rehearsal<Garden> game;
  game.run(9); // two seeds fell
  ZEN_CHECK_SAME(game.state<Garden>()->plants.size(), 3u);
  const Kept before = game.kept();
  game.reload();
  ZEN_CHECK(game.kept() == before);
}

ZEN_TEST("a garden taken back goes the same way again") {
  Rehearsal<Garden> game;
  game.run(1);
  const std::string then = game.snapshot();
  game.run(10);
  const std::string once = game.snapshot();
  game.recall(then);
  game.run(10);
  ZEN_CHECK(game.snapshot() == once); // the seeds fell in the same places
}
