// The player: code that changes while a game runs, a run written down and done again, saves on
// disk, what comes out of the mixer, and the game as it is handed to people.

#include <handed.hpp>
#include <main.hpp>
#include <player.hpp>
#include <shelf.hpp>
#include <watch.hpp>
#include <zengine/bitmap.hpp>
#include <zengine/rehearsal.hpp>

#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <mutex>
#include <random>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

using namespace zen;
namespace fs = std::filesystem;

namespace {

/// A folder of this test's own, whatever else runs beside it, gone when it is over.
struct Folder {
  fs::path path = fs::canonical(fs::temp_directory_path()) / std::format("zengine-test-{:08x}{:08x}", std::random_device{}(), std::random_device{}());
  Folder() { fs::create_directories(path); }
  ~Folder() {
    std::error_code ignored;
    fs::remove_all(path, ignored);
  }
};

/// New code for a game that runs, and what the game remembers once it has run as it is before.
struct Next {
  const char* code;
  const char* after;
};
/// Puts each in the place of the game's code when what is there has run: its copy was taken, and it
/// has written down what it remembers. However slow the machine, none comes before its time.
void replace_code(const Folder& folder, const fs::path& code, std::initializer_list<Next> with) {
  const auto has_run = [&](int times, const std::string& remembers) {
    std::error_code none_yet;
    bool taken = false;
    for (const auto& each : fs::recursive_directory_iterator(folder.path / ".running", none_yet))
      taken |= each.path().stem().string() == std::format("{}-{}", code.stem().string(), times);
    std::ifstream in(folder.path / "saves" / "remembered.json", std::ios::binary);
    const std::string text(std::istreambuf_iterator<char>(in), {});
    return taken && text.find(remembers) != std::string::npos;
  };
  const auto a_moment = [] { std::this_thread::sleep_for(std::chrono::milliseconds(50)); };
  int times = 0;
  for (const Next& next : with) {
    ++times;
    for (int tries = 0; tries < 1200 && !has_run(times, next.after); ++tries) a_moment();
    std::error_code failed;
    for (fs::copy_file(next.code, code, fs::copy_options::overwrite_existing, failed); failed;
         fs::copy_file(next.code, code, fs::copy_options::overwrite_existing, failed))
      a_moment(); // it is being read
    fs::last_write_time(code, fs::file_time_type::clock::now(), failed);
  }
}

Player::Options options(const Folder& folder, const fs::path& code) {
  Player::Options o;
  o.name = "live";
  o.program = folder.path / "live.exe";
  o.headless = true;
  o.seed = 5;
  o.weaves = {{code, role::game}};
  return o;
}

/// The step at which this version of the game was first heard of.
int step_of(const Player& player, int version) {
  const std::string words = std::format("version {} at step ", version);
  for (const msg::Note& n : player.said()) {
    if (n.words.starts_with(words)) return std::stoi(n.words.substr(words.size()));
  }
  return -1;
}

/// A game that is in this program, as one that is handed out has it.
template <class First>
Player::Options built_in(const Folder& folder) {
  Player::Options o = options(folder, {});
  o.weaves.clear();
  o.built_in = [](loom::Switchboard& bus) { return mount_stage<Stage<First>>(bus, role::game); };
  return o;
}

Player::Event key(double at, Key k) { return {at, {std::int64_t(Event::Kind::KeyDown), std::int64_t(k), 0, 0, ""}, {}}; }

/// How many times the player said something with all of these words in it.
int times_said(const Player& player, std::initializer_list<const char*> words) {
  return int(std::count_if(player.said().begin(), player.said().end(), [&](const msg::Note& n) {
    return std::all_of(words.begin(), words.end(), [&](const char* w) { return n.words.find(w) != std::string::npos; });
  }));
}

class Remembers : public GameState {
public:
  int best = 0;
  ZEN_REMEMBER(best);
  void update(double) override {
    if (input.pressed(Key::B)) best = 100;
    if (input.pressed(Key::S)) save_game("");
  }
};
/// Ends itself when it is told to, and keeps how often it was left.
class Leaves : public GameState {
public:
  int left = 0;
  ZEN_KEEP(left);
  void update(double) override {
    if (input.pressed(Key::Q)) exit();
  }
  void leave() override { ++left; }
};
class Breaks : public GameState {
public:
  void update(double) override {
    if (time() > 0.05) throw std::runtime_error("it broke");
  }
};
class Quiet : public GameState {};
/// Says, wherever it can say anything, words that are no text: a letter of an old code page.
class Mumbles : public GameState {
public:
  static Window window() { return {.title = "Caf\xe9", .width = 200, .height = 100}; }
  void start() override {
    log("caf\xe9");
    save_game("caf\xe9");
    if (has_save("caf\xe9")) log("it was kept");
    play("caf\xe9.wav");
    throw std::runtime_error("no caf\xe9 left");
  }
};
/// A game that is told to begin, and shows nothing.
struct Mute : loom::WeaveBase<Mute, msg::Held, loom::Accept<msg::Begin, msg::Step>> {
  void on(const msg::Begin&, loom::Mail&) {}
  void on(const msg::Step&, loom::Mail&) {}
};
class Lacks : public GameState {
public:
  Lacks() { root.add<Image>("also none.png"); }
  void draw(Graphics& g) override {
    g.draw_image("none.png", {0, 0, 20 + time(), 20});
    g.fill_shader({0, 0, 30 + 100 * time(), 30}, "r = sin(");
  }
};
class Exact : public GameState {
public:
  double third = 1.0 / 3;
  std::int64_t many = 9007199254740993; // one more than a double can say
  ZEN_KEEP(third, many);
};

/// A game that rests, and what a thread beside it sees and does. The thread is the test's, as the
/// waker's own way to the game is all that is tried.
struct Beside {
  std::atomic<int> updates = 0, taken = 0, minute = 0;
  std::atomic<bool> there = false; ///< what the thread has for the game
  std::mutex m;
  Waker waker; ///< under the lock
};
Beside* beside = nullptr;
class Waits : public GameState {
public:
  static Window window() { return {.title = "waits", .width = 200, .height = 100}; }
  Waits() {
    rests = true;
    const std::lock_guard lock(beside->m);
    beside->waker = waker();
  }
  void update(double) override {
    ++beside->updates;
    beside->minute = int(wall_clock.utc().time_since_epoch().count());
    if (beside->there.exchange(false)) ++beside->taken;
  }
};

/// One that rests with a picture on it.
class Shows : public Waits {
public:
  Shows() { root.add<Image>("one.png"); }
};

#if defined(_WIN32)
using Thread = DWORD;
Thread this_thread() { return GetCurrentThreadId(); }
/// Ends the player's wait, which SDL's own events do not: a message does.
void look_up(Thread game) { PostThreadMessageW(game, WM_NULL, 0, 0); }
/// What it has used of a processor until now, in ms.
std::int64_t spent_by(Thread game) {
  const HANDLE thread = OpenThread(THREAD_QUERY_INFORMATION, FALSE, game);
  FILETIME made, ended, kernel, user;
  ZEN_CHECK(GetThreadTimes(thread, &made, &ended, &kernel, &user));
  CloseHandle(thread);
  return (std::int64_t(kernel.dwLowDateTime) + user.dwLowDateTime) / 10000;
}
/// Where a real window may be that no screen shows: a desktop of the test's own.
struct Unshown {
  HDESK desk = CreateDesktopW(std::format(L"zengine-test-{}", GetCurrentProcessId()).c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
  Unshown() { ZEN_CHECK(desk && SetThreadDesktop(desk)); }
  ~Unshown() { CloseDesktop(desk); }
};
#else
using Thread = pid_t;
Thread this_thread() { return gettid(); }
void look_up(Thread) {} // it looks by itself
std::int64_t spent_by(Thread game) {
  std::ifstream in(std::format("/proc/self/task/{}/schedstat", game));
  std::int64_t ns = 0;
  in >> ns;
  ZEN_CHECK(ns > 0);
  return ns / 1'000'000;
}
/// SDL's own window that is nowhere: a test has no display to count on.
struct Unshown {
  Unshown() { SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy"); }
  ~Unshown() { SDL_ResetHint(SDL_HINT_VIDEO_DRIVER); }
};
#endif

/// Something happens to the window.
void to_window(Thread game, SDL_EventType what) {
  SDL_Event e{};
  e.type = what;
  SDL_PushEvent(&e);
  look_up(game);
}
/// Runs a game in a window that no screen shows, with `other` beside it, and closes the window when that is done.
/// `how` may change its options; `after` is given the player once it has run.
template <class First = Waits>
void run_beside(const std::function<void(Thread game)>& other, const std::function<void(Player::Options&)>& how = {},
                const std::function<void(const Player&)>& after = {}) {
  std::atomic<Thread> game = 0;
  std::thread thread([&] {
    const Unshown place;
    ZEN_CHECK(SDL_Init(SDL_INIT_VIDEO));
    {
      Folder folder;
      Player::Options o = built_in<First>(folder);
      o.headless = false, o.silent = true;
      if (how) how(o);
      Player player(std::move(o));
      game = this_thread();
      ZEN_CHECK_SAME(player.run(), 0);
      if (after) after(player);
    }
    SDL_Quit();
  });
  while (game == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
  other(game);
  to_window(game, SDL_EVENT_QUIT);
  thread.join();
}
bool within(int ms, const std::function<bool()>& what) {
  for (int i = 0; i < ms / 5 && !what(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  return what();
}
/// The updates have stopped for a while.
bool at_rest(int ms = 3000) {
  return within(ms, [] {
    const int before = beside->updates;
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    return before > 0 && beside->updates == before;
  });
}
void wake_with_something() {
  beside->there = true;
  const std::lock_guard lock(beside->m);
  beside->waker.wake();
}

struct Wisher : loom::WeaveBase<Wisher, msg::Held, loom::Accept<msg::Note>, loom::Emit<msg::WindowWish, msg::Picture>> {
  void on(const msg::Note&, loom::Mail&) {}
};
struct AnySave : loom::WeaveBase<AnySave, msg::Held, loom::Accept<msg::Note>, loom::Emit<msg::Save, msg::DropSave>> {
  void on(const msg::Note&, loom::Mail&) {}
};

} // namespace

ZEN_TEST("a window is as large as its screen's letters want it, and never larger than the screen") {
  const Vector2 game{1230, 680}, full{1920, 1032};
  ZEN_CHECK(window_size(game, true, 1, full) == game);
  const Vector2 larger = window_size(game, true, 1.25, full);
  ZEN_CHECK_NEAR(larger.x, 1230 * 1.25, 1e-9);
  const Vector2 held = window_size(game, true, 1.5, full); // 1845 by 1020 would hide its lower edge
  ZEN_CHECK_NEAR(held.y, 972, 1e-9);
  ZEN_CHECK_NEAR(held.x / held.y, game.x / game.y, 1e-9);
  ZEN_CHECK(window_size(game, false, 1.5, full) == game); // its letters would not grow with it
  const Vector2 laptop = window_size(game, true, 1, {1366, 720});
  ZEN_CHECK(laptop.y <= 660 && laptop.x <= 1346 && laptop.y > 659);
  ZEN_CHECK(window_size(game, true, 0, full) == game); // a screen that does not say
}

ZEN_TEST("new code is taken in while the game runs, and the game goes on from where it was") {
  const Folder folder;
  const fs::path code = folder.path / "live-code.dll";
  fs::copy_file(LIVE_1, code);
  Player::Options o = options(folder, code);
  o.saves = folder.path / "saves";
  o.recipe = Recipe{}; // it watches its code, and has nothing to build it from

  std::thread at_work([&] { replace_code(folder, code, {{LIVE_2, "\"version\": 1"}, {LIVE_3, "\"version\": 2"}}); });
  Player player(std::move(o));
  player.run(); // until the third version ends the game
  at_work.join();

  // Not one step was lost or done twice: the first version counted up, and the others down.
  const int first = step_of(player, 1), second = step_of(player, 2), third = step_of(player, 3);
  ZEN_CHECK_SAME(first, 1);
  ZEN_CHECK(second > 1 && third > second);
  const Kept kept = player.now();
  const auto number = [&](const char* name) {
    const Kept* at = kept.at(std::string("states/0/kept/") + name);
    return at ? int(at->as_whole().value_or(-1)) : -1;
  };
  ZEN_CHECK(number("steps") >= third + 29);
  ZEN_CHECK_SAME(number("count"), 2 * (second - 1) - number("steps"));
  ZEN_CHECK_SAME(number("more"), 7); // new with the second version, so it is what that says
  for (const msg::Note& n : player.said()) {
    if (n.trouble) ZEN_CHECK_SAME(n.words, "");
  }
}

ZEN_TEST("a game built with another Zengine is refused in words, and is not left standing") {
  const Folder folder;
  const fs::path code = folder.path / "early-code.dll";
  fs::copy_file(LIVE_EARLY, code);
  std::string said;
  try {
    Player player(options(folder, code));
  } catch (const std::exception& e) {
    said = e.what();
  }
  ZEN_CHECK(said.find("built with another Zengine") != std::string::npos);
}

ZEN_TEST("new code built with another Zengine is refused in words, and the game plays on as it was") {
  const Folder folder;
  const fs::path code = folder.path / "live-code.dll";
  fs::copy_file(LIVE_1, code);
  Player::Options o = options(folder, code);
  o.saves = folder.path / "saves";
  o.recipe = Recipe{};
  std::thread at_work([&] {
    replace_code(folder, code, {{LIVE_EARLY, "\"version\": 1"}, {LIVE_2, "\"version\": 1"}, {LIVE_3, "\"version\": 2"}});
  });
  Player player(std::move(o));
  player.run(); // until the third version ends the game
  at_work.join();
  ZEN_CHECK_SAME(times_said(player, {"new code", "built with another Zengine"}), 1);
  ZEN_CHECK_SAME(step_of(player, 1), 1); // its first, before the refused one came
  ZEN_CHECK(step_of(player, 2) > 1);
}

ZEN_TEST("a game begins whatever its saves folder holds, and what it is given to remember") {
  for (const char* name : {"100%best.save.json", "%ff%fe.save.json", "%.save.json", "%zz.save.json"}) {
    const Folder folder;
    Player::Options o = built_in<Remembers>(folder);
    o.saves = folder.path / "saves", o.after = 0.05;
    fs::create_directories(o.saves);
    std::ofstream(o.saves / name) << "{}";
    std::ofstream(o.saves / "remembered.json") << "[]";
    Player player(std::move(o));
    ZEN_CHECK_SAME(player.run(), 0);
    ZEN_CHECK(player.now().at("states/0") != nullptr);
  }
}

ZEN_TEST("words that are no text are said with a mark for what cannot be read, and stop nothing") {
  const Folder folder;
  Player::Options o = built_in<Mumbles>(folder);
  o.saves = folder.path / "saves", o.after = 0.05;
  Player player(std::move(o));
  player.run();
  ZEN_CHECK_SAME(times_said(player, {"caf\xef\xbf\xbd"}) >= 2, true); // the note, and the trouble
  ZEN_CHECK_SAME(times_said(player, {"it was kept"}), 1);
  ZEN_CHECK(!Shelf(folder.path / "saves").all().empty());
}

ZEN_TEST("a game that shows nothing when it is told to begin ends the program in words") {
  const Folder folder;
  Player::Options o = options(folder, {});
  o.weaves.clear(), o.after = 0.05;
  o.built_in = [](loom::Switchboard& bus) {
    auto mute = std::make_unique<Mute>();
    Mute* raw = mute.get();
    return bus.register_weave(std::move(mute), loom::emit_default_grant(*raw), std::string(role::game));
  };
  std::string said;
  try {
    Player player(std::move(o));
    player.run();
  } catch (const std::exception& e) {
    said = e.what();
  }
  ZEN_CHECK(said.find("did not begin") != std::string::npos);
}

ZEN_TEST("a file in the saves folder is no trouble, whatever letters are in its name") {
  const Folder folder;
  const fs::path saves = folder.path / "saves";
  fs::create_directories(saves);
#if defined(_WIN32)
  for (const wchar_t* name : {L"\u65e5\u672c.txt", L"\xd83d\xde00.save.json", L"half \xd83d.txt", L"half \xdc00.save.json"})
#else // where a name is bytes, and they need not be a text
  for (const char* name : {"\xe6\x97\xa5\xe6\x9c\xac.txt", "\xf0\x9f\x98\x80.save.json", "half \xed\xa0\xbd.txt", "half \xff.save.json"})
#endif
    std::ofstream(saves / name) << "{}";
  for (const auto& each : fs::directory_iterator(saves)) {
    const std::string name = detail::utf8(each.path().filename());
    ZEN_CHECK_SAME(detail::whole_text(name), name); // Loom refuses a message for one byte that is none
  }
  Shelf shelf(saves);
  for (const msg::Save& s : shelf.all()) ZEN_CHECK(!s.slot.empty());
}

ZEN_TEST("what a state that is away remembers is still in its file once new code is taken in") {
  const Folder folder;
  const fs::path code = folder.path / "away-code.dll";
  fs::copy_file(LIVE_AWAY, code);
  Player::Options o = options(folder, code);
  o.saves = folder.path / "saves";
  o.recipe = Recipe{};
  std::thread at_work([&] { replace_code(folder, code, {{LIVE_AWAY, "\"best\": 100"}}); }); // the same code, built again
  Player player(std::move(o));
  player.run();
  at_work.join();
  ZEN_CHECK_SAME(times_said(player, {"New code is running"}), 1);
  const auto kept = Kept::from_bytes(as_text(Shelf(folder.path / "saves").remembered()));
  const Kept *best = kept ? kept->at("Round/best") : nullptr, *volume = kept ? kept->at("Lobby/volume") : nullptr;
  ZEN_CHECK(best && best->as_whole() == 100);
  ZEN_CHECK(volume && volume->as_whole() == 3);
}

ZEN_TEST("a run that was written down ends the same when it is done again") {
  const Folder folder;
  const fs::path file = folder.path / "run";
  std::string first, again;
  {
    Player::Options o = options(folder, PONG_CODE);
    o.record = file;
    o.after = 12;
    using Kind = Event::Kind;
    o.script = {{0.2, {std::int64_t(Kind::KeyDown), std::int64_t(Key::Enter), 0, 0, ""}, {}},
                {0.3, {std::int64_t(Kind::KeyUp), std::int64_t(Key::Enter), 0, 0, ""}, {}},
                {2.0, {std::int64_t(Kind::KeyDown), std::int64_t(Key::S), 0, 0, ""}, {}},
                {2.4, {std::int64_t(Kind::KeyUp), std::int64_t(Key::S), 0, 0, ""}, {}}};
    Player player(std::move(o));
    player.run();
    first = player.now().to_text();
  }
  {
    Player::Options o = options(folder, PONG_CODE);
    o.replay = file;
    o.seed = 99; // the run says what its luck was
    Player player(std::move(o));
    player.run();
    again = player.now().to_text();
  }
  ZEN_CHECK(first.find("\"Pong\"") != std::string::npos);
  ZEN_CHECK(first == again);
}

/// Writes down each time the clock says.
class Diary : public GameState {
public:
  std::vector<std::string> pages;
  ZEN_KEEP(pages);
  void start() override { write(); }
  void update(double) override {
    if (pages.back() != words()) write();
  }

private:
  std::string words() const { return std::format("{:%F %H:%M} {}", wall_clock.here(), wall_clock.ahead()); }
  void write() { pages.push_back(words()); }
};
std::string pages_of(const Player& player) {
  const Kept now = const_cast<Player&>(player).now();
  const Kept* pages = now.at("states/0/kept/pages");
  std::string all;
  if (pages && pages->list())
    for (const Kept& p : *pages->list()) all += *p.as_text() + ", ";
  return all;
}

ZEN_TEST("a run that is done again sees the times it saw, whatever the clock says by then") {
  const Folder folder;
  Player::Options o = built_in<Diary>(folder);
  o.clock = read_clock("2026-12-31 23:58-07:00");
  o.record = folder.path / "run", o.after = 130;
  std::string first;
  {
    Player player(std::move(o));
    player.run();
    first = pages_of(player);
  }
  ZEN_CHECK_SAME(first, std::string("2026-12-31 23:58 -420min, 2026-12-31 23:59 -420min, 2027-01-01 00:00 -420min, "));
  o = built_in<Diary>(folder);
  o.replay = folder.path / "run"; // and the machine's own clock
  Player player(std::move(o));
  player.run();
  ZEN_CHECK_SAME(pages_of(player), first);
}

ZEN_TEST("a game is told the machine's time, in its zone, and only when it is another") {
  using namespace std::chrono;
  const ClockSays says = machine_clock();
  const auto now = floor<minutes>(system_clock::now());
  ZEN_CHECK(std::abs(says.minute - now.time_since_epoch().count()) <= 1);
  ZEN_CHECK_SAME(says.ahead, std::int64_t(duration_cast<minutes>(current_zone()->get_info(now).offset).count()));

  std::vector<msg::InputEvent> events;
  ClockTeller teller(ClockSet{{100, 60}, 0});
  teller.tell(events), teller.tell(events), teller.tell(events, 59.9);
  ZEN_CHECK_SAME(events.size(), std::size_t(1));
  ZEN_CHECK_NEAR(teller.seconds_left(59.5), 0.5, 0.001);
  teller.tell(events, 60); // a minute on
  ZEN_CHECK_SAME(events.size(), std::size_t(2));
  ZEN_CHECK_SAME(events.back().which, std::int64_t(101));
  ZEN_CHECK_SAME(events.back().x, 60.0);
  teller.again(); // the game was made anew
  teller.tell(events, 60);
  ZEN_CHECK_SAME(events.size(), std::size_t(3));
}

ZEN_TEST("a time is read as a clock on the wall says it, and what is none is refused") {
  const auto says = [](const char* words) {
    const auto c = read_clock(words);
    return c ? std::format("{} {}{}", c->says.minute, c->says.ahead, c->seconds > 0 ? std::format(" and {} s", c->seconds) : "") : std::string("no");
  };
  ZEN_CHECK_SAME(says("1970-01-01 00:00"), std::string("0 0"));
  ZEN_CHECK_SAME(says("1970-01-02T01:30Z"), std::string("1530 0"));
  ZEN_CHECK_SAME(says("1970-01-01 01:00+01:00"), std::string("0 60"));
  ZEN_CHECK_SAME(says("1970-01-01 00:00-03:30"), std::string("210 -210"));
  ZEN_CHECK_SAME(says("2024-02-29 00:00"), std::string("28486080 0"));
  ZEN_CHECK_SAME(says("1970-01-01 01:00:58+01:00"), std::string("0 60 and 58 s"));
  for (const char* none : {"", "noon", "2023-02-29 00:00", "2026-13-01 00:00", "2026-12-31", "2026-12-31 24:00", "2026-12-31 23:60", "2026-12-31 23:59:60",
                           "2026-12-31 23:59 tomorrow", "2026-12-31 23:59+1", "2026-12-31 23:59+01:00x"})
    ZEN_CHECK_SAME(says(none), std::string("no"));
}

ZEN_TEST("a run says where it ends, the same when it is done again, wherever its files are") {
  const auto end_of = [](Player::Options o) {
    Player player(std::move(o));
    player.run();
    std::string all;
    for (const msg::Note& n : player.said())
      if (n.words.starts_with("The run ends")) all += n.words + "\n";
    return all;
  };
  struct Way {
    const char* name;
    bool quits, moved;
  };
  for (const Way way : {Way{"by its time", false, false}, Way{"in another folder", false, true}, Way{"by its own Quit", true, false}}) {
    const Folder folder;
    Player::Options o = built_in<Leaves>(folder);
    o.assets = folder.path / "assets", o.record = folder.path / "run", o.after = 0.5;
    if (way.quits) o.script = {key(0.2, Key::Q)};
    const std::string first = end_of(std::move(o));
    o = built_in<Leaves>(folder);
    o.assets = folder.path / (way.moved ? "elsewhere" : "assets"), o.replay = folder.path / "run";
    const std::string again = end_of(std::move(o));
    if (std::count(first.begin(), first.end(), '\n') != 1 || first != again)
      testing::failed(__FILE__, __LINE__, std::format("{}: {} and then {}", way.name, first, again));
  }
}

ZEN_TEST("saves are kept in files, and broken files are passed over") {
  const Folder folder;
  loom::Switchboard bus;
  auto shelf = std::make_unique<Shelf>(folder.path / "saves");
  Shelf* raw = shelf.get();
  const loom::WeaveId id = bus.register_weave(std::move(shelf), loom::emit_default_grant(*raw), std::string(role::shelf));
  auto game = std::make_unique<AnySave>();
  AnySave* raw_game = game.get();
  const loom::WeaveId from = bus.register_weave(std::move(game), loom::emit_default_grant(*raw_game), std::string(role::game));
  const auto send = [&](const auto& m) {
    bus.send(id, loom::Message(loom::to_value(m), from));
    bus.drain_until_idle();
  };
  Kept kept{Kept::Map{}};
  kept["level"] = 3;
  send(msg::Save{"slot/1: \"mine\"", as_bytes(kept.to_bytes())}); // no file could be called that
  send(msg::Remember{as_bytes(kept.to_bytes())});
  send(msg::Save{"", as_bytes(Kept(Kept::Map{}).to_bytes())}); // no name is not the memory's
  send(msg::DropSave{""});
  ZEN_CHECK_SAME(raw->all().size(), 1u);
  for (const msg::Save& s : raw->all()) {
    ZEN_CHECK_SAME(s.slot, "slot/1: \"mine\"");
    ZEN_CHECK(Kept::from_bytes(as_text(s.kept)) == kept);
  }
  ZEN_CHECK(Kept::from_bytes(as_text(raw->remembered())) == kept);
  std::ofstream(folder.path / "saves" / "half.save.json") << "{ \"states\": [";
  std::ofstream(folder.path / "saves" / u8"\u65e5\u672c \U0001F600.txt") << "somebody else's";
  ZEN_CHECK_SAME(raw->all().size(), 1u);
  send(msg::DropSave{"slot/1: \"mine\""});
  ZEN_CHECK_SAME(raw->all().size(), 0u);
}

ZEN_TEST("a save with no name leaves what is remembered as it was") {
  const Folder folder;
  const auto run = [&](std::vector<Player::Event> script) {
    Player::Options o = built_in<Remembers>(folder);
    o.saves = folder.path / "saves";
    o.script = std::move(script);
    o.after = 3;
    Player player(std::move(o));
    player.run();
    const Kept kept = player.now();
    const Kept* best = kept.at("states/0/kept/best");
    return best ? best->as_whole().value_or(-1) : -1;
  };
  ZEN_CHECK_SAME(run({key(0.1, Key::B), key(2.5, Key::S)}), 100); // after it was noted
  ZEN_CHECK_SAME(run({}), 100);
}

ZEN_TEST("a game that broke ends its program with an error, and one that did not, without") {
  const Folder folder;
  for (const bool breaks : {false, true}) {
    Player::Options o = breaks ? built_in<Breaks>(folder) : built_in<Quiet>(folder);
    o.after = 0.3;
    ZEN_CHECK_SAME(Player(std::move(o)).run() != 0, breaks);
  }
}

ZEN_TEST("a picture and a shader that cannot be read say why, once each") {
  const Folder folder;
  Player::Options o = built_in<Lacks>(folder);
  o.after = 0.5;
  Player player(std::move(o));
  player.run();
  ZEN_CHECK_SAME(times_said(player, {" none.png"}), 2);
  ZEN_CHECK_SAME(times_said(player, {"also none.png"}), 1);
  ZEN_CHECK_SAME(times_said(player, {"shader", "sin("}), 1);
}

ZEN_TEST("Enter on a number in the workbench leaves it exactly as it was") {
  const Folder folder;
  Player::Options o = built_in<Exact>(folder);
  o.width = 1400, o.height = 600;
  o.workbench = true;
  o.script = {{0.2, {}, "0.333333"}, key(0.5, Key::Enter), {0.8, {}, "9007199254740993"}, key(1.1, Key::Enter)};
  o.after = 1.5;
  Player player(std::move(o));
  player.run();
  const Kept kept = player.now();
  ZEN_CHECK(kept.at("states/0/kept/third")->as_number() == 1.0 / 3);
  ZEN_CHECK_SAME(kept.at("states/0/kept/many")->as_whole().value_or(0), 9007199254740993);
}

ZEN_TEST("a game in a folder with any letters in its name runs, with its files, made or handed out") {
  const Folder folder;
  const fs::path here = folder.path / u8"\u00e9t\u00e9 \u65e5\u672c";
  fs::create_directories(here / "assets");
  const auto words = [](const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
  };
  {
    const std::string png = write_png(Bitmap(3, 2));
    std::ofstream(here / "assets" / u8"\u00e9.png", std::ios::binary).write(png.data(), std::streamsize(png.size()));
  }
  ZEN_CHECK(Assets(here / "assets").image_size("\xc3\xa9.png") == Vector2(3, 2));

  // While it is made, the program is told where all is in a file beside it.
  fs::copy_file(LIVE_1, here / "live-code.dll");
  const fs::path program = fs::path(std::u8string(reinterpret_cast<const char8_t*>(SDL_GetBasePath()))) / "elsewhere.zengine";
  std::ofstream(program, std::ios::binary)
      << std::format(R"({{"name": "elsewhere", "cmake": "", "build": "", "config": "", "targets": "", "sources": "",)"
                     R"("assets": "{0}/assets", "weaves": "{0}/live-code.dll|zengine.game"}})", words(here));
  const std::string picture = words(here / u8"\u65e5.png");
  std::vector<std::string> said{"elsewhere", "--headless", "--picture", picture, "--after", "0.2"};
  std::vector<char*> argv;
  for (std::string& s : said) argv.push_back(s.data());
  ZEN_CHECK_SAME(player_main(int(argv.size()), argv.data(), {"elsewhere", nullptr, ""}), 0);
  ZEN_CHECK(fs::exists(here / u8"\u65e5.png"));
  fs::remove(program);

  // Handed out, it is a folder that is put anywhere.
  fs::copy(fs::path(PONG_SHIP).parent_path(), here / "pong", fs::copy_options::recursive);
  const std::string pong = words(here / "pong" / fs::path(PONG_SHIP).filename()), saves = words(here / "saves"),
                    second = words(here / u8"\u672c.png");
  const char* const run[] = {pong.c_str(), "--saves", saves.c_str(), "--picture", second.c_str(), nullptr};
  SDL_Process* process = SDL_CreateProcess(run, false);
  int code = -1;
  ZEN_CHECK(process && SDL_WaitProcess(process, true, &code));
  SDL_DestroyProcess(process);
  ZEN_CHECK_SAME(code, 0);
  ZEN_CHECK(fs::exists(here / u8"\u672c.png"));
}

ZEN_TEST("a game that is handed out has the licences of all that is in it") {
  const fs::path licences = fs::path(PONG_SHIP).parent_path() / "licences";
  for (const char* file : {"LICENSE", "THIRD_PARTY_NOTICES.md", "third_party/Basic/OFL.txt", "third_party/SDL3/LICENSE.txt"})
    if (!fs::exists(licences / file) || fs::file_size(licences / file) == 0) testing::failed(__FILE__, __LINE__, file);
  // Whose Zengine and Loom are, and where their source is, for whoever is handed the game.
  std::ifstream in(licences / "THIRD_PARTY_NOTICES.md", std::ios::binary);
  const std::string notices(std::istreambuf_iterator<char>(in), {});
  for (const char* words : {"Copyright (c) 2026 Joshua DeMoss", "https://github.com/Krealsion/Zengine",
                            "https://github.com/Krealsion/Loom", "AGPL-3.0-only"})
    if (notices.find(words) == std::string::npos) testing::failed(__FILE__, __LINE__, words);
}


ZEN_TEST("what the mouse and keyboard do reaches the pane it was done in, in that pane's own pixels") {
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy"); // it shows no window, and a machine may have nowhere to show one
  ZEN_CHECK(SDL_Init(SDL_INIT_VIDEO));
  {
    loom::Switchboard bus;
    Assets assets;
    auto made = std::make_unique<Screen>(Screen::Options{true, 1572, 600}, &assets);
    Screen& screen = *made;
    const loom::WeaveId id = bus.register_weave(std::move(made), loom::emit_default_grant(screen), std::string(role::screen));
    auto wisher = std::make_unique<Wisher>();
    Wisher* raw = wisher.get();
    screen.game.from = bus.register_weave(std::move(wisher), loom::emit_default_grant(*raw), std::string(role::game));
    // A game of 800 by 600 beside a workbench of 372: shown at its own size, 200 in from the left.
    bus.send(id, loom::Message(loom::to_value(msg::WindowWish{"", 800, 600, true, true, false}), screen.game.from));
    bus.drain_until_idle();
    screen.share(372);

    const auto mouse = [](Uint32 type, float x, float y) {
      SDL_Event e{};
      e.type = type;
      if (type == SDL_EVENT_MOUSE_MOTION) e.motion.x = x, e.motion.y = y;
      else e.button.x = x, e.button.y = y, e.button.button = SDL_BUTTON_LEFT;
      SDL_PushEvent(&e);
    };
    const auto key = [](Uint32 type, SDL_Scancode code) {
      SDL_Event e{};
      e.type = type;
      e.key.scancode = code;
      SDL_PushEvent(&e);
    };
    const auto happened = [](Pane& pane) {
      std::string out;
      for (const msg::InputEvent& e : std::exchange(pane.events, {})) out += std::format("{}:{}@{},{} ", e.kind, e.which, e.x, e.y);
      return out;
    };
    using Kind = Event::Kind;
    const auto line = [](Kind kind, int which, int x, int y) { return std::format("{}:{}@{},{} ", int(kind), which, x, y); };

    mouse(SDL_EVENT_MOUSE_MOTION, 300, 50);
    mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 300, 50);
    mouse(SDL_EVENT_MOUSE_MOTION, 1300, 60); // dragged over the workbench, and still the game's
    mouse(SDL_EVENT_MOUSE_BUTTON_UP, 1300, 60);
    key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_A);
    screen.listen();
    ZEN_CHECK_SAME(happened(screen.game), line(Kind::MouseMove, 0, 100, 50) + line(Kind::MouseDown, 0, 100, 50) +
                                              line(Kind::MouseMove, 0, 1100, 60) + line(Kind::MouseUp, 0, 1100, 60) +
                                              line(Kind::KeyDown, int(Key::A), 0, 0));
    ZEN_CHECK_SAME(happened(screen.workbench), "");

    mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 1300, 60);
    mouse(SDL_EVENT_MOUSE_BUTTON_UP, 1300, 60);
    key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_B); // the keys follow the click
    key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_F1); // and this one is nobody's but the player's
    screen.listen();
    ZEN_CHECK_SAME(happened(screen.workbench), line(Kind::MouseDown, 0, 100, 60) + line(Kind::MouseUp, 0, 100, 60) +
                                                   line(Kind::KeyDown, int(Key::B), 0, 0));
    ZEN_CHECK_SAME(happened(screen.game), line(Kind::Unfocused, 0, 0, 0));
    ZEN_CHECK_SAME(screen.own_keys.size(), 1u);
  }
  SDL_Quit();
  SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
}

