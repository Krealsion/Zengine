#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <format>
#include <limits>

using namespace zen;

namespace {

struct Question {
  std::int64_t n = 0;
  ZEN_SHAPE(Question, 1, ZEN_FIELDS(n));
};
struct Answer {
  std::int64_t n = 0;
  ZEN_SHAPE(Answer, 1, ZEN_FIELDS(n));
};

class Pause : public GameState {
public:
  Pause() {
    see_through = true;
    auto& box = root.add<Layout>().panel().pin(Spot::Middle).spacing(8).menu();
    box.add<Text>("Paused");
    box.add<Button>("Go on").key(Key::Escape).on_click([this] { pop(); });
    box.add<Button>("Quit").on_click([this] { exit(); });
  }
};

class Play : public GameState {
public:
  // For the cases to ask as a game would.
  using GameState::window_ways, GameState::save_game, GameState::delete_save, GameState::has_save,
      GameState::saves;
  int level = 1;
  Vector2 at{100, 100};
  int hits = 0, starts = 0, best = 0, not_kept = 0, heard = 0;
  std::string name = "Ada";
  bool loud = false;
  double speed = 5;
  int choice = 0;
  ZEN_KEEP(level, at, hits, starts, name, loud, speed, choice);
  ZEN_REMEMBER(best);

  Play() {
    root.add<Text>("Hits: {}", &hits);
    root.add<Text>("Level {}", &level);
    root.add<Button>("Hit").on_click([this] { ++hits; });
    root.add<Button>("Break").on_click([] { throw std::runtime_error("it broke"); });
    root.add<Button>("Gone").name("gone").on_click([this] { root.find("gone")->remove(); });
    root.add<TextBox>(&name).name("name");
    root.add<CheckBox>("Loud", &loud);
    root.add<Slider>(&speed, 0, 10).name("speed");
    root.add<DropDown>(Choices{"Easy", "Hard", "Cruel"}, &choice).name("choice");
    auto& list = root.add<ScrollView>().size(200, 60).name("list");
    for (int i = 0; i < 20; ++i) list.add<Text>("row {}", i);
    hear<Answer>([this](const Answer& a) { heard = int(a.n); });
  }
  void start() override { ++starts; }
  void update(double dt) override {
    at += input.direction() * 60 * dt;
    if (input.pressed(Key::Escape)) push<Pause>();
    if (input.pressed(Key::F5)) save_game();
    if (input.pressed(Key::F9)) load_game();
    if (input.pressed(Key::N)) replace<Play>().level = level + 1;
    if (input.clicked()) ++not_kept;
    if (input.pressed(Key::Q)) tell(role::conductor, Question{4}), log("asked {}", 4);
    if (hits > best) best = hits;
  }
  void draw(Graphics& g) override { g.fill_circle(at, 5, colors::red); }
  Component* find(const char* what) { return root.find(what); }
  static Window window() { return {.title = "Play", .width = 800, .height = 700}; }
};

using Game = Rehearsal<Play, Hears<Answer>, Says<Question>>;

/// Its words point into a list it keeps.
class Scores : public GameState {
public:
  std::vector<int> scores{10, 20, 30};
  double volume = 0.5;
  ZEN_KEEP(scores, volume);
  Scores() {
    for (int& score : scores) root.add<Text>("score {}", &score);
  }
  void update(double) override {
    if (input.pressed(Key::S)) save_game();
    if (input.pressed(Key::L)) load_game();
  }
};

bool broken = false; ///< the code as it stands has a mistake in it

class Fragile : public GameState {
public:
  int count = 0, best = 0;
  ZEN_KEEP(count);
  ZEN_REMEMBER(best);
  Fragile() {
    if (broken) throw std::runtime_error("no such foe");
    root.add<Text>("Count {}", &count);
  }
  void update(double) override {
    ++count;
    if (input.pressed(Key::B)) best = 100;
    if (input.pressed(Key::S)) save_game();
    if (input.pressed(Key::L)) load_game();
  }
};

/// A state that begins with a Fragile over it, as a game begins from its menu.
class Under : public GameState {
public:
  void start() override { push<Fragile>(); }
};

/// A round is played and left, and its best score is remembered while the lobby is on the screen.
class Round : public GameState {
public:
  int best = 0;
  ZEN_REMEMBER(best);
  void update(double) override {
    if (input.pressed(Key::B)) best = 100;
    if (input.pressed(Key::M)) pop();
  }
};
class Lobby : public GameState {
public:
  int volume = 3;
  ZEN_REMEMBER(volume);
  Lobby() {
    if (broken) throw std::runtime_error("no such lobby");
  }
  void update(double) override {
    if (input.pressed(Key::P)) push<Round>();
  }
};

/// Its best score is worked out as it is left, and once after it asked to be.
class Attempt : public GameState {
public:
  int score = 0, best = 0, games = 0;
  ZEN_KEEP(score);
  ZEN_REMEMBER(best, games);
  void update(double) override {
    ++score;
    if (input.pressed(Key::M)) pop();
    if (input.pressed(Key::R)) replace<Attempt>().games = games + 1;
    if (input.pressed(Key::G)) go_to<Attempt>().games = games + 1;
    if (input.pressed(Key::N)) replace<Attempt>(), games = 50;
    if (input.pressed(Key::B)) replace<Attempt>().best = 7; // and leave() has another
  }
  void leave() override { best = std::max(best, score); }
};
class Hall : public GameState {
public:
  void update(double) override {
    if (input.pressed(Key::P)) push<Attempt>();
  }
};

/// Reads the words typed for itself, with no component to take them, once it is told to.
class Typist : public GameState {
public:
  bool listening = false;
  std::string words;
  ZEN_KEEP(listening, words);
  void update(double) override {
    if (listening) words += input.typed();
    if (input.pressed(Key::Enter)) listening = !listening;
  }
};

/// Says more than its ZEN_GAME names.
class Chatty : public GameState {
public:
  void update(double) override {
    if (input.pressed(Key::Q)) tell("riddler", Question{1}), tell_all(Question{2});
  }
};
struct Riddler : loom::WeaveBase<Riddler, msg::Held, loom::Accept<Question>, loom::Emit<Answer>> {
  int asked = 0;
  void on(const Question&, loom::Mail&) { ++asked; }
};

Color ground_in_code = colors::red; ///< what the code as it stands says

class Red : public GameState {
public:
  Red() { theme.ground = ground_in_code; }
  Color ground() const { return theme.ground; }
};
class Plain : public GameState {
public:
  Plain() { theme.accent = colors::teal; }
  void update(double) override {
    if (input.pressed(Key::P)) push<Red>();
    if (input.pressed(Key::R)) replace<Red>();
    if (input.pressed(Key::G)) go_to<Red>();
    if (input.pressed(Key::O)) push<Other>();
    if (input.pressed(Key::T)) replace<Other>();
  }
  class Other : public GameState {
  public:
    Color accent() const { return theme.accent; }
    Color ground() const { return theme.ground; }
    void update(double) override {
      if (input.pressed(Key::C)) theme.ground = colors::pink;
      if (input.pressed(Key::S)) save_game();
      if (input.pressed(Key::L)) load_game();
      if (input.pressed(Key::R)) replace<Red>();
    }
  };
};

} // namespace

