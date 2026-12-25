#pragma once

// The components a screen is made of.

#include <zengine/ui/layout.hpp>

#include <algorithm>
#include <cmath>
#include <concepts>
#include <type_traits>

namespace zen {

/// Words. `Text("Score: {}", &score)` always says what the score is now.
class Text : public Component {
public:
  Text() = default;
  explicit Text(Words words) : _words(std::move(words)) {}
  template <class... Args>
    requires(sizeof...(Args) > 0)
  explicit Text(std::string sentence, Args... values)
      : _words(live_text(std::move(sentence), std::move(values)...)) {}

  template <class Self> Self& text(this Self& self, Words words) { return me(self)._words = std::move(words), self; }
  template <class Self> Self& text_size(this Self& self, double size) { return me(self)._size = size, self; }
  template <class Self> Self& color(this Self& self, Live<Color> c) {
    return me(self)._color = std::move(c), me(self)._colored = true, self;
  }
  /// In the theme's fainter colour.
  template <class Self> Self& faint(this Self& self) { return me(self)._faint = true, self; }
  /// The colour its words were drawn in, as of the last time live values were read.
  Color color_now() const { return _color_now; }
  /// Where each line sits when the component is wider than its words.
  template <class Self> Self& text_align(this Self& self, Align a) { return me(self)._text_align = a, self; }
  /// A .ttf from the game's assets, or one of the machine's own fonts ("machine:Consolas").
  template <class Self> Self& font(this Self& self, std::string name) { return me(self)._font = std::move(name), self; }
  /// Turned on, its words can be chosen with the mouse, or all of them with Ctrl+A, and copied with
  /// Ctrl+C. It is off until asked, so that words take no click from what is under them, and inside
  /// something that is clicked (a card with on_click) it stays off and leaves the click to that.
  template <class Self> Self& selectable(this Self& self, bool on) {
    return me(self)._selectable = on, self;
  }

  std::string words() const override { return _now; }
  /// The words chosen now; empty when none are.
  std::string chosen() const;
  /// Choose words by where they are in its text, as bytes; for a test, and for a game.
  void choose(std::size_t from, std::size_t to);

protected:
  double fit_width(double widest) override;
  double fit_height(double width) override;
  void draw(Graphics& g) override;
  bool covers() const override { return selecting() || Component::covers(); }
  bool focus_on_click() const override { return selecting(); }
  void on_press(Vector2 at) override;
  void on_drag(Vector2 at) override;
  bool on_keys(const Input& input) override;
  Cursor cursor(Vector2 at) const override {
    return selecting() ? Cursor::Words : Component::cursor(at);
  }

private:
  static Text& me(Text& t) { return t; }
  void refresh() override;
  double size_now() const { return _size > 0 ? _size : theme().text_size; }
  /// Whether a press here chooses words: it is selectable, and nothing around it is clicked.
  bool selecting() const;
  /// Its lines as drawn, each a view into its words, with the top of the first and each's height.
  struct Laid {
    std::vector<std::string_view> lines;
    double top = 0, tall = 0;
  };
  Laid laid() const;
  double line_x(std::string_view line) const;
  std::size_t index_at(Vector2 at) const;

  bool _selectable = false;
  std::size_t _from = 0, _to = 0; ///< what is chosen, in bytes of its words

  Words _words;
  std::string _now;
  double _size = 0;
  Live<Color> _color{colors::white};
  bool _colored = false, _faint = false;
  Color _color_now;
  Align _text_align = Align::Start;
  std::string _font;
};

/// Words that do something when clicked: give it an `on_click`.
class Button : public Component {
public:
  Button() : Button(Words{}) {}
  explicit Button(Words words) : _words(std::move(words)) { padding({18, 9}); }
  template <class... Args>
    requires(sizeof...(Args) > 0)
  explicit Button(std::string sentence, Args... values)
      : Button(live_text(std::move(sentence), std::move(values)...)) {}

