#include "screen.hpp"

#include <zengine/words.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <format>
#include <map>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace zen {

namespace {
std::runtime_error sdl_error(const char* what) {
  return std::runtime_error(std::string(what) + ": " + SDL_GetError());
}
msg::InputEvent event(Event::Kind kind, std::int64_t which = 0, Vector2 at = {}, std::string text = {}) {
  return {std::int64_t(kind), which, at.x, at.y, std::move(text)};
}

// ---- a hotkey pressed anywhere on the machine ----
// Windows tells the thread that registered it, by a message in its queue, which SDL's loop takes;
// its message hook finds the screen it is for. One hook for every screen in the program.
std::map<int, Screen*>& hotkeys() {
  static std::map<int, Screen*> screens;
  return screens;
}
#ifdef _WIN32
bool SDLCALL hear_hotkey(void*, MSG* m) {
  if (m->message != WM_HOTKEY) return true;
  const auto found = hotkeys().find(int(m->wParam));
  if (found == hotkeys().end()) return true;
  found->second->hotkey_pressed();
  return false;
}
/// "Ctrl+Alt+M" as the system says it: its modifiers and its key, or no key when it is not one.
std::pair<UINT, UINT> hotkey_of(const std::string& said) {
  UINT mods = MOD_NOREPEAT, key = 0;
  std::string part;
  const auto take = [&] {
    std::string p;
    for (char c : part)
      if (!std::isspace(static_cast<unsigned char>(c))) p += char(std::tolower(static_cast<unsigned char>(c)));
    part.clear();
    if (p.empty()) return;
    if (p == "ctrl" || p == "control") mods |= MOD_CONTROL;
    else if (p == "alt") mods |= MOD_ALT;
    else if (p == "shift") mods |= MOD_SHIFT;
    else if (p == "win" || p == "windows" || p == "super" || p == "meta") mods |= MOD_WIN;
    else if (p.size() == 1 && std::isalnum(static_cast<unsigned char>(p[0]))) key = UINT(std::toupper(static_cast<unsigned char>(p[0])));
    else if (p == "space") key = VK_SPACE;
    else if (p[0] == 'f' && p.size() <= 3 && std::all_of(p.begin() + 1, p.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); })) {
      const int n = std::atoi(p.c_str() + 1);
      if (n >= 1 && n <= 24) key = UINT(VK_F1 + n - 1);
    } else key = 0, mods = 0; // a word that is no key: no hotkey at all
  };
  for (char c : said) {
    if (c == '+') take();
    else part += c;
  }
  take();
  return {mods, mods ? key : 0};
}
#endif
/// Where a frameless window is held: its top edge moves it, its lower right corner sizes it.
SDL_HitTestResult SDLCALL frame_of(SDL_Window* w, const SDL_Point* at, void*) {
  int width = 0, height = 0;
  SDL_GetWindowSizeInPixels(w, &width, &height);
  const float density = std::max(1.0f, SDL_GetWindowPixelDensity(w));
  const int edge = int(8 * density), corner = int(14 * density);
  if (at->x >= width - corner && at->y >= height - corner) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
  if (at->y < edge) return SDL_HITTEST_DRAGGABLE;
  return SDL_HITTEST_NORMAL;
}

/// Why this is no picture that somebody means to be looked at, or nothing.
std::string too_much(const std::vector<Mark>& marks) {
  constexpr std::size_t most_marks = 50'000, most_corners = 500, most_letters = 200'000;
  if (marks.size() > most_marks) return std::format("a picture of {} marks, where {} are the most", marks.size(), most_marks);
  std::size_t letters = 0;
  for (const Mark& m : marks) {
    if (m.points.size() > most_corners) return std::format("a shape of {} corners, where {} are the most", m.points.size(), most_corners);
    if ((letters += m.text.size() + m.font.size()) > most_letters) return std::format("a picture of more than {} letters", most_letters);
  }
  return {};
}
} // namespace

Screen::Screen(Options options, Assets* assets) : _options(options), _assets(assets) {}