/// Says the day and the time, and knows since when it runs.
class Almanac : public GameState {
public:
  std::string since, made;
  int updates = 0;
  ZEN_KEEP(since, updates);
  static std::string words(const WallClock& c) { return std::format("{:%F %H:%M} {}", c.here(), c.ahead()); }
  Almanac() {
    rests = true;
    made = wall_clock.known() ? words(wall_clock) : "nobody said";
    root.add<Text>([this] { return words(wall_clock); });
  }
  void start() override { since = words(wall_clock); }
  void update(double) override { ++updates; }
  using GameState::wall_clock;
};

ZEN_TEST("a game starts, draws, and answers a click") {
  Game g;
  ZEN_CHECK_SAME(g.trouble(), std::string());
  ZEN_CHECK(g.sees("Hits: 0"));
  g.click("Hit");
  g.click("Hit");
  ZEN_CHECK(g.sees("Hits: 2"));
  ZEN_CHECK_SAME(g.state<Play>()->starts, 1);
  ZEN_CHECK_SAME(g.state<Play>()->not_kept, 0); // the buttons had those clicks
  g.click(Vector2{700, 600});
  ZEN_CHECK_SAME(g.state<Play>()->not_kept, 1);
}

ZEN_TEST("keys move it, at the same speed whichever way") {
  Game g;
  g.hold(Key::Right);
  g.step(59);
  g.release(Key::Right);
  ZEN_CHECK_NEAR(g.state<Play>()->at.x, 160, 1e-6);
  g.step(10);
  ZEN_CHECK_NEAR(g.state<Play>()->at.x, 160, 1e-6);
}

ZEN_TEST("a state goes over another and comes off again") {
  Game g;
  g.press(Key::Escape);
  ZEN_CHECK_SAME(g.states(), 2);
  ZEN_CHECK(g.sees("Paused") && g.sees("Hits: 0"));
  g.press(Key::Escape); // the button's own key; the state under it must not see it
  g.step(3);
  ZEN_CHECK_SAME(g.states(), 1);
  g.press(Key::Escape);
  g.press(Key::Down);
  g.press(Key::Enter);
  ZEN_CHECK(g.over());
}

ZEN_TEST("replace hands back the new state to be told things") {
  Game g;
  g.press(Key::N);
  ZEN_CHECK_SAME(g.states(), 1);
  ZEN_CHECK(g.sees("Level 2"));
}

ZEN_TEST("new code finds everything that was kept") {
  Game g;
  g.click("Hit");
  g.hold(Key::Down);
  g.step(5);
  g.state<Play>()->not_kept = 50;
  const Kept before = g.kept();
  g.reload();
  g.step(0);
  ZEN_CHECK(g.kept() == before);
  ZEN_CHECK_SAME(g.state<Play>()->starts, 1);
  ZEN_CHECK_SAME(g.state<Play>()->not_kept, 0);
  const double y = g.state<Play>()->at.y;
  g.step(); // and the key is still down
  ZEN_CHECK(g.state<Play>()->at.y > y);
}

ZEN_TEST("a pause screen survives new code too") {
  Game g;
  g.press(Key::Escape);
  g.reload();
  g.step();
  ZEN_CHECK_SAME(g.states(), 2);
  ZEN_CHECK(g.sees("Paused") && g.sees("Level 1"));
  g.click("Go on");
  ZEN_CHECK_SAME(g.states(), 1);
}

ZEN_TEST("going back and playing the same again ends in the same place") {
  Game g;
  g.run(0.5);
  const std::string then = g.snapshot();
  const auto play = [&] {
    g.hold(Key::D);
    g.run(0.3);
    g.click("Hit");
    g.release(Key::D);
    return g.snapshot();
  };
  const std::string once = play();
  g.recall(then);
  ZEN_CHECK(g.snapshot() == then);
  ZEN_CHECK(play() == once);
}

ZEN_TEST("a game that throws stands still and says why, and can be taken back") {
  Game g;
  g.click("Hit");
  const std::string then = g.snapshot();
  g.click("Break");
  ZEN_CHECK(g.trouble().find("it broke") != std::string::npos);
  ZEN_CHECK(g.sees("it broke") && g.sees("The game stopped"));
  g.run(1);
  g.recall(then);
  g.step();
  ZEN_CHECK_SAME(g.trouble(), std::string());
  ZEN_CHECK(g.sees("Hits: 1"));
}

ZEN_TEST("a save holds the game, and memory outlasts it") {
  Game g;
  g.click("Hit");
  g.press(Key::F5);
  g.click("Hit");
  g.click("Hit");
  g.press(Key::F9);
  g.step();
  ZEN_CHECK_SAME(g.state<Play>()->hits, 1);
  g.run(3);
  g.press(Key::N); // a new Play, which remembers the best of the old one
  g.step();
  ZEN_CHECK_SAME(g.state<Play>()->hits, 0);
  ZEN_CHECK(g.state<Play>()->best >= 1);
}

ZEN_TEST("words that point into a kept list say it still after new code, a load, a step back and a "
         "change") {
  Rehearsal<Scores> g;
  const auto all = [&](const char* when) {
    g.step(2);
    for (const char* words : {"score 10\n", "score 20\n", "score 30\n"})
      if (!g.sees(words)) testing::failed(__FILE__, __LINE__, std::string(when) + ": " + g.words());
  };
  const std::string then = g.snapshot();
  g.press(Key::S);
  g.reload();
  all("after new code");
  g.press(Key::L);
  all("after a load");
  g.recall(then);
  all("after a step back");
  g.change("volume", 0.7);
  all("after a change");
}

