#include <zengine/ui/interface.hpp>
#include <zengine/words.hpp>

#include <cmath>

namespace zen {

namespace {
/// Move `value` toward 1 or 0, getting there in about an eighth of a second.
void fade(double& value, bool on, double dt) { value = approach(value, on ? 1 : 0, dt * 8); }
/// A place in words that may have changed since: within them, and past the character it is in the
/// middle of. So a caret after ":)" stands after the smile that was put there for it.
std::size_t whole_place(std::string_view words, std::size_t at) {
  while (at < words.size() && (std::uint8_t(words[at]) & 0xC0) == 0x80) ++at;
  return std::min(at, words.size());
}
} // namespace

// ---- text ----

void Text::refresh() {
  Component::refresh();
  if (!shown()) return;
  _now = _words.get();
  if (!focused()) _from = _to = 0; // what was chosen goes when something else is
  _from = whole_place(_now, _from), _to = whole_place(_now, _to);
  _color_now = _colored ? _color.get() : _faint ? theme().faint : theme().text;
}

double Text::fit_width(double widest) {
  return Component::font(_font)->measure(_now, size_now(), widest).x;
}

double Text::fit_height(double width) {
  return Component::font(_font)->measure(_now, size_now(), width).y;
}

bool Text::selecting() const {
  if (!_selectable) return false;
  for (const Component* p = parent(); p; p = p->parent())
    if (p->clickable()) return false;
  return true;
}

Text::Laid Text::laid() const {
  const auto f = Component::font(_font);
  const Rectangle in = inside();
  Laid l;
  l.lines = f->lines(_now, size_now(), in.width);
  l.tall = f->line_height(size_now());
  l.top = in.center().y - l.tall * double(l.lines.size()) / 2;
  return l;
}

double Text::line_x(std::string_view line) const {
  const Rectangle in = inside();
  const double wide = Component::font(_font)->width(line, size_now());
  if (_text_align == Align::Center) return in.center().x - wide / 2;
  return _text_align == Align::End ? in.right() - wide : in.left();
}

std::size_t Text::index_at(Vector2 at) const {
  const Laid l = laid();
  if (l.lines.empty()) return 0;
  const int row = std::clamp(int(std::floor((at.y - l.top) / l.tall)), 0, int(l.lines.size()) - 1);
  const std::string_view line = l.lines[std::size_t(row)];
  const std::size_t col =
      Component::font(_font)->character_at(line, size_now(), at.x - line_x(line));
  return std::size_t(line.data() - _now.data()) + std::min(col, line.size());
}

std::string Text::chosen() const {
  const std::size_t a = std::min(_from, _to), b = std::max(_from, _to);
  return _now.substr(std::min(a, _now.size()), std::min(b, _now.size()) - std::min(a, _now.size()));
}

void Text::choose(std::size_t from, std::size_t to) {
  _from = std::min(from, _now.size()), _to = std::min(to, _now.size());
}

void Text::on_press(Vector2 at) { _from = _to = index_at(at); }
void Text::on_drag(Vector2 at) { _to = index_at(at); }

bool Text::on_keys(const Input& input) {
  if (!selecting()) return false;
  const bool ctrl = input.ctrl() && !input.alt();
  if (ctrl && input.pressed(Key::A)) return _from = 0, _to = _now.size(), true;
  if (ctrl && input.pressed(Key::C) && _from != _to) return ui()->copy(chosen()), true;
  if (input.pressed(Key::Escape) && _from != _to) return _from = _to = 0, true;
  return false;
}

void Text::draw(Graphics& g) {
  const auto letters = g.font(_font.empty() ? theme().font : _font);
  const Rectangle in = inside();
  if (_from != _to && focused()) {
    // What is chosen, under its letters: a band on each line it is on.
    const std::size_t a = std::min(_from, _to), b = std::max(_from, _to);
    const Laid l = laid();
    const auto f = Component::font(_font);
    Color band = theme().accent;
    band.alpha = 90;
    for (std::size_t i = 0; i < l.lines.size(); ++i) {
      const std::string_view line = l.lines[i];
      const std::size_t start = std::size_t(line.data() - _now.data()), end = start + line.size();
      if (b <= start || a >= end) continue;
      const std::size_t from = std::max(a, start) - start, to = std::min(b, end) - start;
      const double x = line_x(line), y = l.top + l.tall * double(i);
      const double x0 = x + f->width(line.substr(0, from), size_now());
      const double x1 = x + f->width(line.substr(0, to), size_now());
      g.fill_rectangle({x0, y, std::max(1.0, x1 - x0), l.tall}, band, 2);
    }
  }
  g.draw_text(_now, in, size_now(), _color_now, _text_align);
}

// ---- button ----

void Button::refresh() {
  Component::refresh();
  if (!shown()) return;
  _now = _words.get();
  _color_now = _color.get();
  _chosen_now = _chosen.get();
}

double Button::fit_width(double) { return font()->width(_now, size_now()); }
double Button::fit_height(double) { return font()->line_height(size_now()); }

void Button::update(double dt) {
  fade(_warm, hovered() && enabled(), dt);
  fade(_down, held() && hovered(), dt * 2);
}

Color Button::color_now() const {
  const Theme& t = theme();
  return _style == Style::Primary || _chosen_now ? t.accent : _style == Style::Colored ? _color_now : t.raised;
}

void Button::draw(Graphics& g) {
  const Theme& t = theme();
  const bool strong = _style == Style::Primary || _chosen_now;
  const Color own = strong ? t.accent : _style == Style::Colored ? _color_now : t.raised;
  const Color words = strong                       ? t.on_accent
                      : _style != Style::Colored   ? t.text
                      : own.brightness() > 0.62    ? Color::hex(0x14161c)
                                                   : colors::white;
  // Toward the words under the mouse, and away from them when pressed, in any theme.
  Color fill = own.mixed(words, 0.10 * _warm).darker(0.14 * _down);
  if (_style == Style::Quiet && !strong) fill = fill.faded(_warm);
  g.fill_rectangle(box(), fill, t.rounded);
  g.draw_text(_now, inside().moved({0, _down}), size_now(), words, _text_align);
}

// ---- check box ----

void CheckBox::refresh() {
  Component::refresh();
  if (shown()) _now = _label.get();
}

double CheckBox::fit_width(double) {
  return theme().text_size * 1.2 + (_now.empty() ? 0 : 10 + font()->width(_now, theme().text_size));
}
double CheckBox::fit_height(double) { return font()->line_height(theme().text_size) + 4; }

void CheckBox::update(double dt) { fade(_filled, *_value, dt * 1.5); }

void CheckBox::on_clicked() {
  *_value = !*_value;
  if (_on_change) _on_change(*_value);
}

void CheckBox::draw(Graphics& g) {
  const Theme& t = theme();
  const double side = std::round(t.text_size * 1.2);
  const Rectangle in = inside();
  const Rectangle tick{in.x, std::round(in.center().y - side / 2), side, side};
  g.fill_rectangle(tick, t.raised.mixed(t.accent, _filled * _filled), 5);
  g.draw_rectangle(tick, (hovered() ? t.faint : t.line).mixed(t.accent, _filled), 1, 5);
  if (_filled > 0.1) {
    const auto grow = g.scaled(0.6 + 0.4 * _filled, tick.center());
    const auto p = [&](double x, double y) { return Vector2{tick.x + side * x, tick.y + side * y}; };
    g.draw_path({p(0.24, 0.52), p(0.43, 0.70), p(0.76, 0.32)}, t.on_accent.faded(_filled), side / 9);
  }
  g.draw_text(_now, {in.x + side + 10, in.y, in.width - side - 10 + 1, in.height}, t.text_size,
              t.text, Align::Start);
}

// ---- slider ----

void Slider::set(double v) {
  if (_step > 0) {
    // The last step may lie before the high end. A little over, for one a double says as 2.99999.
    const double last = std::floor((_high - _low) / _step + 1e-9);
    v = _low + std::min(std::round((v - _low) / _step), last) * _step;
  }
  v = std::clamp(v, _low, _high);
  if (v == _get()) return;
  _set(v);
  if (_on_change) _on_change(v);
}

void Slider::set_from(Vector2 at) {
  const Rectangle in = inside().grown(0);
  const double room = std::max(1.0, in.width - 18);
  set(lerp(_low, _high, std::clamp((at.x - in.x - 9) / room, 0.0, 1.0)));
}

bool Slider::on_keys(const Input& input) {
  const double by = double(input.repeated(Key::Right)) - double(input.repeated(Key::Left));
  if (by == 0) return false;
  set(_get() + by * (_step > 0 ? _step : (_high - _low) / 20));
  return true;
}

void Slider::update(double dt) { fade(_warm, (hovered() || held()) && enabled(), dt); }

void Slider::draw(Graphics& g) {
  const Theme& t = theme();
  const Rectangle in = inside();
  const double part = _high > _low ? std::clamp((_get() - _low) / (_high - _low), 0.0, 1.0) : 0;
  const double x = in.x + 9 + (in.width - 18) * part, y = in.center().y;
  g.fill_rectangle({in.x, y - 3, in.width, 6}, t.raised, 3);
  g.fill_rectangle({in.x, y - 3, x - in.x, 6}, t.accent, 3);
  g.fill_circle({x, y + 1}, 10 + _warm, colors::black.faded(0.25));
  g.fill_circle({x, y}, 8 + 1.5 * _warm, t.on_accent.mixed(t.text, 0.1));
}

// ---- bar and picture ----

void Bar::refresh() {
  Component::refresh();
  if (!shown()) return;
  _now = _amount.get();
  _color_now = _colored ? _color.get() : theme().accent;
}

void Bar::draw(Graphics& g) {
  const double part = std::isfinite(_now) ? std::clamp(_now, 0.0, 1.0) : 0;
  const Rectangle b = box();
  const double round = std::min(b.width, b.height) / 2;
  g.fill_rectangle(b, theme().raised, round);
  if (part <= 0) return;
  // Cut off by a clip and not drawn narrower, so a nearly empty bar keeps its round end.
  const Rectangle full = _upright ? Rectangle{b.x, b.bottom() - b.height * part, b.width, b.height * part}
                                  : Rectangle{b.x, b.y, b.width * part, b.height};
  const auto only = g.clipped(full);
  g.fill_rectangle(b, _color_now, round);
}

void Image::refresh() {
  Component::refresh();
  if (!shown()) return;
  _now = _file.get();
  _tint_now = _tint.get();
}

double Image::fit_width(double widest) {
  const Vector2 own = ui() && ui()->assets() ? ui()->assets()->image_size(_now) : Vector2{};
  const RangeLook told = look_now();
  if (told.height->kind != Size::Kind::Pixels || own.y <= 0) return std::min(own.x, widest);
  // As wide as its shape makes it at the height it was given.
  const double tall = std::max(*told.min_height, std::min(told.height->amount, *told.max_height)) - told.padding->down();
  return std::min(own.x * std::max(0.0, tall) / own.y, widest);
}

double Image::fit_height(double width) {
  const Vector2 own = ui() && ui()->assets() ? ui()->assets()->image_size(_now) : Vector2{};
  return own.x > 0 ? own.y * width / own.x : 0;
}

void Image::draw(Graphics& g) {
  if (_now.empty()) return;
  Rectangle in = inside();
  const RangeLook told = look_now();
  const Vector2 own = g.image_size(_now);
  // Stretched only when both its sizes were given. A pixel off is only its box's whole pixels.
  if ((told.width->kind == Size::Kind::Fit || told.height->kind == Size::Kind::Fit) && own.x > 0 && own.y > 0) {
    const double times = std::min(in.width / own.x, in.height / own.y);
    const Vector2 size = own * times;
    if (in.width - size.x >= 2 || in.height - size.y >= 2) in = Rectangle::around(in.center(), size);
  }
  g.draw_image(_now, in, _tint_now);
}

// ---- text box ----

namespace {
bool in_a_word(char c) { return std::uint8_t(c) >= 0x80 || std::isalnum(std::uint8_t(c)) || c == '_'; }
std::size_t length_of(std::string_view words) {
  std::size_t n = 0;
  for (std::size_t at = 0; at < words.size(); ++n) next_character(words, at);
  return n;
}
} // namespace

double TextBox::fit_height(double) { return font()->line_height(size_now()); }

std::size_t TextBox::character_at(Vector2 at) const {
  return font()->character_at(*_text, size_now(), at.x - inside().x + _scrolled);
}

std::size_t TextBox::word_before(std::size_t at) const {
  while (at > 0 && !in_a_word((*_text)[at - 1])) --at;
  while (at > 0 && in_a_word((*_text)[at - 1])) --at;
  return at;
}

std::size_t TextBox::word_after(std::size_t at) const {
  while (at < _text->size() && in_a_word((*_text)[at])) ++at;
  while (at < _text->size() && !in_a_word((*_text)[at])) ++at;
  return at;
}

void TextBox::move(std::size_t to, bool choosing) {
  _caret = to;
  if (!choosing) _anchor = to;
  _blink = 0;
}

void TextBox::select_all() {
  _anchor = 0;
  _caret = _text->size();
}

void TextBox::erase_chosen() {
  const auto [from, to] = std::minmax(_caret, _anchor);
  _text->erase(from, to - from);
  move(from, false);
}

void TextBox::type(std::string_view words) {
  std::string fits;
  const auto [from, to] = std::minmax(_caret, _anchor);
  std::size_t count = length_of(*_text) - length_of(std::string_view(*_text).substr(from, to - from));
  for (std::size_t at = 0; at < words.size();) {
    const std::size_t here = at;
    const char32_t c = next_character(words, at);
    if (c < 32 || c == 127) continue; // one line holds no new lines
    const std::string_view letter = words.substr(here, at - here);
    if (!_only.empty() && _only.find(letter) == std::string::npos) continue;
    if (_most > 0 && count >= std::size_t(_most)) break;
    fits += letter;
    ++count;
  }
  if (fits.empty()) return;
  erase_chosen();
  _text->insert(_caret, fits);
  move(_caret + fits.size(), false);
  changed();
}

void TextBox::changed() {
  if (_on_change) _on_change();
  stay_inside(); // it may have changed the words
}

void TextBox::stay_inside() {
  _caret = whole_place(*_text, _caret);
  _anchor = whole_place(*_text, _anchor);
}

void TextBox::update(double dt) {
  _blink += dt;
  stay_inside(); // the string is the game's to change
  const double room = inside().width, at = font()->width(std::string_view(*_text).substr(0, _caret), size_now());
  const double all = font()->width(*_text, size_now());
  if (!focused()) _scrolled = 0;
  else if (at - _scrolled > room - 2) _scrolled = at - room + 2;
  else if (at < _scrolled) _scrolled = at;
  _scrolled = std::clamp(_scrolled, 0.0, std::max(0.0, all - room + 2));
}

void TextBox::on_press(Vector2 at) {
  if (ui() && _blink < 0.35 && _caret == character_at(at) && _caret == _anchor && focused()) {
    _anchor = word_before(_caret); // twice in the same place chooses the word
    _caret = word_after(_caret);
    while (_caret > _anchor && !in_a_word((*_text)[_caret - 1])) --_caret;
    return;
  }
  move(character_at(at), false);
}

void TextBox::on_drag(Vector2 at) {
  if (const std::size_t to = character_at(at); to != _caret && _anchor != _caret) move(to, true);
  else if (_anchor == _caret && to != _caret) move(to, true);
}

bool TextBox::on_keys(const Input& input) {
  const bool shift = input.shift(), ctrl = input.ctrl() && !input.alt();
  stay_inside();
  const auto [from, to] = std::minmax(_caret, _anchor);
  const bool chosen = from != to;

  if (input.pressed(Key::Escape)) {
    ui()->focus(nullptr);
    return true;
  }
  if (input.pressed(Key::Tab)) return false; // on to the next component
  if (input.pressed(Key::Enter) || input.pressed(Key::PadEnter)) {
    if (const auto what = _on_enter) what();
    return true;
  }
  if (input.repeated(Key::Left))
    move(chosen && !shift && !ctrl ? from : ctrl ? word_before(_caret) : character_before(*_text, _caret), shift);
  if (input.repeated(Key::Right))
    move(chosen && !shift && !ctrl ? to : ctrl ? word_after(_caret) : character_after(*_text, _caret), shift);
  if (input.pressed(Key::Home) || input.pressed(Key::Up)) move(0, shift);
  if (input.pressed(Key::End) || input.pressed(Key::Down)) move(_text->size(), shift);

  const bool back = input.repeated(Key::Backspace), ahead = input.repeated(Key::Delete);
  if (back || ahead) {
    if (!chosen) {
      _anchor = back ? (ctrl ? word_before(_caret) : character_before(*_text, _caret))
                     : (ctrl ? word_after(_caret) : character_after(*_text, _caret));
    }
    if (_anchor != _caret) {
      erase_chosen();
      changed();
    }
  }
  if (ctrl) {
    if (input.pressed(Key::A)) select_all();
    if (chosen && _caret != _anchor && (input.pressed(Key::C) || input.pressed(Key::X))) {
      const auto [first, last] = std::minmax(_caret, _anchor);
      ui()->copy(_text->substr(first, last - first));
      if (input.pressed(Key::X)) {
        erase_chosen();
        changed();
      }
    }
  }
  if (!input.typed().empty()) type(input.typed());
  if (!input.pasted().empty()) type(input.pasted());
  return true;
}

void TextBox::draw(Graphics& g) {
  const Theme& t = theme();
  g.fill_rectangle(box(), t.raised, t.rounded * 0.75);
  g.draw_rectangle(box(), focused() ? t.accent : hovered() ? t.faint : t.line, focused() ? 2 : 1,
                   t.rounded * 0.75);
  const Rectangle in = inside();
  const auto only = g.clipped(in.grown(2));
  const double size = size_now(), tall = font()->line_height(size);
  const double y = in.center().y - tall / 2;
  if (_text->empty() && !focused()) {
    g.draw_text(_hint, {in.x, y}, size, t.faint);
    return;
  }
  const auto at = [&](std::size_t i) {
    return in.x - _scrolled + font()->width(std::string_view(*_text).substr(0, i), size);
  };
  const std::size_t caret = std::min(_caret, _text->size()), anchor = std::min(_anchor, _text->size());
  if (focused() && caret != anchor) {
    const double a = at(std::min(caret, anchor)), b = at(std::max(caret, anchor));
    g.fill_rectangle({a, y, b - a, tall}, t.accent.faded(0.45), 2);
  }
  g.draw_text(*_text, {in.x - _scrolled, y}, size, t.text);
  if (focused() && std::fmod(_blink, 1.06) < 0.53)
    g.fill_rectangle({std::round(at(caret)), y, 2, tall}, t.text);
}

// ---- drop down ----

void DropDown::refresh() {
  Component::refresh();
  if (shown()) _now = _choices.get();
  if (!focused()) _open = false;
  // The list is the game's to change, also while it is open.
  _over = std::min(_over, int(_now.size()) - 1);
  _first = std::clamp(_first, 0, std::max(0, int(_now.size()) - shown_rows()));
}

std::string DropDown::words() const {
  const int i = _get();
  return i >= 0 && i < int(_now.size()) ? _now[std::size_t(i)] : std::string{};
}

double DropDown::fit_width(double) {
  double out = 60;
  for (const std::string& c : _now) out = std::max(out, font()->width(c, theme().text_size));
  return out + 24;
}
double DropDown::fit_height(double) { return font()->line_height(theme().text_size); }
double DropDown::row_height() const { return std::round(font()->line_height(theme().text_size) + 12); }

DropDown::Room DropDown::room() const {
  const int most = std::min(8, int(_now.size()));
  const double under = (ui() ? ui()->size().y : 1e9) - box().bottom() - 4, over = box().y - 4;
  const auto fit = [&](double room) { return int(std::floor((room - 8) / row_height())); };
  const bool below = fit(under) >= most || (fit(over) < most && under >= over);
  return {below, std::min(most, std::max(1, fit(below ? under : over)))};
}

int DropDown::shown_rows() const { return room().rows; }

void DropDown::go_to(int row) {
  const int shown = shown_rows();
  _first = std::clamp(row - std::min(3, shown / 2), 0, std::max(0, int(_now.size()) - shown));
}

Rectangle DropDown::popup() const {
  if (!_open || _now.empty()) return {};
  const Room r = room();
  const double tall = row_height() * r.rows + 8;
  const Rectangle& b = box();
  return {b.x, r.below ? b.bottom() + 4 : b.y - 4 - tall, b.width, tall};
}

int DropDown::row_at(Vector2 at) const {
  const Rectangle p = popup();
  if (!p.contains(at)) return -1;
  const int row = _first + int((at.y - p.y - 4) / row_height());
  return row >= 0 && row < int(_now.size()) ? row : -1;
}

void DropDown::choose(int i) {
  if (i < 0 || i >= int(_now.size()) || i == _get()) return;
  _set(i);
  if (_on_change) _on_change(i);
}

void DropDown::on_press(Vector2 at) {
  _opened_now = false;
  if (popup().contains(at)) {
    _over = row_at(at);
  } else {
    _opened_now = !_open;
    _open = !_open;
    _over = _get();
    go_to(_over);
  }
}

void DropDown::on_drag(Vector2 at) {
  if (const int row = row_at(at); row >= 0) _over = row, _opened_now = false;
}

// Press, slide to a row and let go picks it, and so does a click on the box and then on a row.
void DropDown::on_release(Vector2 at) {
  if (const int row = row_at(at); row >= 0) {
    choose(row);
    _open = false;
  } else if (!box().contains(at)) {
    _open = false;
  }
}

bool DropDown::on_wheel(Vector2 by) {
  if (!_open) return false;
  _first = std::clamp(_first - int(std::round(by.y)), 0, std::max(0, int(_now.size()) - shown_rows()));
  return true;
}

bool DropDown::on_keys(const Input& input) {
  const bool enter = input.pressed(Key::Enter) || input.pressed(Key::Space) || input.pressed(Key::PadEnter);
  if (!_open) {
    if (!enter) return false;
    _open = true;
    _over = std::max(0, _get());
    go_to(_over);
    return true;
  }
  const int by = int(input.repeated(Key::Down)) - int(input.repeated(Key::Up));
  if (by && !_now.empty()) {
    _over = std::clamp(_over + by, 0, int(_now.size()) - 1);
    _first = std::clamp(_first, _over - shown_rows() + 1, _over);
  }
  if (enter) choose(_over);
  if (enter || input.pressed(Key::Escape) || input.pressed(Key::Tab)) _open = false;
  return true;
}

void DropDown::draw(Graphics& g) {
  const Theme& t = theme();
  g.fill_rectangle(box(), t.raised.mixed(t.text, hovered() ? 0.07 : 0), t.rounded * 0.75);
  g.draw_rectangle(box(), _open ? t.accent : t.line, 1, t.rounded * 0.75);
  const Rectangle in = inside();
  {
    const auto only = g.clipped({in.x, in.y, in.width - 20, in.height});
    g.draw_text(words(), {in.x, in.y}, t.text_size, t.text);
  }
  const Vector2 a{in.right() - 7, in.center().y};
  g.draw_path({a + Vector2{-5, -2.5}, a + Vector2{0, 2.5}, a + Vector2{5, -2.5}}, t.faint, 2);
}

void DropDown::draw_popup(Graphics& g) {
  const Theme& t = theme();
  const Rectangle p = popup();
  // The box may have moved since the list was read, and more rows may fit where it is now.
  _first = std::clamp(_first, 0, std::max(0, int(_now.size()) - shown_rows()));
  g.fill_shadow(p.moved({0, 5}), colors::black.faded(0.4), 18, t.rounded);
  g.fill_rectangle(p, t.panel, t.rounded * 0.75);
  g.draw_rectangle(p, t.line, 1, t.rounded * 0.75);
  // Only a mouse that moves chooses, so one left lying there does not fight the arrow keys.
  if (const int under = row_at(ui()->mouse()); under >= 0 && ui()->mouse() != _mouse_was) _over = under;
  _mouse_was = ui()->mouse();
  const double tall = row_height();
  const int chosen = _get();
  for (int i = 0; i < shown_rows(); ++i) {
    const int at = _first + i;
    const Rectangle row{p.x + 4, p.y + 4 + i * tall, p.width - 8, tall};
    if (at == _over) g.fill_rectangle(row, t.raised, t.rounded * 0.5);
    g.draw_text(_now[std::size_t(at)], row.moved({8, 0}), t.text_size,
                at == chosen ? t.accent : t.text, Align::Start);
  }
  if (int(_now.size()) > shown_rows()) {
    const double length = p.height - 8, all = double(_now.size());
    g.fill_rectangle({p.right() - 7, p.y + 4 + length * _first / all, 3, length * shown_rows() / all},
                     t.faint.faded(0.6), 2);
  }
}

/// A fold's heading: a triangle, pointing down while it is open, and its words; pressed, it opens
/// or closes.
class FoldHead : public Component {
public:
  FoldHead(Words title, bool* open) : _title(std::move(title)), _open(open) { size(fill(), 26); }
  std::string words() const override { return _now; }

protected:
  bool covers() const override { return true; }
  bool takes_focus() const override { return true; }
  Cursor cursor(Vector2) const override { return Cursor::Hand; }
  void refresh() override {
    Component::refresh();
    if (shown()) _now = _title.get();
  }
  void on_clicked() override { *_open = !*_open; }
  void draw(Graphics& g) override {
    const Theme& t = theme();
    const Rectangle& b = box();
    g.fill_rectangle(b, hovered() ? t.raised : t.panel, 4);
    const double x = b.x + 8, y = b.y + b.height / 2;
    if (*_open) g.fill_shape({{x - 4, y - 2}, {x + 4, y - 2}, {x, y + 3}}, t.faint);
    else g.fill_shape({{x - 2, y - 4}, {x + 3, y}, {x - 2, y + 4}}, t.faint);
    g.draw_text(_now, {b.x + 18, b.y + 5}, 14, t.text);
  }

private:
  Words _title;
  bool* _open;
  std::string _now;
};

Fold::Fold(Words title, bool* open) {
  vertical().spacing(4).width(fill());
  add<FoldHead>(std::move(title), open);
  _inside = &add<Layout>();
  _inside->vertical().spacing(6).padding({18, 2, 4, 6}).width(fill())
      .shown_when(Live<bool>([open] { return *open; }));
}

} // namespace zen
