#pragma once

// A game played by a test: no window, no waiting, and the same every time.
//
//   ZEN_TEST("a ball past the paddle costs a life") {
//     zen::Rehearsal<Pong> game;
//     game.click("Play");
//     game.run(3.0);
//     ZEN_CHECK(game.sees("Lives: 2"));
//   }
//
// The game runs in its real stage, on a real Loom bus, with stand-ins where the window, the sound
// and the shelf would be. Keys and clicks go in the way the player's do. It begins with a seed of
// 1, no saves, nothing remembered and no assets folder, on the first of January 2026, in a window of
// the size its first state asks for. Nothing closes it: exit() makes over() true, and leave() is
// called only for a state that another takes the place of or that is popped.

#include <zengine/stage.hpp>

#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace zen {

namespace detail {

/// Stands in for everything a game talks to, and writes down what it was told.
class Audience : public loom::WeaveBase<
                     Audience, msg::Held,
                     loom::Accept<msg::Picture, msg::WindowWish, msg::WindowWays, msg::Copy, msg::PlaySound,
                                  msg::StopSound, msg::Save, msg::DropSave, msg::Remember, msg::Note, msg::WakeOn, msg::Quit>,
                     loom::Emit<msg::Begin, msg::Step, msg::Recall, msg::Change, msg::Closing>> {
public:
  void on(const msg::Picture& m, loom::Mail&) { picture = m, ++pictures; }
  void on(const msg::WindowWish& m, loom::Mail&) { wish = m; }
  void on(const msg::WindowWays& m, loom::Mail&) { ways = m, ++ways_heard; }
  void on(const msg::Copy& m, loom::Mail&) { clipboard = m.words; }
  void on(const msg::PlaySound& m, loom::Mail&) { sounds.push_back(m); }
  void on(const msg::StopSound&, loom::Mail&) {}
  void on(const msg::Save& m, loom::Mail&) { saves[m.slot] = m; }
  void on(const msg::DropSave& m, loom::Mail&) { saves.erase(m.slot); }
  void on(const msg::Remember& m, loom::Mail&) { remembered = m.kept; }
  void on(const msg::Note& m, loom::Mail&) { notes.push_back(m); }
  void on(const msg::WakeOn&, loom::Mail&) {} // a rehearsal waits for nothing: it is told when to step
  void on(const msg::Quit&, loom::Mail&) { quit = true; }

  msg::Picture picture;
  msg::WindowWish wish;
  msg::WindowWays ways;   ///< the window's ways as last said
  int ways_heard = 0;     ///< how many times they were
  int pictures = 0;
  std::string clipboard;
  std::vector<msg::PlaySound> sounds;
  std::map<std::string, msg::Save> saves;
  loom::Bytes remembered;
  std::vector<msg::Note> notes;
  bool quit = false;
};

class RehearsalCore {
public:
  // ---- time ----
  /// Let the game run this many seconds, at sixty updates each.
  void run(double seconds);
  /// Let it run this many updates, sixty to a second.
  void step(int updates = 1);
  /// What the clock on the wall says from now on, and how far that is ahead of UTC. It stands: a
  /// test that lets midnight go by says both times. Until told, it is noon on the first of January
  /// 2026, a Thursday, in UTC.
  void set_clock(std::chrono::local_time<std::chrono::minutes> here, std::chrono::minutes ahead = {});
  /// Go on as on another display, or on a machine that is too slow for its own: so many updates to a
  /// second, where a window makes from 50 to 240, and so many of them for each picture. What the
  /// player does is seen by the first of those.
  void display(int updates_a_second, int updates_a_picture = 1);

  // ---- the player ----
  // Each of these takes an update or more, so the game has seen it when the call returns.
  /// Press a key and let it go.
  void press(Key key);
  /// Put a key down, and leave it there until release.
  void hold(Key key);
  void release(Key key);
  /// The keyboard repeats a key that is held, once in each of so many updates.
  void repeat(Key key, int times = 1);
  /// Words, as the keyboard makes them. They go nowhere, as in a window, unless a text box has the
  /// keyboard or the state's last update asked for `input.typed()`.
  void type(const std::string& words);
  void move_mouse(Vector2 to);
  void click(Vector2 at);
  /// Click the component of the top state whose words are these, or else the first whose words hold
  /// them; of several, one that can be seen. When there is none, the test fails and lists what the
  /// screen says; when it is there and scrolled out of view, the test fails and says so.
  void click(const std::string& words);
  void drag(Vector2 from, Vector2 to);
  /// Turn the wheel where the mouse is, more than 0 for up.
  void turn_wheel(double notches);

  // ---- what there is to see ----
  /// Whether these words are on the screen.
  bool sees(const std::string& words) const;
  /// All the words on the screen, a line for each place there are some.
  std::string words() const;
  /// Everything drawn in the last picture, in the order it is drawn.
  const std::vector<Mark>& marks() const { return _marks; }
  /// What the game logged, and what the stage said of it, since it began.
  const std::vector<std::string>& notes() const { return _notes; }
  const std::vector<msg::PlaySound>& sounds() const { return _audience->sounds; }
  const std::string& clipboard() const { return _audience->clipboard; }
  /// The window's ways as the stage last said them, and how many times it has.
  const msg::WindowWays& window_ways() const { return _audience->ways; }
  int window_ways_said() const { return _audience->ways_heard; }
  /// What the game said when it broke, or nothing.
  const std::string& trouble() const { return _core->trouble(); }
  /// Nothing moves until the player does something: the top state `rests`, and has settled.
  bool at_rest() const { return _audience->picture.rests; }
  /// The game ended itself: exit() was called, or no state is left.
  bool over() const { return _audience->quit; }
  /// How many states are on the stack.
  int states() const { return int(_core->depth()); }

