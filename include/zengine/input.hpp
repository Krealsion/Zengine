#pragma once

// What the player is doing: keys, the mouse, and words typed.
//
//   if (input.pressed(Key::Space)) jump();          // once, when it goes down
//   if (input.held(Key::Left)) x -= speed * dt;     // for as long as it is down
//   position += input.direction() * speed * dt;     // arrows or WASD, the same length diagonally
//   if (input.clicked()) shoot(input.mouse());
//
// Components look first. What they use does not reach `update`, so a click on a button is never
// also a shot fired, and a letter typed into a text box is never also a move.
//
// "This frame" below is one call of `update`. When several are made for one picture, the first sees
// what the player did, and the rest only what is still held.

#include <zengine/keep.hpp>
#include <zengine/types.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace zen {

/// The keys, numbered as USB keyboards number them: a Key is a place on the keyboard, and keeps
/// its place whatever the letters printed there.
enum class Key : std::int64_t {
  None = 0,
  A = 4, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
  Num1 = 30, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9, Num0,
  Enter = 40, Escape, Backspace, Tab, Space, Minus, Equals, LeftBracket, RightBracket, Backslash,
  Semicolon = 51, Quote, Grave, Comma, Period, Slash, CapsLock,
  F1 = 58, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
  Insert = 73, Home, PageUp, Delete, End, PageDown, Right, Left, Down, Up,
  PadDivide = 84, PadMultiply, PadMinus, PadPlus, PadEnter,
  Pad1 = 89, Pad2, Pad3, Pad4, Pad5, Pad6, Pad7, Pad8, Pad9, Pad0, PadPeriod,
  LeftCtrl = 224, LeftShift, LeftAlt, LeftSystem, RightCtrl, RightShift, RightAlt, RightSystem,
};

/// "Space", "Left Shift", "A": a key's name, for a settings screen or a hint.
std::string name_of(Key key);
/// The key with that name, whatever its case, or Key::None.
Key key_named(std::string_view name);

enum class Mouse : std::int64_t { Left = 0, Middle, Right, Back, Forward };

/// One thing the player did, or that came from outside beside it, as it crosses from the window to
/// the game.
struct Event {
  enum class Kind : std::int64_t {
    KeyDown,   ///< which = the Key
    KeyAgain,  ///< which = the Key, held long enough for the keyboard to repeat it
    KeyUp,     ///< which = the Key
    MouseDown, ///< which = the Mouse button, at where
    MouseUp,   ///< which = the Mouse button, at where
    MouseMove, ///< at where
    MouseAway, ///< the mouse left the window
    Wheel,     ///< where = how far, up and left positive, in notches
    Typed,     ///< text
    Pasted,    ///< text
    Unfocused, ///< another window took the keyboard, so every key and button counts as let go
    Clock,     ///< the clock on the wall (wall_clock.hpp), which is nothing the player did: which = the
               ///< minute, counted from 1970 in UTC, where.x = how many the player's time is ahead of it
  };
  Kind kind = Kind::KeyDown;
  std::int64_t which = 0;
  Vector2 where;
  std::string text;
};

class Input {
public:
  bool held(Key key) const { return _keys[slot(key)].down; }
  bool pressed(Key key) const { return _keys[slot(key)].pressed; }
  bool released(Key key) const { return _keys[slot(key)].released; }
  /// Seconds it has been down. Once it is let go, how long it had been, until it goes down again:
  /// ask `held` or `released` beside it.
  double held_for(Key key) const { return _keys[slot(key)].seconds; }
  /// Pressed now, and again and again while it stays down, as a keyboard repeats a letter.
  bool repeated(Key key) const { return _keys[slot(key)].pressed || _keys[slot(key)].again; }
  /// Pressed within `seconds` of the last time it was let go.
  bool double_tapped(Key key, double seconds = 0.3) const {
    return _keys[slot(key)].pressed && _keys[slot(key)].since_last < seconds;
  }
  /// Let go within `seconds` of going down: a tap, and not a hold.
  bool tapped(Key key, double seconds = 0.25) const {
    return _keys[slot(key)].released && _keys[slot(key)].seconds <= seconds;
  }
  /// Any key went down this frame. `which`, when given, is told which; of several, the one with the
  /// lowest number.
  bool any_pressed(Key* which = nullptr) const;

