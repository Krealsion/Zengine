#pragma once

// A component is a box on the screen that can be laid out, drawn and clicked. Everything here can
// be said of any of them, and each call hands the component back, so a screen reads as a list of
// what is on it:
//
//   root.add<Button>("Play").width(220).on_click([this] { push<Play>(); });
//
// To make one of your own, derive from Component and override draw. Override fit_width and
// fit_height when it knows how big it wants to be.

#include <zengine/graphics.hpp>
#include <zengine/input.hpp>
#include <zengine/live.hpp>
#include <zengine/ui/theme.hpp>

#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace zen {

class Component;
class Layout;
class Interface;

/// How wide or how tall. A plain number is pixels.
struct Size {
  enum class Kind { Fit, Pixels, Percent, Fill };
  Kind kind = Kind::Fit;
  double amount = 0;
  double plus = 0;

  constexpr Size() = default;
  constexpr Size(double pixels) : kind(Kind::Pixels), amount(pixels) {}
  constexpr Size(int pixels) : Size(double(pixels)) {}
  constexpr Size(Kind k, double a) : kind(k), amount(a) {}

  /// `percent(50) - 20`: that much, and then some pixels more or fewer.
  constexpr Size operator+(double pixels) const {
    Size s = *this;
    (kind == Kind::Pixels ? s.amount : s.plus) += pixels;
    return s;
  }
  constexpr Size operator-(double pixels) const { return *this + -pixels; }
};

/// As big as what is in it. What every component is until told otherwise.
constexpr Size fit() { return {}; }
/// All the room that is left, shared with others that fill: `fill(2)` takes twice what `fill()`
/// does.
constexpr Size fill(double share = 1) { return {Size::Kind::Fill, share}; }
/// Part of the parent's room, in hundredths: `percent(50)` is half of it.
constexpr Size percent(double of_parent) { return {Size::Kind::Percent, of_parent}; }

/// Room on each side.
struct Sides {
  double left = 0, top = 0, right = 0, bottom = 0;
  constexpr Sides() = default;
  constexpr Sides(double all) : Sides(all, all) {}
  constexpr Sides(double across, double down) : Sides(across, down, across, down) {}
  constexpr Sides(double l, double t, double r, double b) : left(l), top(t), right(r), bottom(b) {}
  constexpr double across() const { return left + right; }
  constexpr double down() const { return top + bottom; }
};

/// One thing a context menu offers: its words, what choosing it does, and whether it can be
/// chosen now. `line_before` draws a thin line above it, to set it apart from those before.
struct MenuItem {
  std::string words;
  std::function<void()> act;
  bool enabled = true;
  bool line_before = false;
};

/// A spot in a box to pin something to.
enum class Spot {
  TopLeft, Top, TopRight,
  Left, Middle, Right,
  BottomLeft, Bottom, BottomRight,
};

enum class Cursor : std::int64_t { Arrow, Hand, Words, Cross, Across, Down, Hidden };

/// A range of the space a component's parent has for it (the parent's box inside its padding; the
/// window, for the root): from each `from` up to, and not including, each `to`.
struct Range {
  double from_width = 0, to_width = std::numeric_limits<double>::infinity();
  double from_height = 0, to_height = std::numeric_limits<double>::infinity();
  constexpr bool holds(Vector2 space) const {
    return space.x >= from_width && space.x < to_width && space.y >= from_height &&
           space.y < to_height;
  }
};

/// How a layout puts what is in it in order.
enum class Arrangement { Column, Row, Grid, Stack, Wrap, WrapDown };