  template <class Self> Self& text(this Self& self, Words words) { return me(self)._words = std::move(words), self; }
  template <class Self> Self& text_size(this Self& self, double size) { return me(self)._size = size, self; }
  template <class Self> Self& text_align(this Self& self, Align a) { return me(self)._text_align = a, self; }
  template <class Self> Self& color(this Self& self, Live<Color> c) {
    return me(self)._color = std::move(c), me(self)._style = Style::Colored, self;
  }
  /// In the accent colour: the one a person most likely wants.
  template <class Self> Self& primary(this Self& self) { return me(self)._style = Style::Primary, self; }
  /// Only its words, until the mouse is on it.
  template <class Self> Self& quiet(this Self& self) { return me(self)._style = Style::Quiet, self; }
  /// Its fill, as drawn when it is neither under the mouse nor pressed: its own colour, the theme's
  /// accent when it is primary or chosen, else the theme's raised.
  Color color_now() const;
  /// Shown as chosen while this is true.
  template <class Self> Self& chosen_when(this Self& self, Live<bool> when) { return me(self)._chosen = std::move(when), self; }

  std::string words() const override { return _now; }

protected:
  double fit_width(double widest) override;
  double fit_height(double width) override;
  void update(double dt) override;
  void draw(Graphics& g) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return true; }
  Cursor cursor(Vector2) const override { return Cursor::Hand; }

private:
  static Button& me(Button& b) { return b; }
  void refresh() override;
  double size_now() const { return _size > 0 ? _size : theme().text_size; }
  enum class Style { Plain, Primary, Quiet, Colored };

  Words _words;
  std::string _now;
  double _size = 0;
  Align _text_align = Align::Center;
  Style _style = Style::Plain;
  Live<Color> _color{colors::gray};
  Color _color_now;
  Live<bool> _chosen{false};
  bool _chosen_now = false;
  double _warm = 0, _down = 0; ///< how far it has faded to its hovered and held looks
};

/// A box to tick. It shows the bool it was given and changes it when clicked.
class CheckBox : public Component {
public:
  CheckBox(Words label, bool* value) : _label(std::move(label)), _value(value) {}
  template <class Self> Self& on_change(this Self& self, std::function<void(bool)> what) {
    return static_cast<CheckBox&>(self)._on_change = std::move(what), self;
  }
  std::string words() const override { return _now; }

protected:
  double fit_width(double widest) override;
  double fit_height(double width) override;
  void update(double dt) override;
  void draw(Graphics& g) override;
  void on_clicked() override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return true; }
  Cursor cursor(Vector2) const override { return Cursor::Hand; }

private:
  void refresh() override;
  Words _label;
  std::string _now;
  bool* _value;
  std::function<void(bool)> _on_change;
  double _filled = 0;
};

/// A number chosen by dragging, or with the left and right arrows while it has the keyboard. It
/// shows the number it was given and changes it when moved; a whole number moves by ones.
class Slider : public Component {
public:
  template <class N>
    requires std::is_arithmetic_v<N>
  Slider(N* value, double low, double high)
      : _get([value] { return double(*value); }),
        _set([value](double v) {
          if constexpr (std::integral<N>) {
            *value = N(std::llround(v));
          } else {
            *value = N(v);
          }
        }),
        _low(low), _high(high), _step(std::integral<N> ? 1 : 0) {
    width(220);
  }
  /// For a number that is not simply a variable somewhere.
  Slider(std::function<double()> get, std::function<void(double)> set, double low, double high)
      : _get(std::move(get)), _set(std::move(set)), _low(low), _high(high) {
    width(220);
  }

  /// Only multiples of this, counted from the low end: from 0 to 10 by 4 it stops at 0, 4 and 8.
  template <class Self> Self& step(this Self& self, double by) { return static_cast<Slider&>(self)._step = by, self; }
  template <class Self> Self& on_change(this Self& self, std::function<void(double)> what) {
    return static_cast<Slider&>(self)._on_change = std::move(what), self;
  }

protected:
  double fit_width(double) override { return 160; }
  double fit_height(double) override { return 26; }
  void update(double dt) override;
  void draw(Graphics& g) override;
  void on_press(Vector2 at) override { set_from(at); }
  void on_drag(Vector2 at) override { set_from(at); }
  bool on_keys(const Input& input) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return true; }
  Cursor cursor(Vector2) const override { return Cursor::Hand; }

private:
  void set_from(Vector2 at);
  void set(double v);
  std::function<double()> _get;
  std::function<void(double)> _set;
  std::function<void(double)> _on_change;
  double _low, _high, _step = 0, _warm = 0;
};