ZEN_TEST("a game at rest takes an update when a thread wakes it, goes on for a moment, and rests again") {
  Beside b;
  beside = &b;
  run_beside([&](Thread) {
    ZEN_CHECK(at_rest());
    const int before = b.updates;
    wake_with_something();
    ZEN_CHECK(within(300, [&] { return b.taken == 1; }));
    ZEN_CHECK(at_rest());
    ZEN_CHECK(b.updates - before > 10); // the half second in which a list comes to rest
    wake_with_something();
    ZEN_CHECK(within(300, [&] { return b.taken == 2; })); // and not the first time alone
  });
  b.waker.wake(); // the game is gone: nothing, and no harm
}

ZEN_TEST("a game at rest takes one update when the minute is another, and rests on") {
  Beside b;
  beside = &b;
  run_beside([](Thread) {
    ZEN_CHECK(at_rest());
    const int before = beside->updates;
    ZEN_CHECK(within(5000, [&] { return beside->updates > before; })); // the clock was set four seconds before it
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    ZEN_CHECK_SAME(beside->updates.load(), before + 1);
    ZEN_CHECK_SAME(beside->minute.load(), 1);
  }, [](Player::Options& o) { o.clock = read_clock("1970-01-01 00:00:56"); });
}

ZEN_TEST("a game whose window is put away is not updated by a wake, takes it up when shown, and does not spin") {
  Beside b;
  beside = &b;
  run_beside([&](Thread game) {
    ZEN_CHECK(at_rest());
    to_window(game, SDL_EVENT_WINDOW_MINIMIZED);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const int before = b.updates;
    const auto from = spent_by(game);
    wake_with_something();
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    ZEN_CHECK_SAME(b.updates.load(), before);
    ZEN_CHECK(spent_by(game) - from < 200);
    to_window(game, SDL_EVENT_WINDOW_SHOWN);
    ZEN_CHECK(within(300, [&] { return b.taken == 1; }));
  });
}