ZEN_TEST("new code whose constructor throws loses nothing, and the game goes on once it is mended") {
  broken = false;
  Rehearsal<Under> g;
  g.run(1);
  const int count = g.state<Fragile>()->count;
  const std::string then = g.snapshot();
  for (const char* twice : {"new code", "and newer, as broken"}) {
    broken = true;
    g.reload();
    g.step(2);
    if (!g.sees("The game stopped") || !g.sees("no such foe"))
      testing::failed(__FILE__, __LINE__, std::string(twice) + ": " + g.words());
  }
  broken = false;
  g.reload();
  g.step();
  ZEN_CHECK_SAME(g.trouble(), std::string());
  ZEN_CHECK_SAME(g.states(), 2);
  ZEN_CHECK(g.state<Fragile>() && g.state<Fragile>()->count == count + 1);

  broken = true; // a step back into it is no different
  g.recall(then);
  g.step();
  ZEN_CHECK(g.sees("no such foe"));
  broken = false;
  g.reload();
  g.step();
  ZEN_CHECK(g.state<Fragile>() && g.state<Fragile>()->count == count + 1);
}

ZEN_TEST("a load that throws leaves the game that was being played") {
  broken = false;
  Rehearsal<Fragile> g;
  g.press(Key::S);
  g.run(1);
  const int count = g.state<Fragile>()->count;
  broken = true;
  g.press(Key::L);
  ZEN_CHECK(g.sees("no such foe"));
  broken = false;
  g.reload();
  g.step();
  ZEN_CHECK(g.state<Fragile>() && g.state<Fragile>()->count > count);
}

ZEN_TEST("a first state whose constructor throws says so on the screen, and begins once it is mended") {
  broken = true;
  Rehearsal<Fragile> g;
  g.step(2);
  ZEN_CHECK(g.sees("The game stopped") && g.sees("no such foe"));
  broken = false;
  g.reload();
  g.step();
  ZEN_CHECK(g.sees("Count 1"));
}

ZEN_TEST("a best score made a moment ago outlasts a load") {
  broken = false;
  Rehearsal<Fragile> g;
  g.press(Key::S);
  g.press(Key::B);
  g.press(Key::L);
  g.step();
  ZEN_CHECK_SAME(g.state<Fragile>()->best, 100);
}

ZEN_TEST("a state put in place keeps the theme its constructor set, and else has the one before it") {
  for (const Key way : {Key::P, Key::R, Key::G}) {
    Rehearsal<Plain> g;
    g.press(way);
    ZEN_CHECK(g.state<Red>() && g.state<Red>()->ground() == colors::red);
  }
  Rehearsal<Plain> g;
  g.press(Key::O);
  ZEN_CHECK(g.state<Plain::Other>() && g.state<Plain::Other>()->accent() == colors::teal);
}

ZEN_TEST("a state looks as it did after new code, a load and a step back, whoever it had its theme from") {
  using Other = Plain::Other;
  Rehearsal<Plain> g;
  g.press(Key::T); // Plain is gone, and its theme stays with the one in its place
  for (const bool changed : {false, true}) {
    if (changed) g.press(Key::C); // and what was changed of it as the game ran
    const Color ground = g.state<Other>()->ground();
    const std::string then = g.snapshot();
    const auto as_it_was = [&](const char* when) {
      const Other* now = g.state<Other>();
      if (!now || now->accent() != colors::teal || now->ground() != ground) testing::failed(__FILE__, __LINE__, when);
      ZEN_CHECK(g.snapshot() == then);
    };
    g.reload();
    as_it_was("after new code");
    g.recall(then);
    as_it_was("after a step back");
    g.press(Key::S);
    g.press(Key::L);
    if (g.state<Other>()->accent() != colors::teal || g.state<Other>()->ground() != ground)
      testing::failed(__FILE__, __LINE__, "after a load");
  }
}

ZEN_TEST("a theme that the code sets is the one the code sets now") {
  ground_in_code = colors::red;
  Rehearsal<Plain> g;
  g.press(Key::P);
  ground_in_code = colors::green;
  g.reload();
  ZEN_CHECK(g.state<Red>()->ground() == colors::green);
  ground_in_code = colors::red;
}

ZEN_TEST("a save that says nothing of themes is still read") {
  Rehearsal<Plain> g;
  g.press(Key::T);
  g.press(Key::C);
  Kept old = *Kept::from_bytes(g.snapshot());
  for (Kept& state : *old.find("states")->list())
    std::erase_if(*state.map(), [](const auto& e) { return e.first == "theme" || e.first == "begins"; });
  g.recall(old.to_bytes());
  g.step();
  ZEN_CHECK_SAME(g.trouble(), "");
  ZEN_CHECK(g.state<Plain::Other>() != nullptr);
}

ZEN_TEST("what a state that is away remembers outlasts new code, broken or whole, and a step back") {
  broken = false;
  Rehearsal<Lobby> g;
  g.press(Key::P);
  g.press(Key::B);
  g.press(Key::M);
  const auto best = [&](Rehearsal<Lobby>& in) {
    in.press(Key::P);
    const int found = in.state<Round>() ? in.state<Round>()->best : -1;
    in.press(Key::M);
    return found;
  };
  const std::string then = g.snapshot();
  g.reload();
  ZEN_CHECK_SAME(best(g), 100);
  broken = true;
  g.reload();
  g.step(130);
  broken = false;
  g.reload();
  ZEN_CHECK_SAME(best(g), 100);
  g.recall(then);
  ZEN_CHECK_SAME(best(g), 100);
  Rehearsal<Lobby> other; // a game that has begun, as when new code hears other messages
  other.recall(then);
  ZEN_CHECK_SAME(best(other), 100);
}

ZEN_TEST("what a state remembers as it is left is there for the next of its kind, however it was left") {
  for (const Key way : {Key::M, Key::R, Key::G}) {
    Rehearsal<Hall> g;
    g.press(Key::P);
    g.step(50);
    const int score = g.state<Attempt>()->score;
    g.press(way);
    if (way == Key::M) g.reload(), g.press(Key::P);
    g.step(130); // and it is not put back down when it is noted again
    const Attempt* next = g.state<Attempt>();
    ZEN_CHECK(next && next->best > score);
    ZEN_CHECK_SAME(next ? next->games : -1, way == Key::M ? 0 : 1); // as it was told when it was made
  }
  Rehearsal<Hall> g;
  g.press(Key::P);
  g.press(Key::N);
  ZEN_CHECK_SAME(g.state<Attempt>()->games, 50); // changed in the same update, after the next was made
}

ZEN_TEST("what is set on the state that takes over holds over what the old one sets as it leaves") {
  Rehearsal<Hall> g;
  g.press(Key::P);
  g.step(50);
  ZEN_CHECK(g.state<Attempt>()->score > 7);
  g.press(Key::B);
  ZEN_CHECK_SAME(g.state<Attempt>()->best, 7);
  g.step(130); // it is noted
  g.press(Key::M);
  ZEN_CHECK(!g.state<Attempt>());
}