/// How full something is, from 0 to 1.
class Bar : public Component {
public:
  explicit Bar(Live<double> amount) : _amount(std::move(amount)) { width(160).height(12); }
  template <class Self> Self& color(this Self& self, Live<Color> c) {
    return static_cast<Bar&>(self)._color = std::move(c), static_cast<Bar&>(self)._colored = true, self;
  }
  /// Standing up, and filling from the bottom.
  template <class Self> Self& upright(this Self& self) { return static_cast<Bar&>(self)._upright = true, self; }
  Color color_now() const { return _color_now; }

protected:
  void draw(Graphics& g) override;

private:
  void refresh() override;
  Live<double> _amount;
  double _now = 0;
  Live<Color> _color{colors::white};
  Color _color_now;
  bool _colored = false, _upright = false;
};

/// A .png from the game's assets, as big as it is unless told otherwise. Given only a width or only
/// a height, the other follows and the picture keeps its shape; given both, it is stretched over
/// them.
class Image : public Component {
public:
  explicit Image(Words file) : _file(std::move(file)) {}
  template <class Self> Self& tint(this Self& self, Live<Color> c) { return static_cast<Image&>(self)._tint = std::move(c), self; }
  Color tint_now() const { return _tint_now; }

protected:
  double fit_width(double widest) override;
  double fit_height(double width) override;
  void draw(Graphics& g) override;

private:
  void refresh() override;
  Words _file;
  std::string _now;
  Live<Color> _tint{colors::white};
  Color _tint_now = colors::white;
};

/// A place to draw in. The function is given the Graphics and the box to fill.
class Canvas : public Component {
public:
  explicit Canvas(std::function<void(Graphics&, Rectangle)> how) : _how(std::move(how)) {}

protected:
  void draw(Graphics& g) override {
    if (_how) _how(g, inside());
  }

private:
  std::function<void(Graphics&, Rectangle)> _how;
};

/// Empty room. `add<Space>().height(fill())` pushes what comes after it to the end.
class Space : public Component {};

/// A thin line between things.
class Divider : public Component {
public:
  Divider() { width(fill()).height(1); }

protected:
  void draw(Graphics& g) override { g.fill_rectangle(box(), theme().line); }
};

/// One row for each thing in a list, however many there are by now.
///
///   shop.add<Repeat>([this] { return upgrades.size(); }, [this](Layout& row, int i) {
///     row.horizontal().spacing(8);
///     row.add<Text>([this, i] { return upgrades[i].name; });
///   });
///
/// Rows are made when the list grows and taken out when it shrinks. A row is told its place in
/// the list and not which thing is there, so it should look the thing up each time, as above.
///
/// So there is always one row for each place in the list, in order. A row that is taken out, by
/// itself or by `clear`, is built again where it was in the next picture, while the list still has
/// its place: a row whose button erases its thing may call `row.remove()` or leave it, and it is
/// the last place that goes. What else is added to a Repeat is not a row, and stays until it is
/// taken out.
class Repeat : public Layout {
public:
  Repeat(Live<int> how_many, std::function<void(Layout& row, int index)> build)
      : _how_many(std::move(how_many)), _build(std::move(build)) {}

private:
  void fit_rows() override;
  std::unique_ptr<Component> release(Component& child) override;
  Live<int> _how_many;
  std::function<void(Layout&, int)> _build;
  std::vector<Component*> _rows; ///< by place; null for one that was taken out since
};

/// A group of parts under a heading that folds them away: click the heading (a triangle and its
/// words) to show or hide what is in it. Tab stops at the heading, and Enter or Space clicks it.
/// `open` points at a member of the state, which keeps it or not as it likes.
///
///   auto& keeps = side.add<Fold>("What it keeps", &keeps_open).inside();
///   keeps.add<Text>(...);
class Fold : public Layout {
public:
  Fold(Words title, bool* open);
  /// Where its parts go.
  Layout& inside() { return *_inside; }

private:
  Layout* _inside = nullptr;
};

/// One line of text a person can change. It shows the string it was given and writes to it. While
/// it has the keyboard it uses every key but Tab, and Escape lets go of it.
class TextBox : public Component {
public:
  explicit TextBox(std::string* text) : _text(text) { width(240).padding({10, 8}); }

  /// What it says, faintly, while it is empty.
  template <class Self> Self& hint(this Self& self, std::string words) { return me(self)._hint = std::move(words), self; }
  template <class Self> Self& text_size(this Self& self, double size) { return me(self)._size = size, self; }
  /// No more than this many characters.
  template <class Self> Self& at_most(this Self& self, int characters) { return me(self)._most = characters, self; }
  /// Only these characters may be typed or pasted.
  template <class Self> Self& only(this Self& self, std::string characters) { return me(self)._only = std::move(characters), self; }
  template <class Self> Self& on_change(this Self& self, std::function<void()> what) { return me(self)._on_change = std::move(what), self; }
  template <class Self> Self& on_enter(this Self& self, std::function<void()> what) { return me(self)._on_enter = std::move(what), self; }