ZEN_TEST("a picture that is saved again is seen at once in a game that rests") {
  Beside b;
  beside = &b;
  const Folder folder;
  const std::string good = write_png(Bitmap(37, 21)), half = good.substr(0, 40); // as big as the good one, and not whole
  const auto save = [&](const std::string& what) { std::ofstream(folder.path / "one.png", std::ios::binary) << what; };
  save(good);
  run_beside<Shows>(
      [&](Thread) {
        ZEN_CHECK(at_rest());
        // What is drawn cannot be asked for. That what is saved now cannot be drawn is said by who draws it.
        save(half);
        std::this_thread::sleep_for(std::chrono::milliseconds(1200));
        ZEN_CHECK(at_rest());
      },
      [&](Player::Options& o) {
        o.assets = folder.path;
        o.recipe = Recipe{};
        o.recipe->assets = folder.path;
      },
      [](const Player& player) { ZEN_CHECK_SAME(times_said(player, {"one.png could not be read"}), 1); });
}

ZEN_TEST("a folder that is watched says once that a file in it came, was written or went, and rests otherwise") {
  const Folder folder;
  const fs::path assets = folder.path / "assets", deep = assets / "ships" / "one.png";
  const auto soon = [](const std::function<bool()>& what) {
    for (int i = 0; i < 400; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(10)))
      if (what()) return true;
    return false;
  };
  Watch watch(assets); // which is not there yet
  const auto seen = [&] { return watch.changed(); };
  const auto said_once = [&](const char* after) {
    ZEN_CHECK_SAME(std::string(soon(seen) ? "seen" : "missed") + after, std::string("seen") + after);
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    ZEN_CHECK(!seen());
  };
  std::this_thread::sleep_for(std::chrono::milliseconds(700));
  ZEN_CHECK(!seen());
  fs::create_directories(deep.parent_path());
  std::ofstream(deep) << "one";
  said_once(": it came");
  std::ofstream(deep) << "two"; // as long as before
  said_once(": it was written");
  fs::rename(deep, assets / "two.png");
  said_once(": it has another name");
  fs::remove(assets / "two.png");
  said_once(": it went");

  // One that is written to without end does not keep the others from being seen.
  std::ofstream(assets / "three.png") << "three";
  ZEN_CHECK(soon([&] {
    std::ofstream(assets / "log.txt", std::ios::app) << "and on";
    return seen();
  }));
}

