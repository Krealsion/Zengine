// What the pages show, compiled and played. The examples are cut out of them by CMake.

#include <zengine/rehearsal.hpp>

namespace readme {
#include "examples/readme_0.inc"
}

namespace guide {
using namespace zen;
#include "examples/guide_1.inc" // the pause screen, which the first one pushes
#include "examples/guide_0.inc"
struct Wished {
#include "examples/guide_2.inc"
};
struct Ways : GameState { // a state saying how its window stands, as it runs
  void ask() {
#include "examples/guide_3.inc"
  }
};
#include "examples/guide_4.inc"
#include "examples/guide_5.inc"
#include "examples/guide_6.inc"
#include "examples/guide_7.inc"
#include "examples/guide_8.inc"
#include "examples/guide_9.inc"

class Both : public GameState {
public:
  double value = 0.5;
  std::string answer;
  Both() {
    root.add<Gauge>(&value).name("gauge");
    hear<Answer>([this](const Answer& a) { answer = a.words; });
  }
  void update(double) override { if (input.pressed(Key::Q)) tell("riddler", Riddle{3}); }
  void draw(Graphics& g) override { draw_ship(g, {300, 300}, 1); }
};
} // namespace guide

using namespace zen;

ZEN_TEST("the game in the readme bounces, and quits") {
  Rehearsal<readme::Game> game;
  game.run(5);
  ZEN_CHECK(game.state<readme::Game>()->bounces > 0);
  game.click("Quit");
  ZEN_CHECK(game.over());
}

ZEN_TEST("the guide's states") {
  Rehearsal<guide::Play> game;
  game.press(Key::N);
  ZEN_CHECK_SAME(game.state<guide::Play>()->level, 2);
  game.press(Key::Escape);
  ZEN_CHECK(game.sees("Paused"));
  game.click("Go on");
  ZEN_CHECK(!game.sees("Paused"));
}

ZEN_TEST("the guide's shop") {
  Rehearsal<guide::Shop> game;
  game.run(0.1);
  ZEN_CHECK(game.sees("Ada has 50 gold"));
  ZEN_CHECK(game.sees("a key"));
  for (int i = 0; i < 3; ++i) game.click("Sword, 20");
  ZEN_CHECK(game.sees("2 swords"));
  ZEN_CHECK_SAME(game.state<guide::Shop>()->gold, 10);
}

ZEN_TEST("the guide's duck, component, drawing and messages") {
  Rehearsal<guide::Duck> duck;
  duck.run(5);
  ZEN_CHECK_SAME(duck.state<guide::Duck>()->quacks, 2);

  Rehearsal<guide::Both, Hears<guide::Answer>, Says<guide::Riddle>> both;
  both.press(Key::Q);
  both.hears(guide::Answer{"a river"});
  ZEN_CHECK_SAME(both.state<guide::Both>()->answer, "a river");
  ZEN_CHECK_SAME(both.trouble(), "");
  ZEN_CHECK(guide::Wished::window().height == 540);
}