  // ---- what the game keeps ----
  /// The top state, when it is a T, or null. A reload, a load or a recall makes the states again,
  /// so ask for it again afterwards.
  template <class T>
  T* state() const { return dynamic_cast<T*>(_core->top()); }
  /// A kept value of the top state, by its path: "ball/x". Nothing when there is none.
  Kept kept(const std::string& path = {}) const;
  /// Change one, as the workbench does.
  void change(const std::string& path, Kept value);
  /// The whole game, as bytes. Two games that kept the same are in the same place.
  std::string snapshot() const { return _core->snapshot(); }
  /// Take the game back to a snapshot.
  void recall(const std::string& snapshot);

protected:
  RehearsalCore();
  void start(StageCore* core, loom::WeaveId id);
  void swap(StageCore* core, loom::WeaveId id);
  void send_events(std::vector<msg::InputEvent> events, int updates = 0); ///< 0: as many as a picture has
  template <class M>
  void tell(const M& message) {
    _bus.send(_game, loom::Message(loom::to_value(message), _audience_id));
    _bus.drain_until_idle();
  }

  loom::Switchboard _bus;

private:
  void listen();
  /// Add what the clock says, when it is another than the game was last told.
  void tell_clock(std::vector<msg::InputEvent>& events);
  loom::WeaveId _audience_id, _game;
  Audience* _audience = nullptr;
  StageCore* _core = nullptr;
  std::vector<Mark> _marks;
  std::vector<std::string> _notes;
  std::int64_t _number = 0;
  using Clock = std::pair<std::int64_t, std::int64_t>; ///< the minute in UTC, and how far ahead here is
  Clock _clock;
  std::optional<Clock> _clock_told;
  int _seen = 0;
  double _width = 960, _height = 600;
  int _a_second = 60, _a_picture = 1;
  Vector2 _mouse;
};

} // namespace detail

template <class First, class Hear = Hears<>, class Say = Says<>>
class Rehearsal : public detail::RehearsalCore {
public:
  Rehearsal() {
    TheStage* stage = nullptr;
    _id = mount_stage<TheStage>(_bus, role::game, &stage);
    start(&stage->core(), _id);
  }

  /// Put the game into new code, as a rebuild does while it runs: everything it keeps goes
  /// across, and nothing else.
  void reload() {
    const msg::Held held = held_by(_bus, _id);
    _bus.unregister_weave(_id);
    TheStage* stage = nullptr;
    _id = mount_stage<TheStage>(_bus, role::game, &stage);
    stage->revive(loom::to_value(held));
    swap(&stage->core(), _id);
  }

  /// Say something to the game, as another weave would.
  template <class M>
  void hears(const M& message) {
    tell(message);
    step();
  }

  /// The bus it runs on, for mounting the other weaves a game speaks with.
  loom::Switchboard& bus() { return _bus; }

private:
  using TheStage = Stage<First, Hear, Say>;
  loom::WeaveId _id;
};

namespace testing {
struct Test {
  const char* name;
  void (*run)();
};
std::vector<Test>& all();
bool add(const char* name, void (*run)());
void failed(const char* file, int line, const std::string& what);
/// Run every test whose name holds one of the words given, or all of them. 0 when all passed.
int run_all(int argc, char** argv);
} // namespace testing

} // namespace zen

#define ZEN_DETAIL_JOIN2(a, b) a##b
#define ZEN_DETAIL_JOIN(a, b) ZEN_DETAIL_JOIN2(a, b)
/// A test, with a name that says what it shows: `ZEN_TEST("the ball bounces") { ... }`. Build it
/// with zen_add_test, which gives the program a main that runs every test in it.
#define ZEN_TEST(name)                                                                             \
  static void ZEN_DETAIL_JOIN(zen_test_, __LINE__)();                                              \
  static const bool ZEN_DETAIL_JOIN(zen_test_added_, __LINE__) =                                   \
      ::zen::testing::add(name, &ZEN_DETAIL_JOIN(zen_test_, __LINE__));                            \
  static void ZEN_DETAIL_JOIN(zen_test_, __LINE__)()
/// Say so when this is not true, and go on.
#define ZEN_CHECK(...)                                                                             \
  ((__VA_ARGS__) ? void() : ::zen::testing::failed(__FILE__, __LINE__, #__VA_ARGS__))
/// Say so when these are not the same, with what each was.
#define ZEN_CHECK_SAME(a, b)                                                                       \
  [&](const auto& zen_a, const auto& zen_b) {                                                      \
    if (!(zen_a == zen_b))                                                                         \
      ::zen::testing::failed(__FILE__, __LINE__,                                                   \
                             std::format("{} is {}, not {}", #a, zen_a, zen_b));                   \
  }(a, b)
/// Say so when these numbers are more than `within` apart.
#define ZEN_CHECK_NEAR(a, b, within)                                                               \
  [&](double zen_a, double zen_b) {                                                                \
    if (!(std::abs(zen_a - zen_b) <= (within)))                                                    \
      ::zen::testing::failed(__FILE__, __LINE__,                                                   \
                             std::format("{} is {}, not near {}", #a, zen_a, zen_b));              \
  }(a, b)
