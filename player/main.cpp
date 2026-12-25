#include "main.hpp"
#include "player.hpp"

#include <charconv>
#include <cstdio>
#include <format>
#include <sstream>

namespace zen {

namespace {

constexpr const char* help = R"(
  --workbench             begin with the workbench open (F1)
  --saves <folder>        keep saves there
  --seed <number>         the same luck every time
  --clock <time>          the clock on the wall says this as it begins: "2026-12-31 23:58",
                            or with its second and its zone, "2026-12-31 23:58:30+01:00"
  --size <w>x<h>          the window's size
  --silent                no sound
  --record <file>         write down everything the player does
  --replay <file>         do it all again
  --headless              no window and no waiting
  --picture <file.png>    without a window, play up to --after and write what is on the screen
  --after <seconds>       end then; with --picture, 1 unless told otherwise
  --window                with --picture, in a window after all, and no faster than life
  --do <seconds>:<what>   something the player does then. <what> is one of
                            press:Space  hold:Left  release:Left  type:words
                            click:words on the screen  click:x,y  move:x,y  wheel:1
)";

struct Unclear : std::runtime_error {
  using std::runtime_error::runtime_error;
};

double number(const std::string& s) {
  double v = 0;
  const auto r = std::from_chars(s.data(), s.data() + s.size(), v);
  if (r.ec != std::errc{} || r.ptr != s.data() + s.size()) throw Unclear("\"" + s + "\" is not a number.");
  return v;
}

/// "0.5:press:Space" as what the player does.
void add_doing(std::vector<Player::Event>& script, const std::string& words) {
  const std::size_t a = words.find(':'), b = words.find(':', a + 1);
  if (a == std::string::npos || b == std::string::npos)
    throw Unclear("--do wants <seconds>:<what>:<with what>, not \"" + words + "\".");
  const double at = number(words.substr(0, a));
  const std::string what = words.substr(a + 1, b - a - 1), with = words.substr(b + 1);
  using Kind = Event::Kind;
  const auto add = [&](Kind kind, std::int64_t which, Vector2 where, std::string text, double later = 0) {
    script.push_back({at + later, {std::int64_t(kind), which, where.x, where.y, std::move(text)}, {}});
  };
  const auto key = [&] {
    const Key k = key_named(with);
    if (k == Key::None) throw Unclear("There is no key called \"" + with + "\".");
    return std::int64_t(k);
  };
  const auto point = [&]() -> std::optional<Vector2> {
    const std::size_t comma = with.find(',');
    if (comma == std::string::npos || with.find_first_not_of("0123456789.,-") != std::string::npos) return std::nullopt;
    return Vector2{number(with.substr(0, comma)), number(with.substr(comma + 1))};
  };
  if (what == "press") add(Kind::KeyDown, key(), {}, ""), add(Kind::KeyUp, key(), {}, "", 0.05);
  else if (what == "hold") add(Kind::KeyDown, key(), {}, "");
  else if (what == "release") add(Kind::KeyUp, key(), {}, "");
  else if (what == "type") add(Kind::Typed, 0, {}, with);
  else if (what == "wheel") add(Kind::Wheel, 0, {0, number(with)}, "");
  else if (what == "move" && point()) add(Kind::MouseMove, 0, *point(), "");
  else if (what == "click" && point()) {
    add(Kind::MouseMove, 0, *point(), "");
    add(Kind::MouseDown, 0, *point(), "");
    add(Kind::MouseUp, 0, *point(), "", 0.05);
  } else if (what == "click") script.push_back({at, {}, with});
  else throw Unclear("\"" + what + "\" is not something --do knows.");
}

} // namespace