ZEN_TEST("a save has to have a name") {
  Game g;
  Play& p = *g.state<Play>();
  p.save_game("");
  p.delete_save("");
  g.step();
  ZEN_CHECK(!p.has_save("") && p.saves().empty());
  ZEN_CHECK_SAME(g.notes().size(), 2u);
  for (const std::string& words : g.notes()) ZEN_CHECK(words.find("name") != std::string::npos);
}

ZEN_TEST("a state that asks for the words typed is given them, by the window as in a rehearsal") {
  Rehearsal<Typist> g;
  g.type("lost");
  g.press(Key::Enter);
  g.type("found");
  g.press(Key::Enter);
  g.step();
  g.type("lost");
  ZEN_CHECK_SAME(g.state<Typist>()->words, "found");

  // What the window goes by: it takes words from the system only while a picture says so.
  loom::Switchboard bus;
  auto made = std::make_unique<detail::Audience>();
  const detail::Audience& window = *made;
  loom::Grant grant = loom::emit_default_grant(*made);
  const loom::WeaveId from = bus.register_weave(
      std::move(made), std::move(grant), std::vector<std::string>{role::conductor, role::screen});
  Stage<Typist>* stage = nullptr;
  const loom::WeaveId id = mount_stage<Stage<Typist>>(bus, role::game, &stage);
  const auto tell = [&](const auto& m) {
    bus.send(id, loom::Message(loom::to_value(m), from));
    bus.drain_until_idle();
  };
  const auto wants_words_when = [&](bool listening) {
    static_cast<Typist*>(stage->core().top())->listening = listening;
    tell(msg::Step{.dt = 1.0 / 60, .width = 800, .height = 600});
    return window.picture.wants_words;
  };
  tell(msg::Begin{});
  ZEN_CHECK(!wants_words_when(false));
  ZEN_CHECK(wants_words_when(true));
  ZEN_CHECK(!wants_words_when(false));
}

ZEN_TEST("a message that is not among the game's Says is refused in words, whatever its library may send") {
  loom::Switchboard bus;
  auto riddler = std::make_unique<Riddler>();
  const Riddler& heard = *riddler;
  bus.register_weave(std::move(riddler), loom::Grant{}, std::string("riddler"));
  auto audience = std::make_unique<detail::Audience>();
  const detail::Audience& said = *audience;
  loom::Grant grant = loom::emit_default_grant(*audience);
  const loom::WeaveId from = bus.register_weave(
      std::move(audience), std::move(grant), std::vector<std::string>{role::conductor, role::screen});
  // As the player loads a game that is being made: Loom lets its library say anything.
  auto stage = std::make_unique<Stage<Chatty>>();
  Stage<Chatty>* raw = stage.get();
  const loom::WeaveId id =
      bus.register_weave(std::move(stage), std::move(loom::Grant{}.allow_any()), std::string(role::game));
  raw->zen_set_self(id);
  const auto tell = [&](const auto& m) {
    bus.send(id, loom::Message(loom::to_value(m), from));
    bus.drain_until_idle();
  };
  tell(msg::Begin{});
  for (int i = 0; i < 3; ++i)
    tell(msg::Step{.dt = 1.0 / 60, .width = 800, .height = 600,
                   .events = {{std::int64_t(Event::Kind::KeyDown), std::int64_t(Key::Q)}}});
  ZEN_CHECK_SAME(heard.asked, 0);
  ZEN_CHECK_SAME(said.notes.size(), 1u); // once, however often it is told
  ZEN_CHECK(!said.notes.empty() && said.notes[0].trouble &&
            said.notes[0].words.find("Question") != std::string::npos &&
            said.notes[0].words.find("Says") != std::string::npos);
}

ZEN_TEST("a component can take itself out when clicked") {
  Game g;
  g.click("Gone");
  g.step();
  ZEN_CHECK(!g.sees("Gone"));
  ZEN_CHECK_SAME(g.trouble(), std::string());
}

ZEN_TEST("words are typed, chosen, cut and pasted") {
  Game g;
  Play& p = *g.state<Play>();
  Component& box = *p.find("name");
  g.click(box.box().center());
  g.press(Key::End);
  g.type(" Lovelace");
  ZEN_CHECK_SAME(p.name, std::string("Ada Lovelace"));
  ZEN_CHECK(g.state<Play>()->at == Vector2(100, 100));
  g.hold(Key::LeftCtrl);
  g.press(Key::Backspace);
  g.release(Key::LeftCtrl);
  ZEN_CHECK_SAME(p.name, std::string("Ada "));
  g.hold(Key::LeftCtrl);
  g.press(Key::A);
  g.press(Key::X);
  g.release(Key::LeftCtrl);
  ZEN_CHECK_SAME(p.name, std::string());
  ZEN_CHECK_SAME(g.clipboard(), std::string("Ada "));
  g.hold(Key::D); // typing keeps the keys from the game
  g.step(10);
  ZEN_CHECK(p.at == Vector2(100, 100));
}

ZEN_TEST("a game is told what the clock on the wall says, before it starts and whenever that is another") {
  using namespace std::chrono;
  using namespace std::chrono_literals;
  Rehearsal<Almanac> game;
  const Almanac& state = *game.state<Almanac>();
  ZEN_CHECK_SAME(state.since, std::string("2026-01-01 12:00 0min"));
  ZEN_CHECK_SAME(state.made, state.since); // its constructor knew as well
  ZEN_CHECK(weekday(floor<days>(state.wall_clock.here())) == Thursday);

  game.set_clock(local_days(2026y / December / 31) + 23h + 59min, 60min);
  game.step();
  ZEN_CHECK(game.sees("2026-12-31 23:59 60min"));
  ZEN_CHECK(state.wall_clock.utc() == sys_days(2026y / December / 31) + 22h + 59min);
  game.set_clock(local_days(2027y / January / 1), 60min);
  game.step();
  ZEN_CHECK(game.sees("2027-01-01 00:00 60min"));
  // Summer time begins: an hour is left out, and one minute has gone by.
  game.set_clock(local_days(2027y / March / 28) + 1h + 59min, 60min);
  game.step();
  const auto before = state.wall_clock.utc();
  game.set_clock(local_days(2027y / March / 28) + 3h, 120min);
  game.step();
  ZEN_CHECK(game.sees("2027-03-28 03:00 120min"));
  ZEN_CHECK(state.wall_clock.utc() - before == 1min);
  game.set_clock(local_days(2026y / May / 5)); // somebody set it back
  game.step();
  ZEN_CHECK(game.sees("2026-05-05 00:00 0min"));
  ZEN_CHECK_SAME(state.since, std::string("2026-01-01 12:00 0min"));
}

