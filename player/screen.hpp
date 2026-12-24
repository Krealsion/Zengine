#pragma once

// The window. A weave at "zengine.screen": the game sends it pictures, the player hands it what
// SDL says happened, and it draws the last picture it was sent.

#include "painter.hpp"

#include <zengine/input.hpp>
#include <zengine/messages.hpp>
#include <zengine/ui/component.hpp>

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace zen {

/// One part of the window that a game is shown in.
struct Pane {
  loom::WeaveId from;          ///< the stage whose pictures these are
  Rectangle room;              ///< its part of the window, in the window's real pixels
  Vector2 size;                ///< how big the stage is told it is
  Placement view;              ///< from the stage's own pixels to the window's
  msg::Picture picture;
  std::vector<Mark> marks;
  std::vector<msg::InputEvent> events; ///< what the player did there since the last step
};

/// How large a window is made at first, in the screen's own pixels, for a game that asks for `asked`.
/// On a screen that is set to 150%, a scaled game is made that much larger: it would be the smallest
/// thing there otherwise, and its letters with it. What does not fit into `room`, with a title bar
/// and a little to spare, is brought down to it, keeping its shape.
Vector2 window_size(Vector2 asked, bool scaled, double screen_scale, Vector2 room);

class Screen : public loom::WeaveBase<Screen, msg::Held,
                                      loom::Accept<msg::Picture, msg::WindowWish, msg::WindowWays, msg::Copy>> {
public:
  struct Options {
    bool headless = false;
    int width = 0, height = 0; ///< when not zero, instead of what the game wishes
    /// Closing the window hides it, and the program goes on: for a host of many windows.
    bool close_hides = false;
  };
  Screen(Options options, Assets* assets);
  ~Screen() override;

  void on(const msg::Picture& m, loom::Mail& mail);
  void on(const msg::WindowWish& m, loom::Mail& mail);
  void on(const msg::WindowWays& m, loom::Mail& mail);
  /// Its hotkey was pressed: shown and brought forward, or put away when it was in front.
  void hotkey_pressed();
  void on(const msg::Copy& m, loom::Mail& mail);

  /// Take what the player did from SDL and give it to the pane it happened in. False when the
  /// window was closed.
  bool listen();
  /// As listen, for one event a host of many windows took from SDL itself. False when the event
  /// is not this window's, and nothing was done with it.
  bool take(const SDL_Event& e);
  /// Show the window again after it was closed.
  void reveal();
  /// As listen, for something the player did not really do.
  void pretend(Pane& pane, msg::InputEvent event);
  /// Give the workbench this much of the window, or none.
  void share(double workbench_width);
  /// Draw both panes, and these marks over everything. With `copy`, put what was drawn there too.
  void show(const std::vector<Mark>& over, Bitmap* copy = nullptr);

  /// The game is a stranger's. Its pictures are held to what a machine can draw while others go on, the window it
  /// wishes for to what a window can be, and words of its go to the clipboard only right after the player pressed a
  /// key or a button in it. What was not done for that reason is in `refused`.
  void strict(bool yes);
  /// What was not done, once each time it is asked, or nothing.
  std::string refused() { return std::exchange(_refused, {}); }

  Pane game, workbench;
  /// Keys the player pressed that are for the player itself, such as F1.
  std::vector<std::pair<Key, bool>> own_keys; ///< and whether it is the keyboard repeating
  bool keeps_f_keys = false; ///< F2 to F4 are the player's too, while the workbench is open

  /// The window's size and how many of its pixels make one of ours.
  Vector2 size() const { return _size; }
  double density() const { return _density; }
  double refresh_rate() const { return _refresh; }
  bool hidden() const { return _hidden; }
  /// How long the last frame took to turn into triangles and hand over.
  double paint_ms() const { return _paint_ms; }
  bool changed() const { return _changed; }
  /// Whether the game has asked for its window. Until then there is nothing to paint with.
  bool wished() const { return _wished; }
  Painter& painter() { return *_painter; }
  /// The files of its pictures changed: they are read again, and the window is drawn anew though the game may say the
  /// same picture as before.
  void forget_pictures();
  const std::string& driver() const { return _driver; }

private:
  void arrange();
  Bitmap photograph();
  void translate(const SDL_Event& e);
  Pane* pane_at(Vector2 window_point);
  void look_at_display();
  void bound_painter();

  Options _options;
  Assets* _assets;
  SDL_Window* _window = nullptr;
  SDL_Window* _unseen = nullptr; ///< what a headless run draws with
  SDL_Renderer* _renderer = nullptr;
  SDL_Surface* _surface = nullptr;
  std::unique_ptr<Painter> _painter;
  std::string _driver;
  msg::WindowWish _wish;
  msg::WindowWays _ways, _ways_done; ///< as the game asked, and as done to the window so far
  int _hotkey_id = 0;                ///< registered with the system, or 0
  void do_ways();
  bool _wished = false, _hidden = false, _changed = true, _closed = false, _typing = false;
  Vector2 _size{960, 600}; ///< in real pixels
  double _density = 1, _refresh = 60, _bench_width = 0, _paint_ms = 0;
  Pane* _mouse_pane = nullptr;
  int _buttons = 0;
  bool _bench_has_keys = false;
  std::int64_t _cursor = 0;
  std::array<SDL_Cursor*, 7> _cursors{};
  bool _strict = false;
  Uint64 _touched = 0; ///< when the player last pressed something in the window, by SDL's clock
  std::string _refused;
  int _cut_short = 0; ///< frames in a row
};

} // namespace zen
