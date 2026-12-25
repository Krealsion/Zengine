// What a game that nobody has to trust, as one in Loom's box, gets of those who work for it: the window, the
// sound, the shelf and the files. It says what it wants done, and they are not in any box.

#include <handed.hpp>
#include <screen.hpp>
#include <shelf.hpp>
#include <sounder.hpp>
#include <zengine/bitmap.hpp>
#include <zengine/rehearsal.hpp>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <random>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI // which has a Rectangle of its own
#include <windows.h>
#else
#include <time.h>
#endif

using namespace zen;
namespace fs = std::filesystem;

namespace {

struct Folder {
  fs::path path = fs::canonical(fs::temp_directory_path()) / std::format("zengine-stranger-{:08x}{:08x}", std::random_device{}(), std::random_device{}());
  Folder() { fs::create_directories(path / "assets" / "deep"); }
  ~Folder() {
    std::error_code ignored;
    fs::remove_all(path, ignored);
  }
  void write(const fs::path& name, const std::string& bytes) const { std::ofstream(path / name, std::ios::binary) << bytes; }
};

std::string picture(int width, int height) {
  Bitmap b(width, height);
  std::fill(b.pixels.begin(), b.pixels.end(), std::uint8_t(255));
  return write_png(b);
}

struct Asks : loom::WeaveBase<Asks, msg::Held, loom::Accept<msg::Note>,
                              loom::Emit<msg::WindowWish, msg::Picture, msg::Copy, msg::Save, msg::Remember, msg::PlaySound>> {
  std::vector<std::string> told;
  void on(const msg::Note& m, loom::Mail&) { told.push_back(m.words); }
};

/// A window that no screen shows, drawn by the processor, with a clipboard of its own.
struct Shown {
  loom::Switchboard bus;
  Assets assets;
  Screen* screen = nullptr;
  Asks* game = nullptr;
  loom::WeaveId at;

  explicit Shown(const fs::path& folder = {}) : assets(folder) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    ZEN_CHECK(SDL_Init(SDL_INIT_VIDEO));
    assets.stay_inside(true);
    auto made = std::make_unique<Screen>(Screen::Options{true}, &assets);
    screen = made.get();
    at = bus.register_weave(std::move(made), loom::emit_default_grant(*screen), std::string(role::screen));
    auto asks = std::make_unique<Asks>();
    game = asks.get();
    screen->game.from = bus.register_weave(std::move(asks), loom::emit_default_grant(*game), std::string(role::conductor));
    screen->strict(true);
    say(msg::WindowWish{"a stranger's", 400, 300, false, true, false});
  }
  ~Shown() {
    screen = nullptr;
    // The window goes before SDL does.
    bus.unregister_weave(at);
    SDL_Quit();
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
  }
  void say(const auto& m) {
    bus.send(at, loom::Message(loom::to_value(m), screen->game.from));
    bus.drain_until_idle();
  }
  void draw(Graphics& g) {
    msg::Picture p;
    p.ink = as_bytes(g.take_ink());
    say(p);
  }
  Bitmap shown() {
    Bitmap b;
    screen->show({}, &b);
    return b;
  }
};

std::string color_at(const Bitmap& b, int x, int y) {
  const std::uint8_t* p = &b.pixels[(std::size_t(y) * std::size_t(b.width) + std::size_t(x)) * 4];
  return std::format("{} {} {}", p[0], p[1], p[2]);
}

std::string on_clipboard() {
  char* const words = SDL_GetClipboardText();
  const std::string out = words;
  SDL_free(words);
  return out;
}

/// How long this thread has been at work, in ms. On a busy machine more time than that goes by, which is nobody's fault here.
double worked() {
#if defined(_WIN32)
  FILETIME made, ended, kernel, user;
  ZEN_CHECK(GetThreadTimes(GetCurrentThread(), &made, &ended, &kernel, &user));
  const auto ticks = [](const FILETIME& t) { return double(std::uint64_t(t.dwHighDateTime) << 32 | t.dwLowDateTime); };
  return (ticks(kernel) + ticks(user)) / 10'000;
#else
  timespec t{};
  ZEN_CHECK(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) == 0);
  return double(t.tv_sec) * 1000 + double(t.tv_nsec) / 1'000'000;