Screen::~Screen() {
#ifdef _WIN32
  if (_hotkey_id) UnregisterHotKey(nullptr, _hotkey_id);
#endif
  hotkeys().erase(_hotkey_id);
  _painter.reset();
  for (SDL_Cursor* c : _cursors) SDL_DestroyCursor(c);
  if (_renderer) SDL_DestroyRenderer(_renderer);
  if (_surface) SDL_DestroySurface(_surface);
  if (_window) SDL_DestroyWindow(_window);
  if (_unseen) SDL_DestroyWindow(_unseen);
}

void Screen::strict(bool yes) {
  _strict = yes;
  bound_painter();
}

void Screen::bound_painter() {
  if (_painter) _painter->hold_to(_strict ? Painter::Bounds{100, 200, 64 << 20, 512} : Painter::Bounds{});
}

Vector2 window_size(Vector2 asked, bool scaled, double screen_scale, Vector2 room) {
  // One that is not scaled draws its letters no larger in a larger window.
  const Vector2 wanted = scaled ? asked * std::clamp(screen_scale, 1.0, 4.0) : asked;
  return wanted * std::min({1.0, (room.x - 20) / wanted.x, (room.y - 60) / wanted.y});
}

void Screen::on(const msg::WindowWish& asked, loom::Mail& mail) {
  if (mail.sender() != game.from) return; // the window is the game's, and the workbench a guest in it
  msg::WindowWish m = asked;
  if (_strict) {
    SDL_Rect room{0, 0, 1920, 1080};
    if (!_options.headless) SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &room);
    m.width = std::clamp<std::int64_t>(m.width, 64, std::max(64, room.w)), m.height = std::clamp<std::int64_t>(m.height, 64, std::max(64, room.h));
    if (m.title.size() > 200) m.title = detail::whole_text(m.title.substr(0, 200));
  }
  const bool first = !_wished;
  const bool resize = first || m.width != _wish.width || m.height != _wish.height;
  _wish = m;
  _wished = true;
  _changed = true;
  Vector2 size(double(m.width), double(m.height));
  if (_options.width > 0) size = Vector2(_options.width, _options.height);

  if (_options.headless) {
    if (!first) return;
    _size = size;
    // Drawn by what would draw it for a player, in a window that is never shown. Where there is
    // none, SDL draws it alone, with rougher edges.
    SDL_Window* unseen = SDL_CreateWindow("", int(size.x), int(size.y), SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS);
    _renderer = unseen ? SDL_CreateRenderer(unseen, nullptr) : nullptr;
    _unseen = unseen;
    if (!_renderer) {
      _surface = SDL_CreateSurface(int(size.x), int(size.y), SDL_PIXELFORMAT_RGBA32);
      _renderer = _surface ? SDL_CreateSoftwareRenderer(_surface) : nullptr;
    } else if (SDL_Texture* paper = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, int(size.x), int(size.y))) {
      SDL_SetRenderTarget(_renderer, paper); // a picture may be larger than a window can be
    }
    if (!_renderer) throw sdl_error("There is nothing to draw on");
  } else if (first) {
    SDL_Rect room{0, 0, 1920, 1080};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &room);
    // A size that was given on the command line is meant as it is.
    const double scale = _options.width > 0 ? 1 : double(SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay()));
    const Vector2 made = window_size(size, m.scaled, scale, Vector2(room.w, room.h));
    _window = SDL_CreateWindow(m.title.c_str(), int(made.x), int(made.y),
                               SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN |
                                   (m.resizable ? SDL_WINDOW_RESIZABLE : SDL_WindowFlags{0}));
    if (!_window) throw sdl_error("The window could not be opened");