ZEN_TEST("sounds are mixed on their sides, take each other's channel, and end") {
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
  ZEN_CHECK(SDL_Init(SDL_INIT_AUDIO));
  {
    Assets assets;
    loom::Switchboard bus;
    auto made = std::make_unique<Sounder>(&assets, false);
    Sounder& sounder = *made;
    const loom::WeaveId id = bus.register_weave(std::move(made), loom::emit_default_grant(sounder), std::string(role::sound));
    const auto play = [&](const msg::PlaySound& m) {
      bus.send(id, loom::Message(loom::to_value(m), id));
      bus.drain_until_idle();
      sounder.pause(true); // so that only this test listens
    };
    const auto loudest = [&](double seconds) {
      const int frames = int(seconds * 48000);
      std::vector<float> out(std::size_t(frames) * 2);
      sounder.mix(out.data(), frames);
      Vector2 most;
      for (int i = 0; i < frames; ++i)
        most = {std::max(most.x, double(std::abs(out[i * 2]))), std::max(most.y, double(std::abs(out[i * 2 + 1])))};
      return most;
    };
    ZEN_CHECK(loudest(0.1) == Vector2(0, 0));
    play({.side = 1, .from = 440, .to = 440, .seconds = 3});
    Vector2 heard = loudest(0.1);
    ZEN_CHECK(heard.x == 0 && heard.y > 0.1);
    ZEN_CHECK(loudest(3) != Vector2(0, 0));
    ZEN_CHECK(loudest(0.1) == Vector2(0, 0)); // it is over

    play({.side = 1, .from = 440, .to = 440, .seconds = 3, .loops = true, .channel = "music"});
    play({.side = -1, .from = 440, .to = 440, .seconds = 3, .loops = true, .channel = "music"});
    heard = loudest(0.1);
    ZEN_CHECK(heard.x > 0.1 && heard.y == 0); // the second in place of the first
    (void)loudest(6);
    ZEN_CHECK(loudest(0.5).x > 0.1); // and round again
  }
  SDL_Quit();
}

