// What the pages show, compiled and played. The examples are cut out of them by CMake, and numbered
// in the order they stand on their page.

#include <zengine/grid.hpp>
#include <zengine/rehearsal.hpp>

namespace readme {
#include "examples/readme_0.inc"
}

namespace making {
using namespace zen;
#include "examples/making_1.inc" // the pause screen, which the first one pushes
#include "examples/making_0.inc"
struct Wished {
#include "examples/making_2.inc"
};
struct Ways : GameState { // a state saying how its window stands, as it runs
  void ask() {
#include "examples/making_3.inc"
  }
  void update(double) override {
    if (input.pressed(Key::W)) ask();
  }
};
#include "examples/making_4.inc"
#include "examples/making_5.inc"
#include "examples/making_6.inc"
} // namespace making

namespace screens {
using namespace zen;
#include "examples/screens_0.inc"
#include "examples/screens_1.inc"
#include "examples/screens_2.inc"
#include "examples/screens_3.inc"
#include "examples/screens_4.inc"
} // namespace screens

namespace input {
using namespace zen;
#include "examples/input_0.inc"
#include "examples/input_1.inc"
#include "examples/input_2.inc"
} // namespace input

namespace keeping {
using namespace zen;
#include "examples/keeping_0.inc"
#include "examples/keeping_1.inc"
#include "examples/keeping_2.inc"
} // namespace keeping

// The tests the testing guide shows are tests here too. Each is in a namespace of its own, since a
// test is named by the line it is on.
namespace testing_0 {
using namespace keeping;
#include "examples/testing_0.inc"
} // namespace testing_0
namespace testing_1 {
using namespace keeping;
#include "examples/testing_1.inc"
} // namespace testing_1

namespace reference {
using namespace zen;
#include "examples/state_0.inc"
#include "examples/components_0.inc"
#include "examples/kept_0.inc"
#include "examples/values_0.inc"
} // namespace reference

using namespace zen;

namespace {

/// The guide's messages, its drawing and its components, in one state.
class Together : public GameState {
public:
  double value = 0.5;
  bool on = false;
  std::string answer;

  Together() {
    root.add<screens::Gauge>(&value);
    root.add<reference::Switch>(&on).name("switch");
    hear<making::Answer>([this](const making::Answer& a) { answer = a.words; });
  }
  void update(double) override {
    if (input.pressed(Key::Q)) tell("riddler", making::Riddle{3});
  }
  void draw(Graphics& g) override { making::draw_ship(g, {300, 300}, 1); }
  Rectangle where(const char* name) { return root.find(name)->box(); }
};

} // namespace

ZEN_TEST("the game on the front page bounces, and quits") {
  Rehearsal<readme::Game> game;
  game.run(5);
  ZEN_CHECK(game.state<readme::Game>()->bounces > 0);
  game.click("Quit");
  ZEN_CHECK(game.over());
}

ZEN_TEST("the guide's states follow one another") {
  Rehearsal<making::Play> game;
  ZEN_CHECK(game.sees("Level 1"));
  game.press(Key::N);
  ZEN_CHECK_SAME(game.state<making::Play>()->level, 2);
  game.press(Key::Escape);
  ZEN_CHECK(game.sees("Paused") && game.sees("Level 2"));
  game.click("Go on");
  ZEN_CHECK(!game.sees("Paused"));
  ZEN_CHECK_SAME(making::Wished::window().height, 540);
}

ZEN_TEST("the guide's window stands where it was asked to") {
  Rehearsal<making::Ways> game;
  game.press(Key::W);
  ZEN_CHECK(game.window_ways().on_top && game.window_ways().hide);
  ZEN_CHECK_SAME(game.window_ways().place, "top-right");
}

ZEN_TEST("the guide's duck quacks every two seconds") {
  Rehearsal<making::Duck> game;
  game.run(5);
  ZEN_CHECK_SAME(game.state<making::Duck>()->quacks, 2);
  ZEN_CHECK_SAME(game.sounds().size(), 2u);
}

ZEN_TEST("the guide's shop sells swords") {
  Rehearsal<screens::Shop> game;
  ZEN_CHECK(game.sees("Ada has 50 gold"));
  ZEN_CHECK(game.sees("a key"));
  for (int i = 0; i < 3; ++i) game.click("Sword, 20");
  ZEN_CHECK(game.sees("2 swords"));
  ZEN_CHECK_SAME(game.state<screens::Shop>()->gold, 10);
}