ZEN_TEST("the clock lets a game rest, and one that rests has the time when it goes on") {
  using namespace std::chrono;
  Rehearsal<Almanac> game;
  game.run(1); // half a second after the last thing the player did
  ZEN_CHECK(game.at_rest());
  game.set_clock(local_days(year(2026) / February / 2));
  game.step();
  ZEN_CHECK(game.at_rest());
  ZEN_CHECK(game.sees("2026-02-02 00:00"));
  game.press(Key::A);
  ZEN_CHECK(!game.at_rest());
}

ZEN_TEST("new code knows the time as it is made, and a game taken back has it when it goes on") {
  using namespace std::chrono;
  Rehearsal<Almanac> game;
  const std::string then = game.snapshot();
  game.set_clock(local_days(year(2026) / July / 4) + hours(8), hours(-7));
  game.step();
  game.reload();
  ZEN_CHECK_SAME(game.state<Almanac>()->made, std::string("2026-07-04 08:00 -420min"));
  ZEN_CHECK_SAME(game.state<Almanac>()->since, std::string("2026-01-01 12:00 0min"));
  game.recall(then);
  ZEN_CHECK_SAME(Almanac::words(game.state<Almanac>()->wall_clock), std::string("2026-01-01 12:00 0min"));
  game.step();
  ZEN_CHECK(game.sees("2026-07-04 08:00 -420min"));
}

ZEN_TEST("a time that cannot be is no news, and none at all is said to be none") {
  Rehearsal<Almanac> game;
  const std::string now = Almanac::words(game.state<Almanac>()->wall_clock);
  const auto say = [&](std::int64_t minute, double ahead) {
    msg::Step s;
    s.times = 0;
    s.events.push_back({std::int64_t(Event::Kind::Clock), minute, ahead, 0, ""});
    game.hears(s);
    ZEN_CHECK_SAME(Almanac::words(game.state<Almanac>()->wall_clock), now);
  };
  say(std::numeric_limits<std::int64_t>::max(), 0);
  say(std::numeric_limits<std::int64_t>::min(), 0);
  say(0, std::numeric_limits<double>::quiet_NaN());
  say(0, 1e300);
  ZEN_CHECK_SAME(game.trouble(), std::string());

  // Under a player from before games were told: it begins, and can tell that it was not.
  loom::Switchboard bus;
  Stage<Almanac>* stage = nullptr;
  const loom::WeaveId id = mount_stage<Stage<Almanac>>(bus, role::game, &stage);
  bus.send(id, loom::Message(loom::to_value(msg::Begin{}), id));
  bus.drain_until_idle();
  const auto* state = dynamic_cast<Almanac*>(stage->core().top());
  ZEN_CHECK(state && !state->wall_clock.known() && state->made == "nobody said");
}

ZEN_TEST("a window's ways are said only once asked, again as they change, and hide is done once") {
  Game g;
  Play& p = *g.state<Play>();
  g.step(3);
  ZEN_CHECK_SAME(g.window_ways_said(), 0); // an ordinary window: nothing a screen from before would refuse
  p.window_ways.on_top = true;
  p.window_ways.hotkey = "Ctrl+Alt+M";
  g.step(3);
  ZEN_CHECK_SAME(g.window_ways_said(), 1);
  ZEN_CHECK(g.window_ways().on_top);
  ZEN_CHECK_SAME(g.window_ways().hotkey, std::string("Ctrl+Alt+M"));
  p.window_ways.hide = true;
  g.step(3);
  ZEN_CHECK_SAME(g.window_ways_said(), 2);
  ZEN_CHECK(g.window_ways().hide);
  ZEN_CHECK(!p.window_ways.hide); // set back, so the next time it is asked it is said again
  p.window_ways.hide = true;
  g.step();
  ZEN_CHECK_SAME(g.window_ways_said(), 3);
}

ZEN_TEST("a box ticks, a slider slides, a list opens and a view scrolls") {
  Game g;
  Play& p = *g.state<Play>();
  g.click("Loud");
  ZEN_CHECK(p.loud);
  const Rectangle slider = p.find("speed")->box();
  g.drag(slider.center(), {slider.right() + 50, slider.center().y});
  ZEN_CHECK_SAME(p.speed, 10.0);
  const Rectangle choice = p.find("choice")->box();
  g.click(choice.center());
  ZEN_CHECK(g.sees("Cruel"));
  g.click(Vector2{choice.center().x, choice.bottom() + 4 + 4 + choice.height * 1.5});
  ZEN_CHECK_SAME(p.choice, 1);
  ZEN_CHECK(!g.sees("Cruel"));
  ZEN_CHECK(g.sees("row 0") && !g.sees("row 15"));
  g.move_mouse(p.find("list")->box().center());
  g.turn_wheel(-100);
  ZEN_CHECK(!g.sees("row 0\n") && g.sees("row 19"));
  g.reload(); // where it was scrolled to is kept
  g.step();
  ZEN_CHECK(g.sees("row 19"));
}

ZEN_TEST("a game speaks with other weaves") {
  Game g;
  g.hears(Answer{12});
  ZEN_CHECK_SAME(g.state<Play>()->heard, 12);
  g.press(Key::Q);
  ZEN_CHECK(!g.notes().empty() && g.notes().back() == "asked 4");
}

/// Doubles what it is asked, and knows no answer to 13. Its second state hears too.
class Doubles : public GameState {
public:
  Doubles() {
    hear<Question>([this](const Question& q) {
      if (q.n != 13) answer(Answer{q.n * 2});
    });
  }
  void update(double) override {
    if (input.pressed(Key::A)) answer(Answer{1});
  }
};
struct Asker : loom::WeaveBase<Asker, msg::Held, loom::Accept<Answer, msg::Note>, loom::Emit<Question, msg::Step>> {
  std::vector<std::int64_t> answers;
  std::vector<std::string> notes;
  void on(const Answer& a, loom::Mail& mail) {
    if (mail.answers_ask()) answers.push_back(a.n);
  }
  void on(const msg::Note& n, loom::Mail&) { notes.push_back(n.words); }
};