  bool shift() const { return held(Key::LeftShift) || held(Key::RightShift); }
  bool ctrl() const { return held(Key::LeftCtrl) || held(Key::RightCtrl); }
  bool alt() const { return held(Key::LeftAlt) || held(Key::RightAlt); }

  /// -1 while `less` is held, 1 while `more` is, 0 for neither or both.
  double axis(Key less, Key more) const { return double(held(more)) - double(held(less)); }
  /// Where the arrow keys or WASD point, never longer than 1.
  Vector2 direction() const;

  /// Where the mouse is, in the game's own pixels.
  Vector2 mouse() const { return _mouse; }
  /// How far the mouse moved this frame.
  Vector2 mouse_moved() const { return _moved; }
  /// Whether the mouse is over the window, and not over a component that covers the game there.
  bool mouse_over() const { return _over; }
  bool held(Mouse button) const { return _buttons[slot(button)].down; }
  bool pressed(Mouse button) const { return _buttons[slot(button)].pressed; }
  bool released(Mouse button) const { return _buttons[slot(button)].released; }
  double held_for(Mouse button) const { return _buttons[slot(button)].seconds; }
  /// The left button went down this frame, on nothing that covers the game there.
  bool clicked() const { return pressed(Mouse::Left); }
  bool double_clicked(double seconds = 0.35) const {
    return clicked() && _buttons[0].since_last < seconds;
  }
  /// How far the wheel turned this frame, up and left positive.
  Vector2 wheel() const { return _wheel; }

  /// The words typed this frame, and the words pasted. A component that takes words uses them up
  /// while it has the keyboard; otherwise they reach `update`. The window takes typed words from
  /// the system only while somebody wants them: such a component, or a state whose last update
  /// asked `typed`. So ask in every update in which the player may be typing.
  const std::string& typed() const {
    _typed_asked = true;
    return _typed;
  }
  const std::string& pasted() const { return _pasted; }

  /// What happened this frame, one after the other. All the above says how things stand at the frame's end, which is what
  /// a game wants; what takes a line, or hands keys on, wants to know what came first: "ls", Enter, "cd" are three things
  /// however slow the frame was. What was used up is not among them.
  const std::vector<Event>& happened() const { return _happened; }

  /// Use something up, so that nothing after this sees it happen. A key or button that is down
  /// counts as up until it is pressed again.
  void take(Key key);
  void take(Mouse button);
  void take_mouse();
  void take_wheel() { _wheel = {}; }
  void take_keys();

  /// Begin a frame `dt` long in which `events` happened.
  void step(double dt, const std::vector<Event>& events);
  /// Forget what happened this frame and leave only what is still held: what a second update in
  /// the same frame sees.
  void settle();

private:
  struct Button {
    bool down = false;
    bool pressed = false;
    bool released = false;
    bool again = false;
    double seconds = 0;
    double since_last = 1e9;
    ZEN_KEEP(down, seconds, since_last);
  };
  static std::size_t slot(Key k) { return std::size_t(k) < 256 ? std::size_t(k) : 0; }
  static std::size_t slot(Mouse b) { return std::size_t(b) < 5 ? std::size_t(b) : 4; }
  static void press(Button& b);
  static void release(Button& b);

  std::array<Button, 256> _keys{};
  std::array<Button, 5> _buttons{};
  Vector2 _mouse, _moved, _wheel;
  bool _over = false;
  std::string _typed, _pasted;
  std::vector<Event> _happened;

  friend class StageCore;
  mutable bool _typed_asked = false;

  friend struct detail::KeepAccess;
  void zen_keep(Keeper& k);
};

} // namespace zen