#if defined(__linux__)
    // Where there is no OpenGL SDL would take Vulkan, and by that no plain shape is drawn (SDL 3.4 with Mesa's lavapipe).
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "opengl,opengles2,software", SDL_HINT_DEFAULT);
#endif
    _renderer = SDL_CreateRenderer(_window, nullptr);
    if (!_renderer) throw sdl_error("The window could not be drawn in");
    SDL_SetRenderVSync(_renderer, 1);
    static constexpr SDL_SystemCursor shapes[] = {
        SDL_SYSTEM_CURSOR_DEFAULT, SDL_SYSTEM_CURSOR_POINTER, SDL_SYSTEM_CURSOR_TEXT,
        SDL_SYSTEM_CURSOR_CROSSHAIR, SDL_SYSTEM_CURSOR_EW_RESIZE, SDL_SYSTEM_CURSOR_NS_RESIZE};
    for (std::size_t i = 0; i < std::size(shapes); ++i) _cursors[i] = SDL_CreateSystemCursor(shapes[i]);
  } else {
    SDL_SetWindowTitle(_window, m.title.c_str());
    SDL_SetWindowResizable(_window, m.resizable);
    if (resize) SDL_SetWindowSize(_window, int(size.x + _bench_width), int(size.y));
  }
  if (!_painter) {
    _painter = std::make_unique<Painter>(_renderer);
    bound_painter();
    _driver = SDL_GetRendererName(_renderer);
  }
  look_at_display();
  arrange();
  if (first && _window) {
    do_ways(); // asked before the window was there: done before it is shown
    if (!_ways.hide) SDL_ShowWindow(_window);
  }
}

void Screen::on(const msg::WindowWays& m, loom::Mail& mail) {
  if (mail.sender() != game.from) return;
  _ways = m;
  do_ways();
}

void Screen::do_ways() {
  if (!_window) return; // headless, or not yet made: done when it is
  const msg::WindowWays& m = _ways;
  msg::WindowWays& done = _ways_done;
  if (m.on_top != done.on_top) SDL_SetWindowAlwaysOnTop(_window, m.on_top);
  if (m.frameless != done.frameless) {
    SDL_SetWindowBordered(_window, !m.frameless);
    SDL_SetWindowHitTest(_window, m.frameless ? frame_of : nullptr, nullptr);
  }
  if (m.place != done.place && !m.place.empty()) {
    SDL_Rect room{0, 0, 1920, 1080};
    SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(_window), &room);
    int w = 0, h = 0;
    SDL_GetWindowSize(_window, &w, &h);
    const int gap = 16;
    const bool right = m.place.find("right") != std::string::npos, left = m.place.find("left") != std::string::npos;
    const bool bottom = m.place.find("bottom") != std::string::npos, top = m.place.find("top") != std::string::npos;
    const int x = right ? room.x + room.w - w - gap : left ? room.x + gap : room.x + (room.w - w) / 2;
    const int y = bottom ? room.y + room.h - h - gap : top ? room.y + gap + 24 : room.y + (room.h - h) / 2;
    SDL_SetWindowPosition(_window, x, y);
  }
  if (m.hotkey != done.hotkey) {
#ifdef _WIN32
    static int next_id = 0x5a00;
    if (_hotkey_id) UnregisterHotKey(nullptr, _hotkey_id), hotkeys().erase(_hotkey_id), _hotkey_id = 0;
    const auto [mods, key] = hotkey_of(m.hotkey);
    if (key) {
      static bool hooked = false;
      if (!hooked) SDL_SetWindowsMessageHook(hear_hotkey, nullptr), hooked = true;
      const int id = ++next_id;
      if (RegisterHotKey(nullptr, id, mods, key)) {
        _hotkey_id = id;
        hotkeys()[id] = this;
      } else {
        std::fprintf(stderr, "zengine: the hotkey %s is taken by another program, or cannot be had\n", m.hotkey.c_str());
      }
    } else if (!m.hotkey.empty()) {
      std::fprintf(stderr, "zengine: '%s' is not a hotkey zengine knows (Ctrl, Alt, Shift, Win with a letter, digit, F1-F24 or Space)\n",
                   m.hotkey.c_str());
    }
#endif
  }
  if (m.hide && !_hidden) {
    SDL_HideWindow(_window);
    _hidden = true;
  }
  done = m;
  done.hide = false;
  _changed = true;
}

void Screen::hotkey_pressed() {
  if (!_window) return;
  const bool in_front = !_hidden && (SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS);
  if (in_front) {
    SDL_HideWindow(_window);
    _hidden = true;
    return;
  }
  SDL_ShowWindow(_window);
  SDL_RestoreWindow(_window);
  SDL_RaiseWindow(_window);
  _hidden = false;
  _changed = true;
}

