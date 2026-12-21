// What a game's own tests look like: include it, and play it.

#include "pong.cpp"

#include <zengine/rehearsal.hpp>

ZEN_TEST("a match is played to its end, and the longest rally is remembered") {
  Rehearsal<Menu> game;
  game.click("Against the machine");
  for (int i = 0; i < 200 && !game.state<Over>(); ++i) game.run(1); // nobody at the left paddle
  ZEN_CHECK(game.sees("The machine wins"));
  ZEN_CHECK_SAME(game.trouble(), "");
  const int rally = game.state<Over>()->rally;

  game.click("Again");
  game.run(0.5);
  ZEN_CHECK(game.state<Pong>() != nullptr);
  ZEN_CHECK_SAME(game.state<Pong>()->right_score, 0);

  game.press(Key::Escape);
  game.click("To the menu");
  ZEN_CHECK_SAME(game.states(), 1);
  ZEN_CHECK_SAME(game.state<Menu>()->best, rally);
}

ZEN_TEST("the ball goes back from a paddle, faster") {
  Rehearsal<Menu> game;
  game.click("Two players");
  game.run(1); // served
  Pong& pong = *game.state<Pong>();
  pong.ball = {200, 270}, pong.speed = {-400, 0};
  game.run(0.6);
  ZEN_CHECK(pong.speed.x > 400);
  ZEN_CHECK_SAME(pong.rally, 1);
  ZEN_CHECK(!game.sounds().empty());
}

ZEN_TEST("the game stands still while it is paused") {
  Rehearsal<Menu> game;
  game.click("Two players");
  game.run(1.5);
  const Pong& pong = *game.state<Pong>();
  game.press(Key::Escape);
  ZEN_CHECK(game.sees("Paused"));
  const Vector2 ball = pong.ball;
  game.run(3);
  ZEN_CHECK(pong.ball == ball);
  game.press(Key::Escape);
  ZEN_CHECK(!game.sees("Paused"));
  game.run(0.1);
  ZEN_CHECK(pong.ball != ball);
}
