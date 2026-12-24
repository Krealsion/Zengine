#include <zengine/input.hpp>

#include <cctype>

namespace zen {

namespace {
struct Named {
  Key key;
  const char* name;
};
constexpr Named names[] = {
    {Key::Enter, "Enter"}, {Key::Escape, "Escape"}, {Key::Backspace, "Backspace"},
    {Key::Tab, "Tab"}, {Key::Space, "Space"}, {Key::Minus, "-"}, {Key::Equals, "="},
    {Key::LeftBracket, "["}, {Key::RightBracket, "]"}, {Key::Backslash, "\\"},
    {Key::Semicolon, ";"}, {Key::Quote, "'"}, {Key::Grave, "`"}, {Key::Comma, ","},
    {Key::Period, "."}, {Key::Slash, "/"}, {Key::CapsLock, "Caps Lock"}, {Key::Insert, "Insert"},
    {Key::Home, "Home"}, {Key::PageUp, "Page Up"}, {Key::Delete, "Delete"}, {Key::End, "End"},
    {Key::PageDown, "Page Down"}, {Key::Right, "Right"}, {Key::Left, "Left"}, {Key::Down, "Down"},
    {Key::Up, "Up"}, {Key::PadDivide, "Pad /"}, {Key::PadMultiply, "Pad *"},
    {Key::PadMinus, "Pad -"}, {Key::PadPlus, "Pad +"}, {Key::PadEnter, "Pad Enter"},
    {Key::PadPeriod, "Pad ."}, {Key::LeftCtrl, "Left Ctrl"}, {Key::LeftShift, "Left Shift"},
    {Key::LeftAlt, "Left Alt"}, {Key::LeftSystem, "Left System"}, {Key::RightCtrl, "Right Ctrl"},
    {Key::RightShift, "Right Shift"}, {Key::RightAlt, "Right Alt"},
    {Key::RightSystem, "Right System"},
};
} // namespace

std::string name_of(Key key) {
  const auto k = std::int64_t(key);
  if (key >= Key::A && key <= Key::Z) return std::string(1, char('A' + (k - std::int64_t(Key::A))));
  if (key >= Key::Num1 && key <= Key::Num0)
    return std::to_string((k - std::int64_t(Key::Num1) + 1) % 10);
  if (key >= Key::F1 && key <= Key::F12)
    return "F" + std::to_string(k - std::int64_t(Key::F1) + 1);
  if (key >= Key::Pad1 && key <= Key::Pad0)
    return "Pad " + std::to_string((k - std::int64_t(Key::Pad1) + 1) % 10);
  for (const Named& n : names) {
    if (n.key == key) return n.name;
  }
  return key == Key::None ? "" : "Key " + std::to_string(k);
}

Key key_named(std::string_view name) {
  for (std::int64_t k = 1; k < 256; ++k) {
    const std::string known = name_of(Key(k));
    if (known.size() == name.size() &&
        std::equal(known.begin(), known.end(), name.begin(), [](char a, char b) {
          return std::tolower(std::uint8_t(a)) == std::tolower(std::uint8_t(b));
        }))
      return Key(k);
  }
  return Key::None;
}

bool Input::any_pressed(Key* which) const {
  for (std::size_t i = 1; i < _keys.size(); ++i) {
    if (_keys[i].pressed) {
      if (which) *which = Key(i);
      return true;
    }
  }
  return false;
}

Vector2 Input::direction() const {
  const auto either = [&](Key a, Key b) { return double(held(a) || held(b)); };
  const Vector2 d{either(Key::Right, Key::D) - either(Key::Left, Key::A),
                  either(Key::Down, Key::S) - either(Key::Up, Key::W)};
  return d.limited(1);
}

void Input::press(Button& b) {
  b.down = true;
  b.pressed = true;
  b.seconds = 0;
}

void Input::release(Button& b) {
  if (!b.down) return; // it was already used up, or went down before anyone was looking
  b.down = false;
  b.released = true;
  b.since_last = 0;
}

void Input::settle() {
  for (Button& b : _keys) b.pressed = b.released = b.again = false;
  for (Button& b : _buttons) b.pressed = b.released = b.again = false;
  _moved = _wheel = {};
  _typed.clear();
  _pasted.clear();
  _happened.clear();
}

void Input::step(double dt, const std::vector<Event>& events) {
  settle();
  const auto age = [dt](Button& b) {
    if (b.down) {
      b.seconds += dt;
    } else {
      b.since_last += dt;
    }
  };
  for (Button& b : _keys) age(b);
  for (Button& b : _buttons) age(b);

  const Vector2 before = _mouse;
  for (const Event& e : events) {
    const auto key = [&]() -> Button& { return _keys[slot(Key(e.which))]; };
    const auto button = [&]() -> Button& { return _buttons[slot(Mouse(e.which))]; };
    switch (e.kind) {
    case Event::Kind::KeyDown: press(key()); break;
    case Event::Kind::KeyAgain:
      // The keyboard goes on repeating a key that was used up, or let go for the player when another
      // window came: it counts as up until it is pressed again.
      key().again = key().down;
      break;
    case Event::Kind::KeyUp: release(key()); break;
    case Event::Kind::MouseDown:
      _mouse = e.where;
      _over = true;
      press(button());
      break;
    case Event::Kind::MouseUp:
      _mouse = e.where;
      release(button());
      break;
    case Event::Kind::MouseMove:
      _mouse = e.where;
      _over = true;
      break;
    case Event::Kind::MouseAway: _over = false; break;
    case Event::Kind::Wheel: _wheel += e.where; break;
    case Event::Kind::Typed: _typed += e.text; break;
    case Event::Kind::Pasted: _pasted += e.text; break;
    case Event::Kind::Unfocused:
      for (Button& b : _keys) release(b);
      for (Button& b : _buttons) release(b);
      break;
    case Event::Kind::Clock: break; // the stage has it
    }
  }
  _moved = _mouse - before;
  _happened = events;
}

namespace {
bool of_the_keys(const Event& e) {
  using Kind = Event::Kind;
  return e.kind == Kind::KeyDown || e.kind == Kind::KeyAgain || e.kind == Kind::KeyUp || e.kind == Kind::Typed || e.kind == Kind::Pasted;
}
bool of_a_button(const Event& e) { return e.kind == Event::Kind::MouseDown || e.kind == Event::Kind::MouseUp; }
} // namespace

void Input::take(Key key) {
  _keys[slot(key)] = Button{};
  std::erase_if(_happened, [&](const Event& e) { return of_the_keys(e) && e.kind != Event::Kind::Typed && e.kind != Event::Kind::Pasted && Key(e.which) == key; });
}
void Input::take(Mouse button) {
  _buttons[slot(button)] = Button{};
  std::erase_if(_happened, [&](const Event& e) { return of_a_button(e) && Mouse(e.which) == button; });
}

void Input::take_mouse() {
  for (Button& b : _buttons) b = Button{};
  _over = false;
  _moved = _wheel = {};
  std::erase_if(_happened, [](const Event& e) { return !of_the_keys(e) && e.kind != Event::Kind::Unfocused; });
}

void Input::take_keys() {
  for (Button& b : _keys) b = Button{};
  _typed.clear();
  _pasted.clear();
  std::erase_if(_happened, of_the_keys);
}

void Input::zen_keep(Keeper& k) {
  // Only the keys with something to say. Two hundred at rest would be most of every save.
  const auto quiet = [](const Button& b) { return !b.down && b.since_last > 2; };
  std::map<std::int64_t, Button> keys, buttons;
  if (k.is_saving()) {
    for (std::size_t i = 0; i < _keys.size(); ++i)
      if (!quiet(_keys[i])) keys[std::int64_t(i)] = _keys[i];
    for (std::size_t i = 0; i < _buttons.size(); ++i)
      if (!quiet(_buttons[i])) buttons[std::int64_t(i)] = _buttons[i];
  }
  k("keys", keys);
  k("buttons", buttons);
  k("mouse", _mouse);
  k("over", _over);
  if (!k.is_saving()) {
    _keys = {};
    _buttons = {};
    for (const auto& [i, b] : keys)
      if (i >= 0 && i < 256) _keys[std::size_t(i)] = b;
    for (const auto& [i, b] : buttons)
      if (i >= 0 && i < 5) _buttons[std::size_t(i)] = b;
  }
}

} // namespace zen