/// What a component looks like while a range holds. What is given replaces what it was; what is
/// not is left as it is. When the range no longer holds, all of it goes back.
struct RangeLook {
  std::optional<Size> width, height;
  std::optional<double> min_width, max_width, min_height, max_height;
  std::optional<Sides> margin, padding;
  /// Where it is: pinned to a spot of the parent's box, `offset` from it; or in the parent's row or
  /// column again (`in_flow`); and where it sits across that row or column.
  std::optional<Spot> pin;
  std::optional<Vector2> offset;
  bool in_flow = false;
  std::optional<Align> align_self;
  /// Hidden while the look holds (`false`), or shown again over a look before it (`true`).
  std::optional<bool> shown;
  // A layout's arrangement; nothing to anything else.
  std::optional<Arrangement> arrangement;
  std::optional<int> columns;
  std::optional<double> spacing;
  std::optional<Align> align, gather;
};

class Component {
public:
  Component() = default;
  virtual ~Component();
  Component(const Component&) = delete;
  Component& operator=(const Component&) = delete;

  // ---- how big ----
  template <class Self> Self& width(this Self& self, Size s) { return base(self)._width = s, self; }
  template <class Self> Self& height(this Self& self, Size s) { return base(self)._height = s, self; }
  template <class Self> Self& size(this Self& self, Size w, Size h) {
    return base(self)._width = w, base(self)._height = h, self;
  }
  template <class Self> Self& min_width(this Self& self, double p) { return base(self)._least.x = p, self; }
  template <class Self> Self& max_width(this Self& self, double p) { return base(self)._most.x = p, self; }
  template <class Self> Self& min_height(this Self& self, double p) { return base(self)._least.y = p, self; }
  template <class Self> Self& max_height(this Self& self, double p) { return base(self)._most.y = p, self; }

  // ---- where ----
  /// Room kept clear around it.
  template <class Self> Self& margin(this Self& self, Sides s) { return base(self)._margin = s, self; }
  /// Room kept clear inside it.
  template <class Self> Self& padding(this Self& self, Sides s) { return base(self)._padding = s, self; }
  /// Out of its parent's row or column, and held to a spot in the parent's box.
  template <class Self> Self& pin(this Self& self, Spot spot, Vector2 offset = {}) {
    return base(self)._pinned = true, base(self)._spot = spot, base(self)._offset = offset, self;
  }
  /// Out of its parent's row or column, with its corner exactly here in the parent's box.
  template <class Self> Self& at(this Self& self, Vector2 corner) {
    return self.pin(Spot::TopLeft, corner);
  }
  /// Where it sits across its parent's row or column, whatever the parent says of the others.
  template <class Self> Self& align_self(this Self& self, Align a) {
    return base(self)._align = a, base(self)._aligned = true, self;
  }
  /// Moved from where it was laid out, without moving anything else: for a component that shakes or
  /// slides in.
  template <class Self> Self& nudge(this Self& self, Live<Vector2> by) {
    return base(self)._nudge = std::move(by), self;
  }

  // ---- how it looks ----
  template <class Self> Self& background(this Self& self, Live<Color> c) {
    return base(self)._background = std::move(c), self;
  }
  template <class Self> Self& border(this Self& self, Live<Color> c, double thickness = 1) {
    return base(self)._border = std::move(c), base(self)._border_thickness = thickness, self;
  }
  /// A pattern over its background: lines, dots, checks (zengine/shade.hpp).
  template <class Self> Self& pattern(this Self& self, Pattern p) {
    return base(self)._pattern = std::make_unique<Pattern>(std::move(p)), self;
  }
  /// A shader over its background: formulas worked out for each pixel (zengine/shade.hpp).
  template <class Self> Self& shader(this Self& self, std::string source) {
    return base(self)._shader = std::move(source), self;
  }
  template <class Self> Self& rounded(this Self& self, double radius) {
    return base(self)._rounded = radius, self;
  }
  template <class Self> Self& shadow(this Self& self, double soft = 16, double solid = 0.35) {
    return base(self)._shadow = soft, base(self)._shadow_solid = solid, self;
  }
  /// A theme of its own, for it and all inside it: the theme above it as `change` leaves it, worked
  /// out each time live values are read again. Buttons, panels and words are drawn by the theme's
  /// names, so `box.retheme([](Theme& t) { t.raised = colors::teal; })` gives every button in the
  /// box another fill, as CSS custom properties pass down.
  template <class Self> Self& retheme(this Self& self, std::function<void(Theme&)> change) {
    return base(self)._retheme = std::move(change), self;
  }
  /// How solid it and all in it are: 0 cannot be seen, 1 is as usual.
  template <class Self> Self& faded(this Self& self, Live<double> solid) {
    return base(self)._solid = std::move(solid), self;
  }