void Screen::look_at_display() {
  if (!_window) return;
  int w = 0, h = 0;
  SDL_GetRenderOutputSize(_renderer, &w, &h);
  if (w > 0 && h > 0) _size = Vector2(w, h);
  const float density = SDL_GetWindowPixelDensity(_window);
  _density = density > 0 ? density : 1;
  const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(_window));
  _refresh = mode && mode->refresh_rate > 20 ? mode->refresh_rate : 60;
}

void Screen::share(double workbench_width) {
  if (workbench_width == _bench_width) return;
  const double more = workbench_width - _bench_width;
  _bench_width = workbench_width;
  if (workbench_width <= 0) {
    _bench_has_keys = false;
    workbench.events.clear();
    if (_mouse_pane == &workbench) _mouse_pane = nullptr;
  }
  // The window grows by the width of the workbench, so that the game stays the size it was.
  if (_window && !(SDL_GetWindowFlags(_window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))) {
    int w = 0, h = 0, x = 0, y = 0;
    SDL_GetWindowSize(_window, &w, &h);
    SDL_GetWindowPosition(_window, &x, &y);
    SDL_Rect room{0, 0, 1920, 1080};
    SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(_window), &room);
    const int wide = std::min(room.w, w + int(more));
    SDL_SetWindowPosition(_window, std::max(room.x, std::min(x, room.x + room.w - wide)), y);
    SDL_SetWindowSize(_window, wide, h);
    SDL_SyncWindow(_window);
    look_at_display();
  }
  _changed = true;
  arrange();
}

void Screen::arrange() {
  const double bench = std::min(_bench_width * _density, _size.x * 0.6);
  workbench.room = {_size.x - bench, 0, bench, _size.y};
  workbench.size = {bench / _density, _size.y / _density};
  workbench.view = {_density, 0, 0, _density, workbench.room.x, 0};

  const Rectangle room{0, 0, _size.x - bench, _size.y};
  if (_wish.scaled) {
    const Vector2 own(double(_wish.width), double(_wish.height));
    double times = std::min(room.width / own.x, room.height / own.y);
    if (_wish.pixelated && times >= 1) times = std::floor(times);
    const Vector2 shown = own * times;
    game.room = {std::round((room.width - shown.x) / 2), std::round((room.height - shown.y) / 2), shown.x, shown.y};
    game.size = own;
    game.view = {times, 0, 0, times, game.room.x, game.room.y};
  } else {
    game.room = room;
    game.size = room.size() / _density;
    game.view = {_density, 0, 0, _density, 0, 0};
  }
}

void Screen::on(const msg::Picture& m, loom::Mail& mail) {
  Pane* pane = mail.sender() == game.from ? &game : mail.sender() == workbench.from ? &workbench : nullptr;
  if (!pane) return; // a picture from a stage that is not shown here
  if (pane->picture.ink != m.ink || pane->picture.cursor != m.cursor ||
      pane->picture.wants_words != m.wants_words)
    _changed = true;
  pane->picture = m;
  pane->marks = read_ink(as_text(m.ink));
  if (!_strict) return;
  if (const std::string why = too_much(pane->marks); !why.empty()) {
    pane->marks.clear();
    _refused = "it said " + why + ", which is not drawn";
  }
}

void Screen::forget_pictures() {
  if (_painter) _painter->forget_pictures();
  _changed = true;
}

void Screen::on(const msg::Copy& m, loom::Mail&) {
  if (_strict && (_touched == 0 || SDL_GetTicksNS() - _touched > 2 * SDL_NS_PER_SECOND)) {
    _refused = "it wanted words on the clipboard, and nobody had pressed anything in its window";
    return;
  }
  SDL_SetClipboardText(m.words.c_str());
}

// ---- what the player does ----

Pane* Screen::pane_at(Vector2 p) {
  if (_bench_width > 0 && workbench.room.contains(p)) return &workbench;
  return &game;
}

void Screen::pretend(Pane& pane, msg::InputEvent e) { pane.events.push_back(std::move(e)); }