ZEN_TEST("a sound whose numbers are not numbers is refused in words") {
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
  ZEN_CHECK(SDL_Init(SDL_INIT_AUDIO));
  {
    Assets assets;
    loom::Switchboard bus;
    auto audience = std::make_unique<detail::Audience>();
    const detail::Audience& said = *audience;
    loom::Grant grant = loom::emit_default_grant(*audience);
    const loom::WeaveId from = bus.register_weave(std::move(audience), std::move(grant), std::string(role::conductor));
    auto made = std::make_unique<Sounder>(&assets, false);
    Sounder& sounder = *made;
    const loom::WeaveId id = bus.register_weave(std::move(made), loom::emit_default_grant(sounder), std::string(role::sound));
    const double nan = std::nan(""), forever = std::numeric_limits<double>::infinity();
    const msg::PlaySound good{.from = 440, .to = 440, .seconds = 0.2};
    std::size_t refused = 0;
    for (double msg::PlaySound::*which : {&msg::PlaySound::seconds, &msg::PlaySound::pitch, &msg::PlaySound::from,
                                          &msg::PlaySound::to, &msg::PlaySound::side, &msg::PlaySound::volume}) {
      for (const double odd : {nan, forever}) {
        msg::PlaySound m = good;
        m.*which = odd;
        bus.send(id, loom::Message(loom::to_value(m), from));
        bus.drain_until_idle();
        sounder.pause(true);
        std::vector<float> out(960);
        sounder.mix(out.data(), 480);
        ZEN_CHECK(std::all_of(out.begin(), out.end(), [](float f) { return f == 0; }));
        ZEN_CHECK_SAME(said.notes.size(), ++refused);
      }
    }
  }
  SDL_Quit();
}