  // ---- when, and what it does ----
  /// Only there while this is true. While it is not, it takes no room.
  template <class Self> Self& shown_when(this Self& self, Live<bool> when) {
    return base(self)._shown_when = std::move(when), self;
  }
  /// Only usable while this is true. While it is not, it is drawn faint.
  template <class Self> Self& enabled_when(this Self& self, Live<bool> when) {
    return base(self)._enabled_when = std::move(when), self;
  }
  template <class Self> Self& on_click(this Self& self, std::function<void()> what) {
    return base(self)._on_click = std::move(what), self;
  }
  /// Two clicks on it, or on something in it, close together. Each click still does what it does.
  template <class Self> Self& on_double_click(this Self& self, std::function<void()> what) {
    return base(self)._on_double = std::move(what), self;
  }
  /// The right button pressed on it, or on something in it with no context of its own: what can
  /// be done with it, from where it was pressed.
  template <class Self> Self& on_context(this Self& self, std::function<void(Vector2)> what) {
    return base(self)._on_context = std::move(what), self;
  }
  /// The right button pressed on it opens a menu of what `items(at)` says can be done from where
  /// it was pressed; worked out then, so it can offer what fits that spot. It closes when one is
  /// chosen, on a press outside it, or on Escape; the arrow keys and Enter work in it.
  template <class Self>
  Self& context_menu(this Self& self, std::function<std::vector<MenuItem>(Vector2 at)> items) {
    Component* me = &base(self);
    return base(self)._on_context = [me, items = std::move(items)](Vector2 at) {
      me->open_menu(items(at), at);
    }, self;
  }
  /// What a right click on any part inside it offers as well: under that part's own menu, or as a
  /// menu of its own where the part is in nothing that has one. `items(part, at)` is asked then,
  /// with the part that was pressed.
  template <class Self>
  Self& offer_inside(this Self& self, std::function<std::vector<MenuItem>(Component& part, Vector2 at)> items) {
    return base(self)._offer_inside = std::move(items), self;
  }
  /// A context menu of `items` at `at` (the window's), opened now: from a menu's own item, say, to
  /// offer what comes next in its place.
  void open_menu(std::vector<MenuItem> items, Vector2 at);
  /// A card shown when the mouse rests on it, built by `build` each time it appears: a tooltip
  /// that can be more than words (a title, numbers, colours, a picture).
  template <class Self> Self& hover_card(this Self& self, std::function<void(Layout& card)> build) {
    return base(self)._card = std::move(build), self;
  }
  /// This key does what a click does, while the component is shown and enabled and no component
  /// with the keyboard uses the key first.
  template <class Self> Self& key(this Self& self, Key k) { return base(self)._key = k, self; }
  /// Words that appear when the mouse rests on it. Any component can have them, also one that
  /// covers nothing, such as words or a picture: a click there still goes to what is behind it.
  template <class Self> Self& tooltip(this Self& self, Words words) {
    return base(self)._tooltip = std::make_unique<Words>(std::move(words)), self;
  }
  // ---- at each size ----
  /// While the space its parent has for it is in `range`, it looks as `look` says. Ranges are
  /// checked again whenever that space changes, in the order given; every one that holds applies,
  /// later ones over earlier ones, over what it is outside them all (as set before it is first laid
  /// out). Up to 64.
  ///
  ///   panel.within({.to_width = 600}, {.arrangement = Arrangement::Column})
  ///        .within({.from_width = 600}, {.max_width = 900, .arrangement = Arrangement::Row});
  template <class Self> Self& within(this Self& self, Range range, RangeLook look) {
    return base(self)._ranges.push_back({range, std::move(look)}), self;
  }
  /// Which of its ranges hold now, as bits in the order they were given.
  std::uint64_t ranges_holding() const { return _holding; }
  /// Give it a look over its plain one and under its ranges. It stays until another is chosen;
  /// `std::nullopt` takes it away.
  void choose_look(std::optional<RangeLook> look) {
    _chosen = look ? std::make_unique<RangeLook>(std::move(*look)) : nullptr;
    _rechoose = true;
  }
  /// The colours it was drawn in, as of the last time live values were read: behind it (clear for
  /// none) and around it.
  Color background_now() const { return _background_now; }
  Color border_now() const { return _border_now; }
  /// The space its parent gave it the last time it was laid out; -1 by -1 before.
  Vector2 space() const { return _space; }