bool Screen::listen() {
  SDL_Event e;
  while (SDL_PollEvent(&e)) translate(e);
  return !_closed;
}

bool Screen::take(const SDL_Event& e) {
  SDL_Window* from = SDL_GetWindowFromEvent(&e);
  if (!from || from != _window) return false;
  translate(e);
  return true;
}

void Screen::reveal() {
  if (!_window) return;
  SDL_ShowWindow(_window);
  SDL_RestoreWindow(_window);
  _hidden = false;
  _changed = true;
}

void Screen::translate(const SDL_Event& e) {
  using Kind = Event::Kind;
  Pane& with_keys = _bench_has_keys ? workbench : game;
  const auto to_pane = [&](Pane& pane, float x, float y) { return pane.view.back(Vector2(x, y) * _density); };

  if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) _touched = SDL_GetTicksNS();
  switch (e.type) {
  case SDL_EVENT_QUIT: _closed = !_options.close_hides; break;
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    if (_options.close_hides && _window) {
      SDL_HideWindow(_window);
      _hidden = true;
    } else {
      _closed = true;
    }
    break;

  case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
  case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
  case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    look_at_display();
    arrange();
    _changed = true;
    break;
  case SDL_EVENT_WINDOW_EXPOSED: _changed = true; break;
  case SDL_EVENT_WINDOW_MINIMIZED: _hidden = true; break;
  case SDL_EVENT_WINDOW_RESTORED:
  case SDL_EVENT_WINDOW_SHOWN: _hidden = false, _changed = true; break;

  case SDL_EVENT_WINDOW_FOCUS_LOST:
    game.events.push_back(event(Kind::Unfocused));
    workbench.events.push_back(event(Kind::Unfocused));
    break;
  case SDL_EVENT_WINDOW_MOUSE_LEAVE:
    if (_mouse_pane) _mouse_pane->events.push_back(event(Kind::MouseAway));
    _mouse_pane = nullptr;
    break;

  case SDL_EVENT_KEY_DOWN: {
    const auto key = Key(e.key.scancode);
    const bool f_key = key == Key::F1 || key == Key::F11 || key == Key::F12 || (keeps_f_keys && key >= Key::F2 && key <= Key::F4);
    if (key == Key::F11 && !e.key.repeat && _window) {
      SDL_SetWindowFullscreen(_window, !(SDL_GetWindowFlags(_window) & SDL_WINDOW_FULLSCREEN));
    } else if (f_key) {
      own_keys.emplace_back(key, e.key.repeat);
    } else {
      with_keys.events.push_back(event(e.key.repeat ? Kind::KeyAgain : Kind::KeyDown, std::int64_t(key)));
      if (key == Key::V && (e.key.mod & SDL_KMOD_CTRL)) {
        if (char* words = SDL_GetClipboardText()) {
          with_keys.events.push_back(event(Kind::Pasted, 0, {}, words));
          SDL_free(words);
        }
      }
    }
    break;
  }
  case SDL_EVENT_KEY_UP:
    with_keys.events.push_back(event(Kind::KeyUp, std::int64_t(e.key.scancode)));
    break;
  case SDL_EVENT_TEXT_INPUT: with_keys.events.push_back(event(Kind::Typed, 0, {}, e.text.text)); break;

  case SDL_EVENT_MOUSE_MOTION: {
    // While a button is down the mouse belongs to the pane it went down in.
    Pane* now = _buttons && _mouse_pane ? _mouse_pane : pane_at(Vector2(e.motion.x, e.motion.y) * _density);
    if (_mouse_pane && now != _mouse_pane) _mouse_pane->events.push_back(event(Kind::MouseAway));
    _mouse_pane = now;
    const Vector2 at = to_pane(*now, e.motion.x, e.motion.y);
    // One move a frame is enough, unless something happened in between.
    if (!now->events.empty() && now->events.back().kind == std::int64_t(Kind::MouseMove)) now->events.pop_back();
    now->events.push_back(event(Kind::MouseMove, 0, at));
    break;
  }
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP: {
    const bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (!_buttons || !_mouse_pane) _mouse_pane = pane_at(Vector2(e.button.x, e.button.y) * _density);
    if (down) {
      const bool bench = _mouse_pane == &workbench;
      if (bench != _bench_has_keys) (bench ? game : workbench).events.push_back(event(Kind::Unfocused));
      _bench_has_keys = bench;
    }
    const int bit = 1 << e.button.button;
    _buttons = down ? _buttons | bit : _buttons & ~bit;
    if (_window) SDL_CaptureMouse(_buttons != 0);
    _mouse_pane->events.push_back(event(down ? Kind::MouseDown : Kind::MouseUp, e.button.button - 1,
                                        to_pane(*_mouse_pane, e.button.x, e.button.y)));
    break;
  }
  case SDL_EVENT_MOUSE_WHEEL: {
    const double way = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1;
    Pane* pane = _mouse_pane ? _mouse_pane : &game;
    pane->events.push_back(event(Kind::Wheel, 0, Vector2(-e.wheel.x, e.wheel.y) * way));
    break;
  }
  case SDL_EVENT_RENDER_TARGETS_RESET:
  case SDL_EVENT_RENDER_DEVICE_RESET:
    _painter = std::make_unique<Painter>(_renderer); // its textures went with the device
    bound_painter();
    _changed = true;
    break;
  default: break;
  }
}