ZEN_TEST("the guide's row, menu and long list are drawn") {
  Rehearsal<screens::Tools> tools;
  ZEN_CHECK(tools.sees("Cut") && tools.sees("Paste"));
  double cut = 0, paste = 0;
  for (const Mark& m : tools.marks()) {
    if (m.text == "Cut") cut = m.covers().y;
    if (m.text == "Paste") paste = m.covers().y;
  }
  ZEN_CHECK_SAME(cut, paste); // side by side, in a window that wide

  Rehearsal<screens::Menu> menu;
  menu.press(Key::Down); // from Play, which has the keyboard from the start
  menu.press(Key::Enter);
  ZEN_CHECK(menu.over());

  Rehearsal<screens::Library> library;
  library.step();
  ZEN_CHECK(library.sees("Book 1\n") && !library.sees("Book 100\n"));
}

ZEN_TEST("the guide's runner runs, jumps and shoots") {
  Rehearsal<input::Runner> game;
  game.hold(Key::Right);
  game.run(1);
  game.release(Key::Right);
  ZEN_CHECK_NEAR(game.state<input::Runner>()->at.x, 300, 10);
  game.press(Key::Space);
  ZEN_CHECK(game.state<input::Runner>()->height > 0);
  game.run(1);
  ZEN_CHECK_SAME(game.state<input::Runner>()->height, 0.0);
  game.click(Vector2{400, 100});
  ZEN_CHECK_SAME(game.state<input::Runner>()->shots, 1);
}

ZEN_TEST("the guide's archer draws for half a second") {
  Rehearsal<input::Archer> game;
  game.hold(Key::Space);
  game.run(0.5);
  game.release(Key::Space);
  ZEN_CHECK_NEAR(game.state<input::Archer>()->strength, 0.5, 0.05);
}

ZEN_TEST("the guide's player chooses another key to jump with") {
  Rehearsal<input::Rebind> game;
  game.click("Jump: Space");
  ZEN_CHECK(game.sees("Press a key"));
  game.press(Key::J);
  ZEN_CHECK(game.sees("Jump: J"));
  ZEN_CHECK_SAME(game.state<input::Rebind>()->jumps, 0);
  game.press(Key::J);
  ZEN_CHECK_SAME(game.state<input::Rebind>()->jumps, 1);
}

ZEN_TEST("the guide's camp goes back to its save") {
  Rehearsal<keeping::Camp> game;
  game.click("Sleep");
  game.click("Save");
  game.click("Sleep");
  ZEN_CHECK(game.sees("Day 2"));
  game.click("Load");
  ZEN_CHECK(game.sees("Day 1"));
}

ZEN_TEST("the guide's best score goes on to the next run") {
  Rehearsal<keeping::Run> game;
  for (int i = 0; i < 3; ++i) game.press(Key::Space);
  game.press(Key::N);
  ZEN_CHECK_SAME(game.state<keeping::Run>()->score, 0);
  ZEN_CHECK_SAME(game.state<keeping::Run>()->best, 3);
}

ZEN_TEST("the guide's component and drawing are drawn, the reference's switch turns, and messages "
         "come and go") {
  Rehearsal<Together, Hears<making::Answer>, Says<making::Riddle>> game;
  game.press(Key::Q);
  game.hears(making::Answer{"a river"});
  Together& t = *game.state<Together>();
  ZEN_CHECK_SAME(t.answer, "a river");
  game.click(t.where("switch").center());
  ZEN_CHECK(t.on);
  ZEN_CHECK_SAME(game.trouble(), "");
}

ZEN_TEST("the reference counts the days to go, and says the time") {
  using namespace std::chrono;
  Rehearsal<reference::Advent> game;
  ZEN_CHECK(game.sees("Thursday 12:00") && !game.sees("to go"));
  game.set_clock(local_days(2026y / December / 4) + 7h + 5min, 60min);
  game.step();
  ZEN_CHECK(game.sees("Friday 07:05") && game.sees("20 days to go"));
}

ZEN_TEST("the reference's mouse finds its way round a wall that is put up before it") {
  Rehearsal<reference::Maze> game;
  reference::Maze& maze = *game.state<reference::Maze>();
  for (int row = 0; row < 7; ++row) game.click(maze.board.center({3, row}));
  ZEN_CHECK(maze.walls[std::size_t(maze.board.index({3, 0}))]);
  int lowest = 0;
  for (int n = 0; n < 60 && maze.mouse != maze.cheese; ++n) {
    game.run(0.2);
    if (maze.mouse.col == 3) lowest = maze.mouse.row;
  }
  ZEN_CHECK(maze.mouse == maze.cheese);
  ZEN_CHECK_SAME(lowest, 7); // through the one gap there is
}

ZEN_TEST("the reference reads a value out of a save") {
  Kept state{Kept::Map{}};
  state["kept"]["gold"] = 42;
  Kept save{Kept::Map{}};
  save["states"] = Kept::List{state};
  ZEN_CHECK_SAME(reference::gold_in(save.to_text()), 42);
  ZEN_CHECK_SAME(reference::gold_in("not a save"), 0);
}