  /// A name to find it by, with Layout::find and in a test.
  template <class Self> Self& name(this Self& self, std::string n) {
    return base(self)._name = std::move(n), self;
  }

  /// Take it out of its parent. It is safe from its own on_click.
  void remove();
  /// Give it the keyboard.
  void focus();

  /// Where it is in the window, as of the last time the screen was laid out.
  const Rectangle& box() const { return _box; }
  bool shown() const { return _shown; }
  /// It does something when clicked.
  bool clickable() const { return bool(_on_click); }
  bool enabled() const { return _enabled; }
  /// The mouse is on it, or on something in it.
  bool hovered() const { return _hovered; }
  /// The mouse went down on it and has not been let go, and it could be seen and used all along.
  bool held() const;
  bool focused() const;
  Layout* parent() const { return _parent; }
  const std::string& name() const { return _name; }

  /// What it says, for a test that finds it by its words. Empty for what says nothing.
  virtual std::string words() const { return {}; }
  /// How it is set now, with every part of a RangeLook given: its sizes, margin and place and, for
  /// a layout, its arrangement.
  virtual RangeLook look_now() const;

protected:
  // ---- to make your own ----
  /// Move on by `dt` seconds. Called every frame it is shown.
  virtual void update(double dt) { (void)dt; }
  /// Read live values again. Called before everything is laid out; call Component::refresh first.
  virtual void refresh();
  /// Draw inside box(). The background and border are there already.
  virtual void draw(Graphics& g) { (void)g; }
  /// How wide it wants to be when it has at most `widest`, and how tall when it is `width` wide.
  virtual double fit_width(double widest) { return (void)widest, 0; }
  virtual double fit_height(double width) { return (void)width, 0; }

  /// The mouse goes down on it at `at`, moves while held, and is let go. Once it is hidden or
  /// cannot be used, or another state is over its own, it is no longer held, and hears nothing more
  /// of that press, not even on_release: what lasts as long as the press asks held().
  virtual void on_press(Vector2 at) { (void)at; }
  virtual void on_drag(Vector2 at) { (void)at; }
  virtual void on_release(Vector2 at) { (void)at; }
  /// The wheel turned over it. True when it used that; otherwise its parent is asked.
  virtual bool on_wheel(Vector2 by) { return (void)by, false; }
  /// The keyboard, while it is focused. Return true to keep the keys from everything else.
  virtual bool on_keys(const Input& input) { return (void)input, false; }
  /// It was clicked: the mouse went down and up on it, or its key was pressed.
  virtual void on_clicked() {}

  /// Whether a click on it belongs to it, and is not seen by the game behind it.
  virtual bool covers() const;
  /// Whether Tab stops at it, and whether a click gives it the keyboard.
  virtual bool takes_focus() const { return bool(_on_click); }
  virtual bool focus_on_click() const { return false; }
  /// Whether words are typed into it.
  virtual bool takes_words() const { return false; }
  virtual Cursor cursor(Vector2 at) const { return (void)at, _on_click ? Cursor::Hand : Cursor::Arrow; }
  /// What of it should outlast a reload or be put back by a rewind: where it is scrolled to, say.
  virtual void keep(Keeper& k) { (void)k; }