// ---- drawing ----

void Screen::show(const std::vector<Mark>& over, Bitmap* copy) {
  if (!_renderer) return;
  _changed = false;
  if (_window) {
    const Pane& keys = _bench_has_keys ? workbench : game;
    if (keys.picture.wants_words != _typing) {
      _typing = keys.picture.wants_words;
      _typing ? SDL_StartTextInput(_window) : SDL_StopTextInput(_window);
    }
    const std::int64_t cursor = _mouse_pane ? _mouse_pane->picture.cursor : 0;
    if (cursor != _cursor) {
      const bool was_hidden = _cursor == std::int64_t(Cursor::Hidden);
      _cursor = cursor;
      if (cursor == std::int64_t(Cursor::Hidden)) SDL_HideCursor();
      else if (was_hidden) SDL_ShowCursor();
      if (cursor >= 0 && cursor < 6) SDL_SetCursor(_cursors[std::size_t(cursor)]);
    }
  }
  const Uint64 from = SDL_GetTicksNS();
  SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
  SDL_RenderClear(_renderer);
  _painter->new_frame();
  _painter->paint(game.marks, game.view, game.room, *_assets, _wish.pixelated);
  if (_bench_width > 0) _painter->paint(workbench.marks, workbench.view, workbench.room, *_assets, false);
  if (!over.empty()) {
    _painter->unbounded(true); // or a stranger could hide it, by a picture that is cut short
    _painter->paint(over, {_density, 0, 0, _density, 0, 0}, {0, 0, _size.x, _size.y}, *_assets, false);
    _painter->unbounded(false);
  }
  // Cut short: its letters and pictures are read by now, so the next one goes further. One that never gets through
  // is not tried for ever.
  if (!_painter->late()) _cut_short = 0;
  else if (++_cut_short < 30) _changed = true;
  SDL_FlushRenderer(_renderer);
  _paint_ms = double(SDL_GetTicksNS() - from) / 1e6;
  if (copy) *copy = photograph(); // before it is handed over, after which it is gone
  if (_window) SDL_RenderPresent(_renderer);
}

Bitmap Screen::photograph() {
  SDL_Surface* s = SDL_RenderReadPixels(_renderer, nullptr);
  SDL_Surface* rgba = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32) : nullptr;
  Bitmap out;
  if (rgba) {
    out = Bitmap(rgba->w, rgba->h);
    for (int y = 0; y < rgba->h; ++y) {
      const auto* row = static_cast<const std::uint8_t*>(rgba->pixels) + y * rgba->pitch;
      std::copy(row, row + rgba->w * 4, out.pixels.begin() + std::ptrdiff_t(y) * rgba->w * 4);
    }
    for (std::size_t i = 3; i < out.pixels.size(); i += 4) out.pixels[i] = 255;
  }
  SDL_DestroySurface(rgba);
  SDL_DestroySurface(s);
  return out;
}

} // namespace zen