#endif
}

/// Numbers that a game should not say, among some that it may.
double wild(Random& r) {
  constexpr double inf = std::numeric_limits<double>::infinity();
  static constexpr double some[] = {0, -0.0, 1, -1, 0.5, 1e-30, -1e-9, 3.75, 47.9, 99, 240, 255, 256, 2048, 2049, 4096, 65536, 1e6, -1e6, 1.1e6, 1e9, -1e9, 2147483648.0, -2147483649.0, 1e19, 1e30, -1e30, inf, -inf, std::numeric_limits<double>::quiet_NaN()};
  const int which = r.whole(0, int(std::size(some)) + 40);
  return which < int(std::size(some)) ? some[which] : r.between(-50, 450);
}

} // namespace

ZEN_TEST("a name leads to a file in the game's own folder, and nowhere else") {
  const Folder folder;
  folder.write("assets/ship.png", picture(3, 2));
  folder.write("assets/deep/ship.png", picture(3, 2));
  folder.write("mine.png", picture(3, 2));
  const std::string all = detail::utf8(folder.path);
  Assets any(folder.path / "assets"), own(folder.path / "assets");
  own.stay_inside(true);
  ZEN_CHECK(own.read("ship.png") && own.read("deep/ship.png") && own.read("./ship.png"));
  ZEN_CHECK(any.read("../mine.png").has_value()); // a game of the person's own may
  const auto from = std::chrono::steady_clock::now();
  for (const std::string& name : {std::string("../mine.png"), std::string("deep/../../mine.png"), std::string("..\\mine.png"), all + "/mine.png", all + "/assets/ship.png",
                                  std::string("//192.0.2.1/share/x.png"), std::string("\\\\192.0.2.1\\share\\x.png"), std::string("\\\\?\\UNC\\192.0.2.1\\share\\x.png"), std::string("C:ship.png"),
                                  std::string("ship.png:hidden"), std::string("\\Windows\\win.ini"), std::string("/etc/passwd"), std::string("deep"), std::string("."), std::string("NUL"), std::string("")})
    if (own.read(name)) testing::failed(__FILE__, __LINE__, "it read " + name);
  ZEN_CHECK(!own.read("\xff\xfe\x80.png") && !any.read("\xff\xfe\x80.png")); // no text, and so the name of nothing
  // 192.0.2.1 is nobody's: a machine that is asked for it waits for seconds.
  ZEN_CHECK(std::chrono::steady_clock::now() - from < std::chrono::seconds(1));
  for (int i = 0; i < 1000; ++i) (void)own.font(std::format("{}.ttf", i));
  ZEN_CHECK(own.font("one more.ttf") == Font::basic());
}

ZEN_TEST("a folder that leads out of the game's is not gone into, and what is behind it is not handed over") {
  const Folder folder;
  fs::create_directories(folder.path / "private");
  folder.write("private/letter.txt", "for nobody");
  folder.write("assets/mine.txt", "for the game");
  const std::string there = (folder.path / "assets" / "out").string(), to = (folder.path / "private").string();
#if defined(_WIN32)
  ZEN_CHECK_SAME(std::system(("cmd /c mklink /J \"" + there + "\" \"" + to + "\" >nul").c_str()), 0);
#else
  fs::create_directory_symlink(to, there);
  fs::create_symlink(fs::path(to) / "letter.txt", folder.path / "assets" / "letter.txt"); // and a file that is one
#endif
  ZEN_CHECK(fs::exists(folder.path / "assets" / "out" / "letter.txt")); // it does lead there
  Assets own(folder.path / "assets");
  own.stay_inside(true);
  ZEN_CHECK(!own.read("out/letter.txt") && !own.read("letter.txt"));
  const msg::Files files = files_of(folder.path / "assets", 1 << 20, nullptr);
  ZEN_CHECK_SAME(files.files.size(), 1u);
  ZEN_CHECK_SAME(files.files[0].name, "mine.txt");
  fs::remove(there);
}