/// A game with a picture that is as big as its file says.
class Bringing : public GameState {
public:
  Bringing() { root.add<Image>("ships/one.png"); }
};

ZEN_TEST("a game that can read no file is given those it brings, and lays itself out by them") {
  const Folder folder;
  fs::create_directories(folder.path / "ships");
  const std::string png = write_png(Bitmap(37, 21));
  std::ofstream(folder.path / "ships" / "one.png", std::ios::binary) << png;
  std::ofstream(folder.path / "words.txt", std::ios::binary) << "ours";
  std::ofstream(folder.path / "loud.wav", std::ios::binary) << "RIFF";
  std::string left_out;
  const msg::Files files = files_of(folder.path, 1000, &left_out);
  std::string names;
  for (const msg::File& f : files.files) names += f.name + ":" + std::to_string(f.bytes.size()) + " ";
  ZEN_CHECK_SAME(names, "ships/one.png:" + std::to_string(std::min<std::size_t>(64, png.size())) + " words.txt:4 "); // the sound is whoever's plays it
  ZEN_CHECK_SAME(left_out, std::string());
  ZEN_CHECK(files_of(folder.path, 3, &left_out).files.empty() && left_out == "ships/one.png, words.txt");

  Rehearsal<Bringing> game;
  const auto wide = [&] {
    for (const Mark& m : game.marks())
      if (m.text == "ships/one.png") return m.box.width;
    return -1.0;
  };
  ZEN_CHECK(wide() <= 0); // it looks in its folder, and has none
  game.hears(files);
  ZEN_CHECK_SAME(wide(), 37.0);
  game.hears(msg::Begin{}); // told again what it does not carry with it: it still has them
  game.step();
  ZEN_CHECK_SAME(wide(), 37.0);
}