ZEN_TEST("a game answers whoever asked it, and nobody when nobody did") {
  loom::Switchboard bus;
  const auto mount = [&](const char* role, Asker*& raw) {
    auto weave = std::make_unique<Asker>();
    raw = weave.get();
    return bus.register_weave(std::move(weave), loom::emit_default_grant(*raw), std::string(role));
  };
  Asker *one = nullptr, *other = nullptr;
  const loom::WeaveId first = mount(role::conductor, one), second = mount("test.other", other);
  const loom::WeaveId game = mount_stage<Stage<Doubles, Hears<Question>, Says<Answer>>>(bus, role::game);
  const auto say = [&](const auto& m, loom::WeaveId from) {
    bus.send(game, loom::Message(loom::to_value(m), from));
    bus.drain_until_idle();
  };
  say(msg::Begin{}, first);
  say(Question{21}, second), say(Question{4}, first), say(Question{13}, second), say(Question{5}, second);
  ZEN_CHECK(other->answers == std::vector<std::int64_t>({42, 10}));
  ZEN_CHECK(one->answers == std::vector<std::int64_t>({8}));

  msg::Step step;
  step.events.push_back({std::int64_t(Event::Kind::KeyDown), std::int64_t(Key::A), 0, 0, ""});
  say(step, first); // the player pressed a key, and asked nothing
  ZEN_CHECK_SAME(one->answers.size(), std::size_t(1));
  ZEN_CHECK(std::any_of(one->notes.begin(), one->notes.end(), [](const std::string& n) { return n.find("nobody to send it to") != std::string::npos; }));
}

/// Rests, and shows the last answer it heard.
class Listens : public GameState {
public:
  int heard = 0, updates = 0;
  Listens() {
    rests = true;
    root.add<Text>("Heard {}", &heard);
    hear<Answer>([this](const Answer& a) { heard = int(a.n); });
  }
  void update(double) override { ++updates; }
};

ZEN_TEST("a game at rest that hears a message says so to the player, who updates it again") {
  loom::Switchboard bus;
  auto audience = std::make_unique<detail::Audience>();
  detail::Audience& player = *audience;
  const loom::WeaveId id = bus.register_weave(std::move(audience), loom::emit_default_grant(player),
                                              std::vector<std::string>{role::conductor, role::screen, role::sound, role::shelf});
  Stage<Listens, Hears<Answer>, Says<Question>>* stage = nullptr;
  const loom::WeaveId game = mount_stage<Stage<Listens, Hears<Answer>, Says<Question>>>(bus, role::game, &stage);
  const auto say = [&](const auto& m) {
    bus.send(game, loom::Message(loom::to_value(m), id));
    bus.drain_until_idle();
  };
  say(msg::Begin{});
  // As a player does it: no step while the picture says that nothing will change.
  const auto play = [&](int steps) {
    int taken = 0;
    for (int i = 0; i < steps && !player.picture.rests; ++i, ++taken) say(msg::Step{.number = i, .dt = 1.0 / 60, .width = 400, .height = 300});
    return taken;
  };
  (void)play(600);
  ZEN_CHECK(player.picture.rests);
  const auto shows = [&](const char* words) {
    for (const Mark& m : read_ink(as_text(player.picture.ink)))
      if (m.text == words) return true;
    return false;
  };
  ZEN_CHECK(shows("Heard 0"));
  say(Answer{7});
  ZEN_CHECK(!player.picture.rests);
  const int taken = play(600);
  ZEN_CHECK(taken >= 30 && taken < 60); // for the moment in which a list comes to rest, and then it rests again
  ZEN_CHECK(player.picture.rests && shows("Heard 7"));
  const int pictures = player.pictures;
  (void)play(1), say(Question{1}); // one that it does not hear changes nothing
  ZEN_CHECK_SAME(player.pictures, pictures);
}

ZEN_TEST("a value is changed while the game runs") {
  Game g;
  g.change("at/x", 300);
  ZEN_CHECK_SAME(g.state<Play>()->at.x, 300.0);
  ZEN_CHECK_SAME(g.kept("at/x").as_number().value_or(0), 300.0);
}

ZEN_TEST("what happened in a frame is there in its order, but for what was used up") {
  using Kind = Event::Kind;
  Input input;
  const std::vector<Event> all{{Kind::Typed, 0, {}, "ls"},    {Kind::KeyDown, std::int64_t(Key::Enter), {}, {}}, {Kind::KeyUp, std::int64_t(Key::Enter), {}, {}},
                               {Kind::Typed, 0, {}, "cd"},    {Kind::MouseDown, 0, {3, 4}, {}},                  {Kind::KeyDown, std::int64_t(Key::Enter), {}, {}}};
  const auto said = [&] {
    std::string out;
    for (const Event& e : input.happened()) out += e.kind == Kind::Typed ? e.text : e.kind == Kind::KeyDown ? "!" : e.kind == Kind::KeyUp ? "^" : "m";
    return out;
  };
  input.step(1.0 / 60, all);
  ZEN_CHECK_SAME(said(), std::string("ls!^cdm!"));
  input.take_mouse();
  ZEN_CHECK_SAME(said(), std::string("ls!^cd!"));
  input.take(Key::Enter);
  ZEN_CHECK_SAME(said(), std::string("lscd"));
  input.take_keys();
  ZEN_CHECK_SAME(said(), std::string());
  input.step(1.0 / 60, all), input.settle();
  ZEN_CHECK_SAME(said(), std::string());
}

ZEN_TEST("a key that a component used is not repeated to the game while it stays down") {
  Input input;
  const auto key = [](Event::Kind kind) { return std::vector<Event>{{kind, std::int64_t(Key::Enter)}}; };
  input.step(1.0 / 60, key(Event::Kind::KeyDown));
  input.step(1.0 / 60, key(Event::Kind::KeyAgain));
  ZEN_CHECK(input.repeated(Key::Enter));
  input.take(Key::Enter);
  input.step(1.0 / 60, key(Event::Kind::KeyAgain));
  ZEN_CHECK(!input.repeated(Key::Enter)); // it counts as up until it is pressed again
  input.step(1.0 / 60, key(Event::Kind::KeyDown));
  ZEN_CHECK(input.repeated(Key::Enter));
}

namespace {
/// A button in the middle of a game that looks where the mouse is.
class Aims : public GameState {
public:
  bool asked = false, over = false;
  int clicks = 0;
  Aims() {
    root.add<Button>("Begin").size(fill(), fill()).shown_when([this] { return !asked; })
        .on_click([this] { asked = true; });
  }
  void update(double) override {
    over = input.mouse_over();
    clicks += input.clicked();
  }
};
} // namespace