  std::string words() const override { return *_text; }
  void select_all();

protected:
  double fit_width(double) override { return 200; }
  double fit_height(double) override;
  void update(double dt) override;
  void draw(Graphics& g) override;
  void on_press(Vector2 at) override;
  void on_drag(Vector2 at) override;
  bool on_keys(const Input& input) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return true; }
  bool focus_on_click() const override { return true; }
  bool takes_words() const override { return true; }
  Cursor cursor(Vector2) const override { return Cursor::Words; }
  void keep(Keeper& k) override { k("caret", _caret), k("anchor", _anchor); }

private:
  static TextBox& me(TextBox& t) { return t; }
  double size_now() const { return _size > 0 ? _size : theme().text_size; }
  std::size_t character_at(Vector2 at) const;
  void type(std::string_view words);
  void erase_chosen();
  void changed();
  /// Keep the caret and the anchor within the words, and between two characters.
  void stay_inside();
  void move(std::size_t to, bool choosing);
  std::size_t word_before(std::size_t at) const;
  std::size_t word_after(std::size_t at) const;

  std::string* _text;
  std::string _hint, _only;
  double _size = 0;
  int _most = 0;
  std::function<void()> _on_change, _on_enter;
  // The words between the caret and the anchor are the chosen ones.
  std::size_t _caret = 0, _anchor = 0;
  double _blink = 0, _scrolled = 0;
};

using Choices = std::vector<std::string>;

/// One of several things. It shows the choice it was given and changes it when one is picked:
/// `add<DropDown>(Choices{"Easy", "Hard"}, &difficulty)`.
class DropDown : public Component {
public:
  /// `chosen` is the place in `choices` of the one picked.
  DropDown(Live<Choices> choices, int* chosen)
      : _choices(std::move(choices)), _get([chosen] { return *chosen; }),
        _set([chosen](int i) { *chosen = i; }) { width(220).padding({12, 9}); }
  /// `chosen` is the words of the one picked.
  DropDown(Choices choices, std::string* chosen)
      : _choices(choices),
        _get([choices, chosen] {
          const auto at = std::find(choices.begin(), choices.end(), *chosen);
          return at == choices.end() ? -1 : int(at - choices.begin());
        }),
        _set([choices, chosen](int i) { *chosen = choices[std::size_t(i)]; }) {
    width(220).padding({12, 9});
  }
  /// For a choice that is not simply a variable somewhere.
  DropDown(Live<Choices> choices, std::function<int()> get, std::function<void(int)> set)
      : _choices(std::move(choices)), _get(std::move(get)), _set(std::move(set)) {
    width(220).padding({12, 9});
  }
  template <class Self> Self& on_change(this Self& self, std::function<void(int)> what) {
    return static_cast<DropDown&>(self)._on_change = std::move(what), self;
  }
  std::string words() const override;

protected:
  double fit_width(double widest) override;
  double fit_height(double width) override;
  void draw(Graphics& g) override;
  void on_press(Vector2 at) override;
  void on_drag(Vector2 at) override;
  void on_release(Vector2 at) override;
  bool on_wheel(Vector2 by) override;
  bool on_keys(const Input& input) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return true; }
  bool focus_on_click() const override { return true; }
  Cursor cursor(Vector2) const override { return Cursor::Hand; }
  Rectangle popup() const override;
  void draw_popup(Graphics& g) override;

private:
  void refresh() override;
  void choose(int i);
  double row_height() const;
  /// Where the open list goes and how many rows of it are seen at once: 8, or as many as there is
  /// room for on the side with the most of it.
  struct Room {
    bool below = true;
    int rows = 0;
  };
  Room room() const;
  int shown_rows() const;
  /// Have this row among those that are seen.
  void go_to(int row);
  int row_at(Vector2 at) const;
  Live<Choices> _choices;
  Choices _now;
  std::function<int()> _get;
  std::function<void(int)> _set;
  std::function<void(int)> _on_change;
  bool _open = false, _opened_now = false;
  int _over = -1, _first = 0;
  Vector2 _mouse_was;
};

} // namespace zen