ZEN_TEST("held to a folder, a stranger is given what is in that one and nothing of what takes its place") {
  const Folder folder;
  const fs::path assets = folder.path / "assets", aside = folder.path / "aside", mine = folder.path / "private";
  fs::create_directories(mine / "deep");
  for (const char* name : {"ship.png", "deep/ship.png"}) folder.write(fs::path("assets") / name, picture(3, 2)), folder.write(fs::path("private") / name, picture(5, 4));
  const auto leads = [&](const fs::path& from, const fs::path& to) {
#if defined(_WIN32)
    ZEN_CHECK_SAME(std::system(("cmd /c mklink /J \"" + from.string() + "\" \"" + to.string() + "\" >nul").c_str()), 0);
#else
    fs::create_directory_symlink(to, from);
#endif
  };
  Assets own(assets);
  const auto wide = [&](const char* name) {
    own.forget(); // as when its files changed
    return own.image_size(name).x;
  };
  own.hold_to(assets);
  ZEN_CHECK(wide("ship.png") == 3 && wide("deep/ship.png") == 3);
#if defined(_WIN32)
  ZEN_CHECK_SAME(wide("SHIP.png"), 3); // one file, however its name is said
#endif
  ZEN_CHECK_SAME(files_of(assets, 1 << 20, nullptr).files.size(), 2u);
  ZEN_CHECK_SAME(detail::bytes_in(assets, "ship.png", 8).value_or("").size(), 8u);

  fs::rename(assets, aside), leads(assets, mine);
  ZEN_CHECK(fs::exists(assets / "ship.png")); // it does lead there
  ZEN_CHECK(wide("ship.png") == 0 && wide("deep/ship.png") == 0);
  ZEN_CHECK(files_of(assets, 1 << 20, nullptr).files.empty());
  fs::remove(assets), fs::rename(aside, assets);
  ZEN_CHECK_SAME(wide("ship.png"), 3);

  fs::rename(assets / "deep", aside), leads(assets / "deep", mine);
  ZEN_CHECK(wide("ship.png") == 3 && wide("deep/ship.png") == 0);
  ZEN_CHECK_SAME(files_of(assets, 1 << 20, nullptr).files.size(), 1u);
  fs::remove(assets / "deep"), fs::rename(aside, assets / "deep");

  own.hold_to({}); // to none
  ZEN_CHECK_SAME(wide("ship.png"), 0);
  own.hold_to(mine); // and to another, which is not where it looks by itself
  ZEN_CHECK_SAME(wide("ship.png"), 5);

  // Turned round again and again while it is read, it is one or nothing, and never the other.
  own.hold_to(assets);
  std::atomic<bool> over = false;
  std::atomic<int> turned = 0;
  std::thread turns([&] {
    while (!over) {
      std::error_code busy;
      fs::rename(assets, aside, busy);
      if (busy) continue;
      fs::create_directory_symlink(mine, assets, busy); // a link of this kind may not be this account's to make
      if (busy) leads(assets, mine);
      ++turned;
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
      while (fs::remove(assets, busy), busy) {}
      while (fs::rename(aside, assets, busy), busy) {}
    }
  });
  int ours = 0, theirs = 0;
  // For two seconds, and on a busy machine until it was turned often enough to say something.
  const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  const auto more = [&] {
    const auto now = std::chrono::steady_clock::now();
    return now < end || ((ours == 0 || turned <= 5) && now < end + std::chrono::minutes(2));
  };
  while (more()) {
    const double seen = wide("ship.png");
    ours += seen == 3, theirs += seen == 5;
    for (const msg::File& f : files_of(assets, 1 << 20, nullptr).files) {
      const auto size = png_size(std::string(as_text(f.bytes)));
      if (size) ours += size->first == 3, theirs += size->first == 5;
    }
    std::this_thread::sleep_for(std::chrono::microseconds(100)); // no folder with an open file in it can be moved
  }
  over = true, turns.join();
  ZEN_CHECK(ours > 0 && turned > 5);
  ZEN_CHECK_SAME(theirs, 0);
}