int player_main(int argc, char** argv, const Built& built) {
  Player::Options o;
  o.name = built.name;
  o.built_in = built.game;
  bool headless = false;
  try {
    std::string size;
    const char* where = SDL_GetBasePath();
    const std::u8string here(where ? reinterpret_cast<const char8_t*>(where) : u8"");
#if defined(_WIN32)
    o.program = std::filesystem::path(here) / (std::string(built.name) + ".exe");
#else
    o.program = std::filesystem::path(here) / built.name;
#endif
    const std::filesystem::path folder = o.program.parent_path();
    o.assets = folder / "assets";
    if (!built.game) {
      o.recipe = Recipe::beside(o.program);
      if (!o.recipe)
        throw Unclear(std::format("{}.zengine should be beside the program, and is not. Build it again with cmake.", built.name));
      if (!o.recipe->assets.empty()) o.assets = o.recipe->assets;
      for (const std::string& each : o.recipe->weaves) {
        const std::size_t at = each.rfind('|');
        o.weaves.emplace_back(detail::path_of(each.substr(0, at)), each.substr(at + 1));
      }
    }
    for (std::stringstream all(built.weaves); std::getline(all, size, ';');) {
      const std::size_t at = size.rfind('|');
      o.weaves.emplace_back(folder / size.substr(0, at), size.substr(at + 1));
    }
    size.clear();
    bool saves_given = false, window = false;
    for (int i = 1; i < argc; ++i) {
      const std::string a = argv[i];
      const auto next = [&]() -> std::string {
        if (i + 1 >= argc) throw Unclear(a + " wants something after it.");
        return argv[++i];
      };
      if (a == "--workbench") o.workbench = true;
      else if (a == "--headless") o.headless = true;
      else if (a == "--window") window = true;
      else if (a == "--silent") o.silent = true;
      else if (a == "--saves") o.saves = next(), saves_given = true;
      else if (a == "--seed") o.seed = std::int64_t(number(next()));
      else if (a == "--clock") {
        const std::string time = next();
        if (!(o.clock = read_clock(time))) throw Unclear("\"" + time + "\" is no time. --clock wants something like \"2026-12-31 23:58\".");
      }
      else if (a == "--record") o.record = next();
      else if (a == "--replay") o.replay = next();
      else if (a == "--after") o.after = number(next());
      else if (a == "--do") add_doing(o.script, next());
      else if (a == "--picture") o.picture = next(), o.headless = true;
      else if (a == "--size") size = next();
      else if (a == "--help" || a == "-h") {
        std::printf("%s%s", built.name, help);
        return 0;
      } else throw Unclear(a + " is not something this knows. Try --help.");
    }
    if (!size.empty()) {
      const std::size_t x = size.find('x');
      if (x == std::string::npos) throw Unclear("--size wants something like 1280x720.");
      o.width = int(number(size.substr(0, x))), o.height = int(number(size.substr(x + 1)));
    }
    std::stable_sort(o.script.begin(), o.script.end(), [](const auto& l, const auto& r) { return l.at < r.at; });
    if (window) o.headless = false;
    if (!o.picture.empty() && o.after <= 0) o.after = 1;
    headless = o.headless;
    if (headless && o.seed == 0) o.seed = 1;

    SDL_SetAppMetadata(built.name, nullptr, nullptr);
    bool started = SDL_Init(SDL_INIT_VIDEO);
    if (!started && headless) { // no display at all
      SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
      started = SDL_Init(SDL_INIT_VIDEO);
    }
    if (!started) throw std::runtime_error(std::string("SDL could not start: ") + SDL_GetError());
    if (!headless && !o.silent) (void)SDL_InitSubSystem(SDL_INIT_AUDIO);
    // Without a window it keeps nothing, unless told where: a test should leave no saves behind.
    if (!saves_given && !headless && o.replay.empty()) {
      if (char* path = SDL_GetPrefPath("Zengine", built.name)) {
        o.saves = std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(path)));
        SDL_free(path);
      }
    }
    int code = 0;
    {
      Player player(std::move(o));
      code = player.run();
    }
    SDL_Quit();
    return code;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
#if defined(_WIN32)
    const bool seen = true;
#else
    const bool seen = SDL_WasInit(SDL_INIT_VIDEO) != 0; // with no display SDL's box would end this program in the middle
#endif
    if (!headless && seen && !dynamic_cast<const Unclear*>(&e))
      SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, built.name, e.what(), nullptr);
    SDL_Quit();
    return 1;
  }
}

} // namespace zen