ZEN_TEST("a game that goes on elsewhere looks in the folder it is told of, not in the one it was kept with") {
  const Folder folder;
  const auto in = [&](const char* name, int wide) {
    fs::create_directories(folder.path / name / "ships");
    std::ofstream(folder.path / name / "ships" / "one.png", std::ios::binary) << write_png(Bitmap(wide, 21));
    return msg::Begin{.assets = detail::utf8(folder.path / name)};
  };
  const auto wide = [](const Rehearsal<Bringing>& game) {
    for (const Mark& m : game.marks())
      if (m.text == "ships/one.png") return m.box.width;
    return -1.0;
  };
  Rehearsal<Bringing> before, after;
  before.hears(in("before", 37));
  ZEN_CHECK_SAME(wide(before), 37.0);
  // As a host does that loads a game again: it is told how things are, and then given what it kept.
  after.hears(in("after", 60));
  const auto held = before.bus().snapshot_bytes(before.bus().role_holder(role::game));
  ZEN_CHECK(after.bus().swap_state(after.bus().role_holder(role::game), held).revived);
  after.step();
  ZEN_CHECK_SAME(wide(after), 60.0);
}

ZEN_TEST("a key let go while the game is paused is up when it goes on") {
  class Walks : public GameState {
  public:
    int steps = 0;
    ZEN_KEEP(steps);
    Walks() { root.add<Text>("Walking"); }
    void update(double) override { steps += input.held(Key::W); }
  };
  const Folder folder;
  Player::Options o = built_in<Walks>(folder);
  o.width = 1400, o.height = 600;
  o.workbench = true;
  const Player::Event up{0.7, {std::int64_t(Event::Kind::KeyUp), std::int64_t(Key::W), 0, 0, ""}, {}};
  // A click on the game's words, so that the keys go to it again and not to the workbench.
  o.script = {key(0.2, Key::W), {0.4, {}, "Pause"}, {0.6, {}, "Walking"}, up, {0.9, {}, "Play"}};
  o.after = 2;
  Player player(std::move(o));
  player.run();
  const int steps = int(player.now().at("states/0/kept/steps")->as_whole().value_or(-1));
  ZEN_CHECK(steps > 5 && steps < 20); // the fifth of a second before the pause
}