ZEN_TEST("a stranger's window is no larger than a window, and its picture no more than a picture") {
  Shown w;
  w.say(msg::WindowWish{std::string(5000, 'x'), 1'000'000'000'000, -5, false, true, false});
  Graphics g({400, 300}, nullptr);
  const auto refused = [&](const char* why) {
    w.draw(g);
    const std::string said = w.screen->refused();
    if (said.find(why) == std::string::npos) testing::failed(__FILE__, __LINE__, std::string(why) + ", and it said: " + said);
    ZEN_CHECK(w.screen->game.marks.empty());
  };
  g.fill_rectangle({0, 0, 50, 50}, colors::red);
  w.draw(g);
  ZEN_CHECK_SAME(w.screen->refused(), "");
  ZEN_CHECK_SAME(color_at(w.shown(), 10, 10), "229 72 77");
  std::vector<Vector2> round;
  for (int i = 0; i < 4000; ++i) round.push_back(Vector2::from_angle(i * 0.0015) * 100);
  g.fill_shape(round, colors::red), refused("corners");
  for (int i = 0; i < 50'001; ++i) g.fill_rectangle({0, 0, 5, 5}, colors::red);
  refused("marks");
  g.draw_text(std::string(300'000, 'x'), {0, 0}, 10, colors::red), refused("letters");
  g.fill_rectangle({0, 0, 50, 50}, colors::red); // and it goes on from there
  w.draw(g);
  ZEN_CHECK_SAME(color_at(w.shown(), 10, 10), "229 72 77");
}

ZEN_TEST("what a stranger wants drawn takes no longer than a frame may, and is gone on with") {
  const Folder folder;
  folder.write("assets/ship.png", picture(40, 30));
  Shown w(folder.path / "assets");
  Graphics g({400, 300}, nullptr);
  for (int i = 0; i < 30; ++i) // each of them 4096 by 4096, and another than the last
    g.fill_pattern({0, 0, 5000, 5000}, {"dots", colors::white, 10 + i * 0.1, 3});
  w.draw(g);
  const double from = worked();
  w.screen->show({});
  const double ms = worked() - from;
  ZEN_CHECK(w.screen->painter().late());
  if (ms > 6000) testing::failed(__FILE__, __LINE__, std::format("it took {:.0f} ms", ms)); // one or two of the thirty, however slow the build
  ZEN_CHECK(w.screen->changed()); // cut short: it is to be drawn again
  for (int i = 0; i < 6; ++i) w.screen->show({});
  ZEN_CHECK(w.screen->painter().held() > 0 && w.screen->painter().held() <= 64 << 20); // of the thirty, those there is room for
  for (int i = 0; i < 2000; ++i) g.fill_rectangle({0, 0, 400, 300}, colors::red); // little to work out, and much to paint
  w.draw(g);
  int tries = 0;
  while (w.screen->changed() && tries < 100) w.screen->show({}), ++tries;
  ZEN_CHECK(tries > 20 && tries < 40); // and not for ever
  for (int i = 0; i < 2000; ++i) g.fill_rectangle({0, 0, 400, 300}, colors::red); // little to work out, and much to paint
  w.draw(g);
  (void)w.shown();
  ZEN_CHECK(w.screen->painter().late());
  // Far larger than the window: what is not seen of it is not made room for, nor worked out.
  g.draw_text(std::string(2000, 'W'), {-100, -5000}, 1e6, colors::red);
  for (int i = 0; i < 4; ++i) g.draw_image("ship.png", {-10000.0 - i, -10000, 20000, 20000});
  w.draw(g);
  const double then = worked();
  (void)w.shown();
  ZEN_CHECK(worked() - then < 1500);
  std::string sines = "r = x";
  for (int i = 0; i < 600; ++i) sines += " + sin(x)";
  g.fill_shader({0, 0, 400, 300}, sines);
  w.draw(g);
  (void)w.shown();
  ZEN_CHECK(!w.screen->painter().complaints().empty());
}

ZEN_TEST("what the program draws over a stranger's picture is there, however much the stranger wants drawn") {
  Shown w;
  Graphics own({400, 300}, nullptr), g({400, 300}, nullptr);
  own.fill_rectangle({0, 0, 60, 20}, colors::green), own.draw_text("BOXED", {70, 2}, 12, colors::white);
  const std::vector<Mark> over = read_ink(own.take_ink());
  for (int i = 0; i < 2000; ++i) g.fill_rectangle({0, 0, 400, 300}, colors::red);
  w.draw(g);
  Bitmap shown;
  w.screen->show(over, &shown);
  ZEN_CHECK(w.screen->painter().late()); // and that it was cut short is still known
  const Color green = colors::green;
  ZEN_CHECK_SAME(color_at(shown, 20, 10), std::format("{} {} {}", green.red, green.green, green.blue));
  int letters = 0;
  for (int x = 70; x < 110; ++x)
    for (int y = 2; y < 16; ++y) letters += color_at(shown, x, y) == "255 255 255";
  ZEN_CHECK(letters > 5);
}

ZEN_TEST("words of a stranger's reach the clipboard only after a key or a click in its window") {
  Shown w;
  SDL_SetClipboardText("the person's own");
  w.say(msg::Copy{"something else"});
  ZEN_CHECK_SAME(on_clipboard(), "the person's own");
  ZEN_CHECK(w.screen->refused().find("clipboard") != std::string::npos);
  w.screen->pretend(w.screen->game, {std::int64_t(Event::Kind::KeyDown), std::int64_t(Key::C), 0, 0, ""}); // no person did that
  w.say(msg::Copy{"something else"});
  ZEN_CHECK_SAME(on_clipboard(), "the person's own");
  SDL_Event e{};
  e.type = SDL_EVENT_KEY_DOWN, e.key.scancode = SDL_SCANCODE_C;
  SDL_PushEvent(&e);
  w.screen->listen();
  w.say(msg::Copy{"something else"});
  ZEN_CHECK_SAME(on_clipboard(), "something else");
}

ZEN_TEST("a stranger's saves do not fill the disk") {
  const Folder folder;
  loom::Switchboard bus;
  auto made = std::make_unique<Shelf>(folder.path / "saves");
  Shelf& shelf = *made;
  shelf.hold_to(1 << 20);
  const loom::WeaveId at = bus.register_weave(std::move(made), loom::emit_default_grant(shelf), std::string(role::shelf));
  auto asks = std::make_unique<Asks>();
  Asks& game = *asks;
  const loom::WeaveId from = bus.register_weave(std::move(asks), loom::emit_default_grant(game), std::string(role::conductor));
  Kept kept{Kept::Map{}};
  kept["much"] = std::string(300'000, 'x');
  int refused = 0;
  for (int again = 0; again < 3; ++again) // the same ones take no more room the second time
    for (int i = 0; i < 6; ++i) {
      bus.send(at, loom::Message(loom::to_value(msg::Save{std::format("{}", i), as_bytes(kept.to_bytes())}), from));
      bus.drain_until_idle();
      refused += shelf.refused().find("may keep 1 MB") != std::string::npos;
    }
  ZEN_CHECK_SAME(shelf.all().size(), 3u);
  ZEN_CHECK_SAME(refused, 9);
}

// Seeds that found nothing prove little, and one that finds something is worth having: ZENGINE_HOSTILE=<seconds>
// goes on for longer, from another seed each time.
ZEN_TEST("nothing a stranger draws, and no file it brings, takes the window down") {
  const char* asked = SDL_getenv("ZENGINE_HOSTILE");
  const double seconds = asked ? std::atof(asked) : 2;
  const std::uint64_t seed = asked ? std::random_device{}() : 7;
  std::printf("  seed %llu, for %.0f s\n", static_cast<unsigned long long>(seed), seconds);
  Random r(seed);
  const Folder folder;
  const std::string good = picture(40, 30), font = [] {
    std::ifstream in(fs::path(ZENGINE_SOURCE) / "third_party" / "Basic" / "Basic-Regular.ttf", std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
  }();
  ZEN_CHECK(font.size() > 1000);
  std::string wav("RIFF\x64\x01\0\0WAVEfmt \x10\0\0\0\x01\0\x02\0\x44\xac\0\0\x10\xb1\x02\0\x04\0\x10\0data\x40\x01\0\0", 44);
  wav += std::string(320, 'a');
  const auto spoiled = [&](std::string bytes, int most) {
    for (int n = r.whole(0, most); n > 0; --n) {
      const int at = r.whole(0, int(bytes.size()) - 1);
      switch (r.whole(0, 5)) {
      case 0: bytes[std::size_t(at)] = '\xff'; break;
      case 1: bytes[std::size_t(at)] = 0; break;
      case 2: bytes.resize(std::size_t(std::max(1, at))); break;
      default: bytes[std::size_t(r.whole(0, std::min(at, 1200)))] = char(r.whole(0, 255)); // where the tables are
      }
    }
    return bytes;
  };
  Shown w(folder.path / "assets");
  Sounder sounder(&w.assets, true);
  const std::string words[] = {"plain", "\xff\xfe\x80", "", "\xF0\x9F\x98\x80\xEF\xB8\x8F", std::string(300, 'W'), "r = x; g = noise(px, t); b = tan(1 / y)", "r = " + std::string(5000, '('),
                               "bad.png", "bad.ttf", "../bad.png", "machine:monospace", "stripes", "dots", "waves"};
  const auto word = [&]() -> const std::string& { return words[r.whole(0, int(std::size(words)) - 1)]; };
  const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
  int pictures = 0;
  for (; std::chrono::steady_clock::now() < until || pictures <= 10; ++pictures) {
    if (pictures % 20 == 0) {
      folder.write("assets/bad.png", spoiled(good, 6));
      folder.write("assets/bad.ttf", spoiled(font, 12));
      folder.write("assets/bad.wav", spoiled(wav, 6));
      w.assets.forget(), w.screen->painter().forget_pictures(), sounder.forget_files();
      std::string why;
      if (const auto bytes = w.assets.read("bad.wav")) {
        SDL_AudioSpec spec;
        Uint8* raw = nullptr;
        Uint32 size = 0;
        if (SDL_LoadWAV_IO(SDL_IOFromConstMem(bytes->data(), bytes->size()), true, &spec, &raw, &size)) SDL_free(raw);
      }
    }
    Graphics g({400, 300}, nullptr);
    const auto number = [&] { return wild(r); };
    const auto box = [&] { return Rectangle{number(), number(), number(), number()}; };
    const auto ink = [&] { return Color(r.whole(0, 255), r.whole(0, 255), r.whole(0, 255), r.whole(0, 255)); };
    for (int i = r.whole(1, 12); i > 0; --i) {
      const auto turned = g.turned(number()), scaled = g.scaled(number()), cut = g.clipped(r.whole(0, 3) ? Rectangle{0, 0, 400, 300} : box()), in = g.font(word());
      switch (r.whole(0, 10)) {
      case 0: g.fill_rectangle(box(), ink(), ink(), number()); break;
      case 1: g.fill_oval(box(), ink()); break;
      case 2: g.fill_circle({number(), number()}, number(), ink(), ink()); break;
      case 3: g.fill_shadow(box(), ink(), number(), number()); break;
      case 4: g.draw_rectangle(box(), ink(), number(), number()); break;
      case 5: g.draw_line({number(), number()}, {number(), number()}, ink(), number()); break;
      case 6: g.draw_text(word(), {number(), number()}, number(), ink()); break;
      case 7: g.draw_image(word(), box(), box(), ink()); break;
      case 8: g.fill_pattern(box(), {word(), ink(), number(), number()}, number()); break;
      case 9: g.fill_shader(box(), word(), number()); break;
      default: {
        std::vector<Vector2> corners;
        for (int k = r.whole(0, 40); k > 0; --k) corners.push_back({number(), number()});
        g.fill_shape(corners, ink());
      }
      }
    }
    msg::Picture p;
    std::string bytes = g.take_ink();
    if (!bytes.empty() && r.whole(0, 2) == 0)
      for (int k = r.whole(1, 6); k > 0; --k) bytes[std::size_t(r.whole(0, int(bytes.size()) - 1))] = char(r.whole(0, 255));
    p.ink = as_bytes(bytes), p.cursor = r.whole(-3, 12);
    w.say(p);
    w.screen->show({});
  }
  std::printf("  %d pictures\n", pictures);
  ZEN_CHECK(pictures > 10);
}