ZEN_TEST("the mouse is over the game again as soon as what covered it is gone, without moving") {
  Rehearsal<Aims> g;
  g.move_mouse({100, 100});
  ZEN_CHECK(!g.state<Aims>()->over);
  g.click("Begin");
  g.step();
  ZEN_CHECK(g.state<Aims>()->over);
  ZEN_CHECK_SAME(g.state<Aims>()->clicks, 0); // the click that began it is still not the game's
  g.state<Aims>()->asked = false;
  g.step(2);
  ZEN_CHECK(!g.state<Aims>()->over);
}

namespace {
class Draws : public GameState {
public:
  double held = 0;
  int doubled = 0;
  ZEN_KEEP(held, doubled);
  void update(double) override {
    if (input.released(Key::Space)) held = input.held_for(Key::Space);
    doubled += input.double_tapped(Key::Space);
  }
};
} // namespace

ZEN_TEST("a key is held for as many seconds as the game went on, however few pictures it made") {
  for (const int times : {1, 2, 6}) { // updates for each picture: a slow machine makes more
    StageCore stage(detail::KindOf<Draws>::it, {});
    stage.begin({});
    const auto step = [&](std::optional<Event::Kind> kind = {}) {
      msg::Step s{.dt = 1.0 / 60, .times = times, .width = 960, .height = 600};
      if (kind) s.events.push_back({std::int64_t(*kind), std::int64_t(Key::Space)});
      stage.step(s);
    };
    const auto wait = [&](double seconds) {
      for (int i = 0; i < int(std::lround(seconds * 60)) / times; ++i) step();
    };
    step(Event::Kind::KeyDown);
    wait(1);
    step(Event::Kind::KeyUp);
    wait(0.5); // too long for a double tap
    step(Event::Kind::KeyDown);
    const auto kept = [&](const char* name) { return stage.kept().at(name)->as_number().value_or(-1); };
    ZEN_CHECK_NEAR(kept("states/0/kept/held"), 1, 6.5 / 60);
    ZEN_CHECK_SAME(kept("states/0/kept/doubled"), 0.0);
  }
}

namespace {
/// Another state comes over it by itself, while its button is held or the mouse rests on it.
class Market : public GameState {
public:
  int bought = 0;
  Component* buy = nullptr;
  Market() {
    buy = &root.add<Button>("Buy").tooltip("costs ten").on_click([this] { ++bought; });
  }
  void update(double) override {
    waited = buy->hovered() ? waited + 1 : 0;
    if (waited == 5) push<News>();
  }

private:
  class News : public GameState {
  public:
    News() {
      see_through = true;
      root.add<Text>("Rain today").pin(Spot::Bottom);
    }
    void update(double) override {
      if (input.pressed(Key::Escape)) pop();
    }
  };
  int waited = 0;
};
} // namespace

ZEN_TEST("a button held as another state comes over it is not clicked when that one goes") {
  Rehearsal<Market> g;
  const Vector2 on = g.state<Market>()->buy->box().center();
  g.drag(on, on); // down for eight updates, and let go over the news
  ZEN_CHECK_SAME(g.states(), 2);
  g.press(Key::Escape);
  ZEN_CHECK_SAME(g.states(), 1);
  g.step();
  ZEN_CHECK_SAME(g.state<Market>()->bought, 0);
  g.click("Buy");
  ZEN_CHECK_SAME(g.state<Market>()->bought, 1);
}

ZEN_TEST("what a state says of the part under the mouse goes when another state is over it") {
  Rehearsal<Market> g;
  g.move_mouse(g.state<Market>()->buy->box().center());
  g.step(10);
  ZEN_CHECK_SAME(g.states(), 2);
  g.run(1);
  ZEN_CHECK(g.sees("Rain today") && g.sees("Buy") && !g.sees("costs ten"));
}

namespace {
class Calm : public GameState {
public:
  Calm() {
    rests = true;
    root.add<Button>("Buy").size(100, 40).tooltip("costs ten");
  }
};
} // namespace

ZEN_TEST("a state rests half a second after the player did something, however fast the display is") {
  for (const int a_second : {50, 60, 144, 240}) {
    loom::Switchboard bus;
    auto made = std::make_unique<detail::Audience>();
    detail::Audience& audience = *made;
    const loom::WeaveId me = bus.register_weave(std::move(made), loom::emit_default_grant(audience),
                                                std::vector<std::string>{role::conductor, role::screen, role::sound, role::shelf});
    const loom::WeaveId game = mount_stage<Stage<Calm>>(bus, role::game);
    const auto tell = [&](const auto& m) {
      bus.send(game, loom::Message(loom::to_value(m), me));
      bus.drain_until_idle();
    };
    tell(msg::Begin{});
    int steps = 0;
    const auto step = [&](std::vector<msg::InputEvent> events = {}) {
      tell(msg::Step{.dt = 1.0 / a_second, .width = 960, .height = 600, .events = std::move(events)});
      ++steps;
    };
    step({{std::int64_t(Event::Kind::MouseMove), 0, 50, 20, ""}});
    for (steps = 0; steps < 1000 && !audience.picture.rests;) step();
    ZEN_CHECK_NEAR(double(steps) / a_second, 0.5, 0.05);
    bool told = false; // the tooltip of what the mouse was left on is there by then
    for (const Mark& m : read_ink(as_text(audience.picture.ink))) told |= m.text == "costs ten";
    ZEN_CHECK(told);
  }
}

namespace {
/// A list longer than its room, with a button below that must not be pressed by mistake.
class Shelf : public GameState {
public:
  std::vector<std::string> did;
  ScrollView* list = nullptr;
  Shelf() {
    list = &root.add<ScrollView>().size(fill(), 100);
    for (int i = 0; i < 9; ++i) add(*list, "jar " + std::to_string(i)).height(40);
    add(*list, "last").height(40);
    add(root, "Empty the shelf").size(fill(), 300);
    add(root, "last one out").height(40);
  }

private:
  Button& add(Layout& to, const std::string& words) {
    return to.add<Button>(words).on_click([this, words] { did.push_back(words); });
  }
};
} // namespace

ZEN_TEST("a test clicks what a player could, and is told when that is out of view") {
  Rehearsal<Shelf> g;
  const auto told = [&](const char* words) {
    try {
      g.click(words);
    } catch (const std::exception& e) {
      return std::string(e.what());
    }
    return std::string();
  };
  ZEN_CHECK(told("jar 8").find("out of view") != std::string::npos);
  ZEN_CHECK(told("last").find("out of view") != std::string::npos); // and not another that holds the word
  ZEN_CHECK(told("jam").find("Nothing says") != std::string::npos);
  ZEN_CHECK(g.state<Shelf>()->did.empty());
  g.click("jar 2"); // its upper half is seen, and its middle is not
  ZEN_CHECK(g.state<Shelf>()->did == std::vector<std::string>{"jar 2"});
  g.state<Shelf>()->list->scroll_to_end();
  g.step(2);
  g.click("last");
  ZEN_CHECK_SAME(g.state<Shelf>()->did.back(), std::string("last"));
}

