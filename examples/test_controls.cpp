#include "controls.cpp"

#include <zengine/rehearsal.hpp>

ZEN_TEST("a direction held moves it, and tapped twice makes it dash") {
  Rehearsal<Controls> game;
  const Controls& c = *game.state<Controls>();
  game.hold(Key::D);
  game.run(0.5);
  game.release(Key::D);
  const double walked = c.at.x - 400;
  ZEN_CHECK_NEAR(walked, 130, 10);

  game.run(1);
  const double before = c.at.x;
  game.press(Key::D);
  game.hold(Key::D);
  game.run(0.5);
  ZEN_CHECK(c.at.x - before > walked + 50);
}

ZEN_TEST("a key held longer lets go of a bigger burst") {
  Rehearsal<Controls> game;
  const Controls& c = *game.state<Controls>();
  game.press(Key::E);
  const std::size_t few = c.shots.size();
  game.run(3); // they fly off
  ZEN_CHECK_SAME(c.shots.size(), 0u);
  game.hold(Key::E);
  game.run(1.5);
  game.release(Key::E);
  ZEN_CHECK_SAME(c.shots.size(), 20u);
  ZEN_CHECK(few < 6);
}

ZEN_TEST("a click shoots where the mouse is, and a click on a button does not") {
  Rehearsal<Controls> game;
  const Controls& c = *game.state<Controls>();
  game.click("Shield (hold): Space");
  ZEN_CHECK_SAME(c.shots.size(), 0u);
  ZEN_CHECK(game.sees("press a key"));
  game.press(Key::Q);
  ZEN_CHECK(game.sees("Shield (hold): Q"));

  game.hold(Key::Q);
  ZEN_CHECK(c.shielded());
  game.click(Vector2{700, 300});
  ZEN_CHECK_SAME(c.shots.size(), 1u);
  ZEN_CHECK(c.shots.at(0).speed.x > 0 && c.shots.at(0).speed.y == 0);
}