  /// Something drawn over all else, such as an open list. Empty when there is none.
  virtual Rectangle popup() const { return {}; }
  virtual void draw_popup(Graphics& g) { (void)g; }

  const Theme& theme() const;
  const std::shared_ptr<const Font>& font(const std::string& name = {}) const;
  Interface* ui() const { return _interface; }
  /// Become what a look says, leaving what it does not give as it is.
  virtual void take_look(const RangeLook& look);

  /// box() without the padding.
  Rectangle inside() const {
    return {_box.x + _padding.left, _box.y + _padding.top,
            std::max(0.0, _box.width - _padding.across()),
            std::max(0.0, _box.height - _padding.down())};
  }

private:
  friend class Layout;
  friend class ScrollView;
  friend class VirtualList;
  friend class Interface;
  static Component& base(Component& c) { return c; }

  virtual void attach(Interface* to) { _interface = to; }
  virtual void place(const Rectangle& box) { _box = box, _placed = true; }
  /// Choose its look again for the space its parent has for it now.
  void fit_space(Vector2 space);
  virtual void draw_all(Graphics& g);
  void draw_box(Graphics& g);
  double wide(double widest);
  double tall(double width);
  double limit_width(double w) const { return std::max(_least.x, std::min(w, _most.x)); }
  double limit_height(double h) const { return std::max(_least.y, std::min(h, _most.y)); }

  Size _width, _height;
  Vector2 _least, _most{1e9, 1e9};
  Sides _margin, _padding;
  bool _pinned = false, _aligned = false;
  Spot _spot = Spot::TopLeft;
  Align _align = Align::Start;
  Vector2 _offset;
  Live<Vector2> _nudge;

  Live<Color> _background{colors::clear}, _border{colors::clear};
  std::unique_ptr<Pattern> _pattern;
  std::string _shader;
  double _border_thickness = 0, _rounded = 0, _shadow = 0, _shadow_solid = 0;
  Live<double> _solid{1.0};

  Live<bool> _shown_when{true}, _enabled_when{true};
  std::function<void()> _on_click, _on_double;
  std::function<void(Vector2)> _on_context;
  std::function<std::vector<MenuItem>(Component&, Vector2)> _offer_inside;
  std::function<void(Theme&)> _retheme;
  std::unique_ptr<Theme> _own_theme; ///< as _retheme left the theme above it, at the last refresh
  Key _key = Key::None;
  std::unique_ptr<Words> _tooltip;
  std::function<void(Layout&)> _card;
  std::string _name;
  std::vector<std::pair<Range, RangeLook>> _ranges;
  std::unique_ptr<RangeLook> _plain; ///< what it is outside every range, kept when first needed
  std::uint64_t _holding = 0, _checks = 0;
  bool _looked = false, _rechoose = false, _look_hidden = false;
  std::unique_ptr<RangeLook> _chosen; ///< as choose_look was given it
  Vector2 _space{-1, -1};
  struct Change {
    Vector2 space;
    std::uint64_t from = 0, to = 0, at = 0;
  } _changes[2];                     ///< the last two changes of look, the latest first
  Vector2 _held_in{-1, -1};          ///< a swing was stopped in this space; it stays stopped there

  // As of the last refresh and the last time it was laid out.
  bool _shown = true, _enabled = true, _hovered = false;
  bool _placed = false; ///< it has had a place since it was made
  Color _background_now = colors::clear, _border_now = colors::clear;
  double _solid_now = 1, _rounded_now = 0;
  Vector2 _nudge_now;
  Rectangle _box;
  // What fit_width and fit_height last said. Laying out asks the same thing more than once.
  double _asked_width = -1, _said_width = 0, _asked_height = -1, _said_height = 0;

  Layout* _parent = nullptr;
  Interface* _interface = nullptr;
};

} // namespace zen