namespace {
class Counts : public GameState {
public:
  int updates = 0, repeats = 0, pressed = 0;
  double held = 0, longest = 0;
  void update(double dt) override {
    ++updates, longest = std::max(longest, dt);
    repeats += input.repeated(Key::Right), pressed += input.pressed(Key::Right);
    if (input.released(Key::Right)) held = input.held_for(Key::Right);
  }
};
} // namespace

ZEN_TEST("a rehearsal repeats a key, and goes as on another display or a machine too slow for its own") {
  Rehearsal<Counts> g;
  Counts& c = *g.state<Counts>();
  g.hold(Key::Right);
  g.repeat(Key::Right, 3);
  g.release(Key::Right);
  ZEN_CHECK_SAME(c.pressed, 1);
  ZEN_CHECK_SAME(c.repeats, 4); // as it goes down, and three times more
  ZEN_CHECK_NEAR(c.held, 4.0 / 60, 1e-9);

  // A display of 144 pictures a second: as much time goes by, in more and shorter updates.
  c.updates = 0, c.longest = 0;
  g.display(144);
  g.run(0.5);
  ZEN_CHECK_SAME(c.updates, 72);
  ZEN_CHECK_NEAR(c.longest, 1.0 / 144, 1e-12);
  // A machine that needs the time of three for each: the updates are all made, with fewer pictures.
  c.updates = 0;
  g.display(60, 3);
  g.run(1);
  ZEN_CHECK_SAME(c.updates, 60);
  g.step(4); // three with one picture, and one with the next
  ZEN_CHECK_SAME(c.updates, 64);
  c.pressed = 0;
  g.press(Key::Right); // seen by the first of three
  ZEN_CHECK_SAME(c.pressed, 1);
  ZEN_CHECK_NEAR(c.held, 3.0 / 60, 1e-9);
}

namespace {
/// A hundred names, a box to write in for each, in a list that builds those in view.
class Names : public GameState {
public:
  using GameState::load_game, GameState::save_game;
  std::vector<std::string> names = std::vector<std::string>(100);
  ZEN_KEEP(names);
  Names() {
    root.add<Text>("Who comes?");
    list = &root.add<ScrollView>().size(fill(), fill());
    list->add<VirtualList>([this] { return int(names.size()); }, 40.0, [this](Layout& row, int i) {
      row.add<TextBox>(&names[std::size_t(i)]).name("name");
    });
  }
  Component* find(const char* what) { return root.find(what); }
  ScrollView* list = nullptr;
};

bool newer = false; ///< the code as it stands has one more box, above the others, and one fewer below

class Letter : public GameState {
public:
  std::string to, words, sign, subject;
  ZEN_KEEP(to, words, sign, subject);
  Letter() {
    if (newer) root.add<TextBox>(&subject);
    root.add<TextBox>(&to);
    root.add<TextBox>(&words).name("words");
    if (!newer) root.add<TextBox>(&sign).name("sign");
  }
  Component* find(const char* what) { return root.find(what); }
};
} // namespace

ZEN_TEST("whoever types in a row of a long list goes on in it after new code, a step back and a load") {
  for (const int first : {0, 1, 7, 30, 85}) { // the first row in view
    for (const int how : {0, 1, 2}) {
      Rehearsal<Names> g;
      g.state<Names>()->list->scroll_to({0, first * 40.0});
      g.step(60);
      const int row = first + 6;
      g.click(Vector2{100, 23.0 + 6 * 40 + 20});
      g.type("ab");
      ZEN_CHECK_SAME(g.state<Names>()->names[std::size_t(row)], std::string("ab"));
      g.press(Key::Left);
      if (how == 0) g.reload();
      if (how == 1) g.recall(g.snapshot());
      if (how == 2) g.state<Names>()->save_game(), g.state<Names>()->load_game(), g.step();
      g.step(2);
      g.type("c"); // where the caret was, too
      ZEN_CHECK_SAME(g.state<Names>()->names[std::size_t(row)], std::string("acb"));
      ZEN_CHECK_SAME(g.state<Names>()->list->scrolled().y, first * 40.0);
    }
  }
}

ZEN_TEST("a box with a name keeps the keyboard when new code puts another above it, and nobody has that of one that is gone") {
  newer = false;
  {
    Rehearsal<Letter> g;
    g.click(g.state<Letter>()->find("words")->box().center());
    g.type("Dear");
    newer = true;
    g.reload();
    g.step();
    g.type(" Ada");
    ZEN_CHECK_SAME(g.state<Letter>()->words, std::string("Dear Ada"));
  }
  newer = false;
  {
    Rehearsal<Letter> g;
    g.click(g.state<Letter>()->find("sign")->box().center());
    g.type("Bo");
    newer = true;
    g.reload();
    g.step();
    g.type("b");
    const Letter& now = *g.state<Letter>();
    ZEN_CHECK_SAME(now.to + now.words + now.subject, std::string());
    ZEN_CHECK_SAME(now.sign, std::string("Bo"));
  }
  newer = false;
}

ZEN_TEST("what a Zengine from before kept of the keyboard and the scrolls is read as it was then") {
  Rehearsal<Play, Hears<Answer>, Says<Question>> g;
  g.click(g.state<Play>()->find("name")->box().center());
  g.move_mouse(g.state<Play>()->find("list")->box().center());
  g.turn_wheel(-3);
  // As it was written then: no way to who has the keyboard, and every part by its number.
  Kept all = *Kept::from_bytes(g.snapshot());
  Kept::Map& ui = *all.at("states/0/ui")->map();
  ZEN_CHECK_SAME(ui.back().first, std::string("at"));
  ui.pop_back();
  Kept::Map& parts = *all.at("states/0/ui/parts")->map();
  ZEN_CHECK_SAME(parts.size(), 2u);
  for (auto& [path, own] : parts) path = path == "root.#name" ? "root.5" : path == "root.#list" ? "root.9" : "?";
  g.recall(all.to_bytes());
  g.step();
  g.type("x");
  ZEN_CHECK(g.state<Play>()->name.size() == 4);
  ZEN_CHECK_SAME(dynamic_cast<ScrollView*>(g.state<Play>()->find("list"))->scrolled().y, 180.0);
}
