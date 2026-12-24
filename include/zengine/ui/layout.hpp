#pragma once

// A layout puts other components in order: down a column, along a row, in a grid, or one on top
// of another.
//
//   auto& menu = root.add<Layout>().vertical().spacing(12).pin(Spot::Middle);
//   menu.add<Text>("Pong").text_size(64);
//   menu.add<Button>("Play").width(fill()).on_click([this] { push<Play>(); });
//   menu.add<Button>("Quit").width(fill()).on_click([this] { exit(); });
//
// It is laid out again every frame from what its components say they are, so nothing has to be
// told that a word got longer or a row went away.

#include <zengine/ui/component.hpp>

#include <map>

namespace zen {

class Layout : public Component {
public:
  Layout() = default;
  ~Layout() override;
  RangeLook look_now() const override;

  /// Add a component at the end and hand it back.
  template <class T, class... Args>
  T& add(Args&&... args) {
    auto made = std::make_unique<T>(std::forward<Args>(args)...);
    T& out = *made;
    insert(_children.size(), std::move(made));
    return out;
  }
  Component& insert(std::size_t at, std::unique_ptr<Component> child);
  /// Take out everything in it.
  void clear();

  std::size_t count() const { return _children.size(); }
  Component& child(std::size_t i) const { return *_children[i]; }
  /// The component with that name, here or anywhere below, or null.
  Component* find(std::string_view name) const;

  // ---- which way ----
  /// Each below the one before. What a layout does until told otherwise.
  template <class Self> Self& vertical(this Self& self) { return grab(self)._way = Way::Down, self; }
  /// Each to the right of the one before.
  template <class Self> Self& horizontal(this Self& self) { return grab(self)._way = Way::Across, self; }
  /// Along rows of `columns`, every column as wide as the others.
  template <class Self> Self& grid(this Self& self, int columns) {
    return grab(self)._way = Way::Grid, grab(self)._columns = std::max(1, columns), self;
  }
  /// All in the same place, later ones on top.
  template <class Self> Self& stacked(this Self& self) { return grab(self)._way = Way::Stacked, self; }
  /// Each to the right of the one before, onto a new line below when the row is full, as words
  /// wrap. A `fill` takes what its line has left; `align` places each in its line's height, and
  /// `gather` and `spread` each line along its width.
  template <class Self> Self& wrap(this Self& self) { return grab(self)._way = Way::Wrap, self; }
  /// The same downward: each below the one before, into a new column to the right when it is full.
  template <class Self> Self& wrap_down(this Self& self) {
    return grab(self)._way = Way::WrapDown, self;
  }
  /// Room between one line and the next where it wraps; the same as `spacing` until told.
  template <class Self> Self& line_spacing(this Self& self, double pixels) {
    return grab(self)._line_spacing = pixels, self;
  }

  /// Room between one component and the next.
  template <class Self> Self& spacing(this Self& self, double pixels) { return grab(self)._spacing = pixels, self; }
  /// Where each sits across the way they are going: in a column, at the left, middle or right.
  template <class Self> Self& align(this Self& self, Align a) { return grab(self)._across = a, self; }
  /// Where they gather along the way they are going, when there is room left over.
  template <class Self> Self& gather(this Self& self, Align a) { return grab(self)._along = a, self; }
  /// Both, so that what is in it sits in the middle.
  template <class Self> Self& center(this Self& self) {
    return grab(self)._across = Align::Center, grab(self)._along = Align::Center, self;
  }
  /// The first and last at the ends, and the room left over shared between.
  template <class Self> Self& spread(this Self& self) { return grab(self)._spread = true, self; }
  /// Dressed as the theme dresses a box of things: filled, bordered, rounded and padded by 16.
  template <class Self> Self& panel(this Self& self) { return grab(self)._panel = true, self.padding(16); }
  /// The arrow keys choose among its buttons from the start, with no Tab needed first.
  template <class Self> Self& menu(this Self& self) { return grab(self)._menu = true, self; }

protected:
  double fit_width(double widest) override;
  double fit_height(double width) override;
  bool covers() const override { return _panel || Component::covers(); }
  /// Put the children in their places within `room`.
  void arrange(const Rectangle& room);
  /// Whether children outside its box can be seen or clicked.
  virtual bool clips() const { return false; }
  virtual void draw_over(Graphics& g) { (void)g; }
  /// Whether the mouse, at `at`, is on something draw_over has drawn there: then it is this
  /// layout's, whichever child is under it.
  virtual bool over_all(Vector2 at) const { return (void)at, false; }

  /// A child put exactly at `box`, given that much space for its own ranges first.
  void place_child(Component& c, const Rectangle& box);

  void take_look(const RangeLook& look) override;
  void attach(Interface* to) override;
  void refresh() override;
  void place(const Rectangle& box) override;
  void draw_all(Graphics& g) override;

  std::vector<std::unique_ptr<Component>> _children;

private:
  friend class Component;
  friend class Interface;
  friend class ScrollView;
  friend class VirtualList;
  enum class Way { Down, Across, Grid, Stacked, Wrap, WrapDown };
  /// One part in a line where it wraps, and its size there.
  struct Cell {
    Component* c = nullptr;
    double w = 0, h = 0;
  };
  /// A line where it wraps: its parts, how long they are by themselves (margins and spacing
  /// counted), and how thick the line is (its tallest, or for columns its widest).
  struct Line {
    std::vector<Cell> cells;
    double natural = 0, thick = 0;
  };
  static Layout& grab(Layout& l) { return l; }
  friend class Repeat;
  /// Have the children there should be now. Asked only while it is shown, before they are refreshed:
  /// the list a hidden one is about may be gone.
  virtual void fit_rows() {}