ZEN_TEST("a number dragged in the workbench is the one it was, also when the list above it grows") {
  struct Told : loom::WeaveBase<Told, msg::Held, loom::Accept<msg::Change, msg::Picture, msg::WindowWish, msg::Note>,
                                loom::Emit<msg::Begin, msg::Step, msg::Watched>> {
    std::vector<std::string> changed;
    std::vector<Mark> marks;
    void on(const msg::Change& m, loom::Mail&) { changed.push_back(m.path); }
    void on(const msg::Picture& m, loom::Mail&) { marks = read_ink(as_text(m.ink)); }
    void on(const msg::WindowWish&, loom::Mail&) {}
    void on(const msg::Note&, loom::Mail&) {}
  };
  loom::Switchboard bus;
  auto made = std::make_unique<Told>();
  Told& told = *made;
  const loom::WeaveId me = bus.register_weave(std::move(made), loom::emit_default_grant(told),
                                              std::vector<std::string>{role::game, role::screen, role::conductor});
  const loom::WeaveId bench = mount_stage<WorkbenchStage>(bus, role::workbench);
  const auto tell = [&](const auto& m) {
    bus.send(bench, loom::Message(loom::to_value(m), me));
    bus.drain_until_idle();
  };
  // A state with a list of so many foes, and a number after it.
  const auto frame = [&](int foes, std::vector<msg::InputEvent> events = {}) {
    Kept kept(Kept::Map{}), all(Kept::Map{});
    kept["foes"] = Kept::List(std::size_t(foes), Kept(7));
    kept["speed"] = 100, kept["last"] = 5;
    Kept state(Kept::Map{{"is", "Game"}, {"kept", kept}});
    all["states"] = Kept::List{state};
    msg::Watched w;
    w.kept = as_bytes(all.to_bytes());
    tell(w);
    tell(msg::Step{.dt = 1.0 / 60, .width = 372, .height = 600, .events = std::move(events)});
  };
  const auto where = [&](const std::string& words) {
    for (const Mark& m : told.marks)
      if (m.kind == Mark::Kind::Text && m.text == words) return m.box.center();
    return Vector2{};
  };
  using Kind = Event::Kind;
  const auto mouse = [](Kind kind, Vector2 at) { return msg::InputEvent{std::int64_t(kind), 0, at.x, at.y, ""}; };
  const auto click = [&](const std::string& words) {
    const Vector2 at = where(words);
    frame(2, {mouse(Kind::MouseMove, at), mouse(Kind::MouseDown, at)});
    frame(2, {mouse(Kind::MouseUp, at)});
  };
  tell(msg::Begin{});
  frame(2), frame(2);
  click("foes"); // open, so that each foe has a row
  frame(2);
  const Vector2 at = where("100");
  frame(2, {mouse(Kind::MouseMove, at), mouse(Kind::MouseDown, at)});
  frame(2, {mouse(Kind::MouseMove, at + Vector2{20, 0})});
  frame(3, {mouse(Kind::MouseMove, at + Vector2{30, 0})}); // there is another foe: "speed" is a row further down
  frame(3, {mouse(Kind::MouseMove, at + Vector2{40, 0})});
  frame(3, {mouse(Kind::MouseUp, at + Vector2{40, 0})});
  ZEN_CHECK(told.changed.size() >= 3);
  for (const std::string& path : told.changed) ZEN_CHECK_SAME(path, std::string("states/0/kept/speed"));
}

ZEN_TEST("a step back goes past a picture that took two updates") {
  static int made;
  made = 0;
  struct Slows : GameState {
    int count = 0;
    ZEN_KEEP(count);
    Slows() {
      if (++made <= 15) return; // made once, and again for each step back: that was the last of them
      SDL_Event e{};
      e.type = SDL_EVENT_QUIT;
      SDL_PushEvent(&e);
    }
    void update(double dt) override {
      ++count;
      if (count == 10) std::this_thread::sleep_for(std::chrono::milliseconds(int(2500 * dt))); // two updates and a half
      if (count != 20) return;
      for (int i = 0; i < 15; ++i) { // each of these is a step back
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = SDL_SCANCODE_F3;
        SDL_PushEvent(&e);
      }
    }
  };
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy"); // a window that is there, and that nobody sees
  const Folder folder;
  int count = 0;
  {
    Player::Options o = built_in<Slows>(folder);
    o.recipe = Recipe{};
    o.headless = false;
    o.silent = o.workbench = true;
    o.after = 60; // it ends itself long before, however slow the machine
    Player player(std::move(o));
    player.run();
    count = int(player.now().at("states/0/kept/count")->as_whole().value_or(0));
  }
  SDL_Quit();
  SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
  ZEN_CHECK_NEAR(double(count), 5, 4); // fifteen back from the twentieth, or a few more
}

ZEN_TEST("a run in which somebody went back in time ends the same when it is done again") {
  struct Counts : GameState {
    int count = 0, jumps = 0;
    ZEN_KEEP(count, jumps);
    Counts() { root.add<Text>("Counting"); }
    void update(double) override { ++count, jumps += input.pressed(Key::J); }
  };
  const Folder folder;
  const fs::path file = folder.path / "back.run";
  const auto options = [&] {
    Player::Options o = built_in<Counts>(folder);
    o.width = 1400, o.height = 600;
    o.after = 2;
    return o;
  };
  const auto ended = [](Player& player) {
    player.run();
    const Kept now = player.now();
    return std::pair{now.at("states/0/kept/count")->as_whole().value_or(0), now.at("states/0/kept/jumps")->as_whole().value_or(0)};
  };
  Player::Options first = options();
  first.recipe = Recipe{};
  first.workbench = true;
  first.record = file;
  first.script = {key(0.2, Key::J), {0.4, {}, "Counting"}, key(0.45, Key::J), {0.6, {}, "Back"}, {0.65, {}, "Back"},
                  {0.7, {}, "Back"}, {0.8, {}, "Play"}, {1, {}, "Counting"}, key(1.1, Key::J)};
  Player played(std::move(first));
  const auto [count, jumps] = ended(played);
  Player::Options again = options();
  again.replay = file;
  Player replayed(std::move(again));
  const auto [count_again, jumps_again] = ended(replayed);
  ZEN_CHECK(count > 60 && jumps == 3);
  ZEN_CHECK_SAME(count_again, count);
  ZEN_CHECK_SAME(jumps_again, jumps);
}