  std::vector<Component*> flow() const;
  std::vector<double> widths(const std::vector<Component*>& row, double room) const;
  /// The parts in lines, as it wraps in `room`, every size worked out.
  std::vector<Line> wrapped(const std::vector<Component*>& row, Vector2 room) const;
  double between_lines() const { return _line_spacing >= 0 ? _line_spacing : _spacing; }
  void put(Component& c, Rectangle box);
  /// The number by which what child `i` keeps is found again.
  virtual int number_of(std::size_t i) const { return int(i); }
  /// Every way out of a layout is through here, but for its own end.
  virtual std::unique_ptr<Component> release(Component& child);

  Way _way = Way::Down;
  int _columns = 1;
  double _spacing = 0;
  double _line_spacing = -1; ///< below 0: the same as _spacing
  Align _across = Align::Start, _along = Align::Start;
  bool _spread = false, _panel = false, _menu = false;
};

/// A layout whose contents may be bigger than it is. The wheel and the bar move them.
class ScrollView : public Layout {
public:
  ScrollView() { _sideways = false; }
  /// Let it scroll across as well as down.
  template <class Self> Self& sideways(this Self& self) { return static_cast<ScrollView&>(self)._sideways = true, self; }

  /// How far it is scrolled, in pixels.
  Vector2 scrolled() const { return _target; }
  void scroll_to(Vector2 offset) { _target = offset; }
  void scroll_to_end() { _target.y = 1e9; }
  /// Scroll just far enough for this part of the window to be seen.
  void reveal(const Rectangle& box);
  /// How far it can be scrolled each way, as of the last layout.
  Vector2 furthest() const;
  /// Whether it is scrolled to its end (or is going there), within a pixel: what follows new lines
  /// asks this before it scrolls to the end, so that reading back is not pulled away.
  bool at_end() const { return _target.y >= furthest().y - 1; }

protected:
  void update(double dt) override;
  bool on_wheel(Vector2 by) override;
  void on_press(Vector2 at) override;
  void on_drag(Vector2 at) override;
  void on_release(Vector2 at) override;
  bool covers() const override { return true; }
  bool clips() const override { return true; }
  void place(const Rectangle& box) override;
  void draw_over(Graphics& g) override;
  bool over_all(Vector2 at) const override { return bar(false).contains(at) || bar(true).contains(at); }
  void keep(Keeper& k) override { k("scrolled", _target), k("shown_at", _offset); }

private:
  friend class Interface;
  Rectangle bar(bool across) const;
  /// As reveal; and where that part of the window will be once this has come to rest, as far as it
  /// is seen then.
  Rectangle bring(const Rectangle& box);

  Vector2 _offset, _target, _content;
  bool _sideways;
  /// Which bar the mouse has hold of. It may be let go without being told, if it is hidden.
  bool dragging() const { return _dragging && held(); }
  int _dragging = 0; ///< 1 down, 2 across, as of the last press
  double _grabbed = 0;
};

/// A long list that builds only the rows that can be seen, and a few beyond, as it is scrolled:
/// thousands of rows cost what a screenful does. Every row is `row_height` tall; it takes the room
/// of all of them, so a ScrollView around it scrolls as if they were all there.
///
///   auto& scroll = root.add<ScrollView>().size(fill(), fill());
///   scroll.add<VirtualList>([this] { return int(items.size()); }, 28, [this](Layout& row, int i) {
///     row.horizontal().add<Text>([this, i] { return items[i].name; });
///   });
///
/// A row is built when it comes into view and let go when it is well out of it; `on_dropped`
/// hears which, for whatever was kept for it. A row that is taken out, by itself or by `clear`, is
/// let go as well, and is built again in the next picture while its place is in view.
class VirtualList : public Layout {
public:
  VirtualList(Live<int> how_many, double row_height,
              std::function<void(Layout& row, int index)> build)
      : _how_many(std::move(how_many)), _row(row_height), _build(std::move(build)) {
    width(fill());
  }
  /// Rows built beyond those seen, above and below. 4 until told.
  VirtualList& overscan(int rows) { return _overscan = std::max(0, rows), *this; }
  /// Called with a row's index each time a built row is let go: when it is scrolled well out of
  /// view, when the list is shorter than its index, and when it was taken out by itself or by
  /// `clear`. The item may still be there, and its row may be built again. It is called in the next
  /// picture in which the list is shown, once the row is gone; not when the list itself goes.
  VirtualList& on_dropped(std::function<void(int index)> what) {
    return _dropped = std::move(what), *this;
  }
  /// How many rows are built now.
  std::size_t built() const { return _rows.size(); }
  /// The rows built now, first and last; -1 when none.
  int first_built() const { return _rows.empty() ? -1 : _rows.begin()->first; }
  int last_built() const { return _rows.empty() ? -1 : _rows.rbegin()->first; }

protected:
  /// All the room there is; and where there is no end to it, in a scroll that goes sideways, as wide
  /// as the widest of the rows built now.
  double fit_width(double widest) override;
  double fit_height(double width) override;
  void place(const Rectangle& box) override;

private:
  /// Its row's place in the list, whichever rows are built.
  int number_of(std::size_t i) const override;
  /// The rows that can be seen now, as far as the last layout knows, and the overscan.
  std::pair<int, int> wanted(int count) const;
  void fit_rows() override;
  std::unique_ptr<Component> release(Component& child) override;

  Live<int> _how_many;
  double _row;
  std::function<void(Layout&, int)> _build;
  std::function<void(int)> _dropped;
  int _overscan = 4;
  std::map<int, Layout*> _rows;
  std::vector<int> _let_go; ///< rows taken out that on_dropped has not heard of yet
};

} // namespace zen
