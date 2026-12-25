#include <zengine/ui/interface.hpp>

#include <cmath>
#include <numeric>

namespace zen {

// ---- component ----

Component::~Component() {
  if (_interface) _interface->forget(this);
}

void Component::remove() {
  if (!_parent) return;
  std::unique_ptr<Component> self = _parent->release(*this);
  if (_interface) _interface->bury(std::move(self));
}

void Component::focus() {
  if (_interface) _interface->focus(this);
}

bool Component::held() const { return _interface && _interface->held() == this; }
bool Component::focused() const { return _interface && _interface->focused() == this; }
bool Component::covers() const {
  return _on_click || _on_double || _on_context || _card || _background_now.alpha > 0 || _pattern ||
         !_shader.empty();
}

const Theme& Component::theme() const {
  static const Theme plain;
  for (const Component* c = this; c; c = c->_parent)
    if (c->_own_theme) return *c->_own_theme;
  return _interface ? _interface->theme() : plain;
}

const std::shared_ptr<const Font>& Component::font(const std::string& name) const {
  // Held here so that a reference can be handed out; the assets keep their own.
  thread_local std::shared_ptr<const Font> found;
  const std::string& wanted = name.empty() ? theme().font : name;
  found = _interface && _interface->assets() ? _interface->assets()->font(wanted) : Font::basic();
  return found;
}

RangeLook Component::look_now() const {
  RangeLook l;
  l.width = _width, l.height = _height;
  l.min_width = _least.x, l.max_width = _most.x, l.min_height = _least.y, l.max_height = _most.y;
  l.margin = _margin, l.padding = _padding;
  if (_pinned) l.pin = _spot, l.offset = _offset;
  else l.in_flow = true;
  if (_aligned) l.align_self = _align;
  return l;
}

void Component::take_look(const RangeLook& l) {
  if (l.width) _width = *l.width;
  if (l.height) _height = *l.height;
  if (l.min_width) _least.x = *l.min_width;
  if (l.max_width) _most.x = *l.max_width;
  if (l.min_height) _least.y = *l.min_height;
  if (l.max_height) _most.y = *l.max_height;
  if (l.margin) _margin = *l.margin;
  if (l.padding) _padding = *l.padding;
  if (l.in_flow) _pinned = false;
  if (l.pin) _pinned = true, _spot = *l.pin;
  if (l.offset) _offset = *l.offset;
  if (l.align_self) _align = *l.align_self, _aligned = true;
  if (l.shown) _look_hidden = !*l.shown;
}

void Component::fit_space(Vector2 space) {
  _space = space;
  if (_ranges.empty() && !_rechoose) return;
  std::uint64_t holding = 0;
  for (std::size_t i = 0; i < _ranges.size() && i < 64; ++i)
    if (_ranges[i].first.holds(space)) holding |= std::uint64_t(1) << i;
  ++_checks;
  const bool rechoose = std::exchange(_rechoose, false);
  if (_looked && holding == _holding && !rechoose) return;
  if (space == _held_in && !rechoose) return;
  _held_in = {-1, -1};
  // A parent that fits what is in it can make, with one look, the space that calls for the other:
  // then the same change comes round again in the same space every other layout. It stays.
  const Change change{space, _holding, holding, _checks};
  const Change& before = _changes[1];
  if (_looked && before.at && before.space == space && before.from == change.from &&
      before.to == change.to && _checks - before.at <= 4)
    return (void)(_held_in = space);
  if (!_plain) _plain = std::make_unique<RangeLook>(look_now());
  _aligned = false; // the plain look says it again if it had it
  _look_hidden = false;
  take_look(*_plain);
  if (_chosen) take_look(*_chosen);
  for (std::size_t i = 0; i < _ranges.size() && i < 64; ++i)
    if (holding & (std::uint64_t(1) << i)) take_look(_ranges[i].second);
  if (_looked && holding != _holding) _changes[1] = _changes[0], _changes[0] = change;
  _holding = holding;
  _looked = true;
  _asked_width = _asked_height = -1;
}

RangeLook Layout::look_now() const {
  RangeLook l = Component::look_now();
  l.arrangement = _way == Way::Across     ? Arrangement::Row
                  : _way == Way::Grid     ? Arrangement::Grid
                  : _way == Way::Stacked  ? Arrangement::Stack
                  : _way == Way::Wrap     ? Arrangement::Wrap
                  : _way == Way::WrapDown ? Arrangement::WrapDown
                                          : Arrangement::Column;
  l.columns = _columns, l.spacing = _spacing, l.align = _across, l.gather = _along;
  return l;
}

void Layout::take_look(const RangeLook& l) {
  Component::take_look(l);
  if (l.arrangement) {
    _way = *l.arrangement == Arrangement::Row        ? Way::Across
           : *l.arrangement == Arrangement::Grid     ? Way::Grid
           : *l.arrangement == Arrangement::Stack    ? Way::Stacked
           : *l.arrangement == Arrangement::Wrap     ? Way::Wrap
           : *l.arrangement == Arrangement::WrapDown ? Way::WrapDown
                                                     : Way::Down;
  }
  if (l.columns) _columns = std::max(1, *l.columns);
  if (l.spacing) _spacing = *l.spacing;
  if (l.align) _across = *l.align;
  if (l.gather) _along = *l.gather;
}

void Component::refresh() {
  _shown = _shown_when.get() && !_look_hidden;
  if (!_shown) return;
  _enabled = _enabled_when.get() && (!_parent || _parent->_enabled);
  // A theme of its own, before anything of it reads the theme; its parent's was worked out first.
  if (_retheme) {
    Theme above = _parent ? _parent->theme() : _interface ? _interface->theme() : Theme{};
    _retheme(above);
    _own_theme = std::make_unique<Theme>(std::move(above));
  } else if (_own_theme) {
    _own_theme.reset();
  }
  _background_now = _background.get();
  _border_now = _border.get();
  _solid_now = _solid.get();
  _nudge_now = _nudge.get();
  _rounded_now = _rounded;
  _asked_width = _asked_height = -1;
}

double Component::wide(double widest) {
  const double most = limit_width(widest);
  if (_asked_width != most) {
    _asked_width = most;
    _said_width = std::ceil(fit_width(std::max(0.0, most - _padding.across())) + _padding.across());
  }
  return limit_width(_said_width);
}

double Component::tall(double width) {
  if (_asked_height != width) {
    _asked_height = width;
    _said_height = std::ceil(fit_height(std::max(0.0, width - _padding.across())) + _padding.down());
  }
  return limit_height(_said_height);
}

void Component::draw_box(Graphics& g) {
  if (_shadow > 0)
    g.fill_shadow(_box.moved({0, _shadow / 4}), colors::black.faded(_shadow_solid), _shadow, _rounded_now);
  if (_background_now.alpha) g.fill_rectangle(_box, _background_now, _rounded_now);
  if (!_shader.empty()) g.fill_shader(_box, _shader, _rounded_now);
  if (_pattern) g.fill_pattern(_box, *_pattern, _rounded_now);
  if (_border_now.alpha) g.draw_rectangle(_box, _border_now, _border_thickness, _rounded_now);
}

void Component::draw_all(Graphics& g) {
  if (!_shown || _solid_now <= 0) return;
  const bool faint = !_enabled && (!_parent || _parent->_enabled);
  const auto solid = g.faded(_solid_now * (faint ? 0.4 : 1));
  draw_box(g);
  draw(g);
}

// ---- layout ----

Layout::~Layout() = default;

Component& Layout::insert(std::size_t at, std::unique_ptr<Component> child) {
  Component& c = *child;
  c._parent = this;
  if (ui()) c.attach(ui());
  _children.insert(_children.begin() + std::ptrdiff_t(std::min(at, _children.size())),
                   std::move(child));
  return c;
}

std::unique_ptr<Component> Layout::release(Component& child) {
  for (auto i = _children.begin(); i != _children.end(); ++i) {
    if (i->get() != &child) continue;
    std::unique_ptr<Component> out = std::move(*i);
    _children.erase(i);
    out->_parent = nullptr;
    return out;
  }
  return nullptr;
}

void Layout::clear() {
  while (!_children.empty()) _children.back()->remove();
}

Component* Layout::find(std::string_view name) const {
  for (const auto& c : _children) {
    if (c->_name == name) return c.get();
    if (const auto* inner = dynamic_cast<const Layout*>(c.get())) {
      if (Component* found = inner->find(name)) return found;
    }
  }
  return nullptr;
}

void Layout::attach(Interface* to) {
  Component::attach(to);
  for (const auto& c : _children) c->attach(to);
}

void Layout::refresh() {
  Component::refresh();
  if (!shown()) return;
  if (_panel) {
    const Theme& t = theme();
    if (_background.is_constant() && _background_now.alpha == 0) _background_now = t.panel;
    if (_border.is_constant() && _border_now.alpha == 0) _border_now = t.line, _border_thickness = 1;
    if (_rounded == 0) _rounded_now = t.rounded * 1.5;
  }
  fit_rows();
  for (std::size_t i = 0; i < _children.size(); ++i) _children[i]->refresh();
}

std::vector<Component*> Layout::flow() const {
  std::vector<Component*> out;
  out.reserve(_children.size());
  for (const auto& c : _children) {
    if (c->_shown && !c->_pinned) out.push_back(c.get());
  }
  return out;
}

namespace {

/// Room with no end to it: what a scroll that goes sideways has for what is in it.
constexpr double endless = 1e9;

double gaps(std::size_t count, double spacing) { return count > 1 ? spacing * double(count - 1) : 0; }

/// What a size comes to in `room`, where `natural` is how big the component would be by itself.
double come_to(const Size& s, double room, double natural) {
  switch (s.kind) {
  case Size::Kind::Pixels: return s.amount;
  case Size::Kind::Percent: return room * s.amount / 100 + s.plus;
  case Size::Kind::Fill: return room + s.plus;
  case Size::Kind::Fit: return natural + s.plus;
  }
  return natural;
}

/// What a size comes to where there is no room to take a part of yet: that is worked out from it.
double by_itself(const Size& s, const auto& natural, const auto& limit) {
  if (s.kind == Size::Kind::Pixels) return limit(s.amount);
  return s.kind == Size::Kind::Fit ? limit(natural() + s.plus) : natural();
}

/// Share what is left over among those that fill. One that reaches its own limit gives the rest
/// back to the others, or takes from them what it needs beyond its share.
void share_out(double left, const std::vector<Component*>& all, std::vector<double>& sizes,
               const auto& size_of, const auto& limit) {
  std::vector<bool> settled(all.size());
  while (true) {
    double shares = 0;
    for (std::size_t i = 0; i < all.size(); ++i)
      if (size_of(*all[i]).kind == Size::Kind::Fill && !settled[i]) shares += size_of(*all[i]).amount;
    if (shares <= 0) return;
    const double each = std::max(0.0, left) / shares;
    // Two limits may pull against each other: one that is held up leaves less for one that is held
    // down, whose limit may then be none. So only those on the side that weighs more settle in one
    // round, and the others are asked again.
    double beyond = 0;
    std::vector<double> off(all.size());
    for (std::size_t i = 0; i < all.size(); ++i) {
      const Size& s = size_of(*all[i]);
      if (s.kind != Size::Kind::Fill || settled[i]) continue;
      sizes[i] = limit(*all[i], each * s.amount + s.plus);
      beyond += off[i] = sizes[i] - (each * s.amount + s.plus);
    }
    bool again = false;
    for (std::size_t i = 0; i < all.size(); ++i) {
      if (beyond > 0 ? off[i] <= 0 : beyond < 0 ? off[i] >= 0 : off[i] == 0) continue;
      settled[i] = true;
      left -= sizes[i];
      again = true;
    }
    if (!again || beyond == 0) return;
  }
}

double start_of(Align a, double room, double size) {
  return a == Align::Center ? (room - size) / 2 : a == Align::End ? room - size : 0;
}

} // namespace

std::vector<double> Layout::widths(const std::vector<Component*>& row, double room) const {
  std::vector<double> out(row.size());
  double left = room - gaps(row.size(), _spacing);
  const double all = left;
  for (const Component* c : row) left -= c->_margin.across();
  // Those that know their size first, then those that fit what is in them, then those that fill.
  for (const bool known : {true, false}) {
    for (std::size_t i = 0; i < row.size(); ++i) {
      Component& c = *row[i];
      const Size::Kind k = c._width.kind;
      const bool knows = k == Size::Kind::Pixels || k == Size::Kind::Percent;
      if (k == Size::Kind::Fill || knows != known) continue;
      out[i] = c.limit_width(come_to(c._width, all, knows ? 0 : c.wide(std::max(0.0, left))));
      left -= out[i];
    }
  }
  share_out(left, row, out, [](const Component& c) -> const Size& { return c._width; },
            [](const Component& c, double w) { return c.limit_width(w); });
  return out;
}

std::vector<Layout::Line> Layout::wrapped(const std::vector<Component*>& row, Vector2 room) const {
  const bool down = _way == Way::WrapDown;
  const double length = down ? room.y : room.x;
  // Each by itself, and onto a new line where it would pass the end of this one. A fill counts
  // as big as it is by itself, and takes what its line has left below.
  std::vector<Line> lines(1);
  for (Component* c : row) {
    const Sides& m = c->_margin;
    const double rw = std::max(0.0, room.x - m.across()), rh = std::max(0.0, room.y - m.down());
    Cell cell{c};
    const Size& wide = c->_width;
    const bool natural_w = wide.kind == Size::Kind::Fit || wide.kind == Size::Kind::Fill;
    cell.w = c->limit_width(wide.kind == Size::Kind::Fill
                                ? c->wide(rw)
                                : come_to(wide, rw, natural_w ? c->wide(rw) : 0));
    const Size& tall = c->_height;
    const bool natural_h = tall.kind == Size::Kind::Fit || tall.kind == Size::Kind::Fill;
    cell.h = c->limit_height(tall.kind == Size::Kind::Fill
                                 ? c->tall(cell.w)
                                 : come_to(tall, rh, natural_h ? c->tall(cell.w) : 0));
    const double size = down ? cell.h + m.down() : cell.w + m.across();
    Line* line = &lines.back();
    if (!line->cells.empty() && line->natural + _spacing + size > length + 0.5)
      line = &lines.emplace_back();
    line->natural += (line->cells.empty() ? 0 : _spacing) + size;
    line->cells.push_back(cell);
  }
  if (lines.back().cells.empty()) lines.pop_back();
  for (Line& line : lines) {
    // Along: the fills share what the line has left.
    std::vector<Component*> who;
    std::vector<double> sizes;
    double left = length - gaps(line.cells.size(), _spacing);
    for (const Cell& cell : line.cells) {
      const Sides& m = cell.c->_margin;
      who.push_back(cell.c);
      sizes.push_back(down ? cell.h : cell.w);
      const bool fills = (down ? cell.c->_height : cell.c->_width).kind == Size::Kind::Fill;
      left -= (down ? m.down() : m.across()) + (fills ? 0 : sizes.back());
    }
    if (down)
      share_out(left, who, sizes, [](const Component& c) -> const Size& { return c._height; },
                [](const Component& c, double h) { return c.limit_height(h); });
    else
      share_out(left, who, sizes, [](const Component& c) -> const Size& { return c._width; },
                [](const Component& c, double w) { return c.limit_width(w); });
    for (std::size_t i = 0; i < line.cells.size(); ++i) {
      Cell& cell = line.cells[i];
      (down ? cell.h : cell.w) = sizes[i];
      // A word wraps again in its new width.
      if (!down && cell.c->_height.kind == Size::Kind::Fit)
        cell.h = cell.c->limit_height(cell.c->tall(cell.w));
    }
    // Across: as thick as its thickest; one that fills that way takes all of it.
    for (const Cell& cell : line.cells) {
      const Sides& m = cell.c->_margin;
      const bool fills = (down ? cell.c->_width : cell.c->_height).kind == Size::Kind::Fill;
      if (!fills) line.thick = std::max(line.thick, down ? cell.w + m.across() : cell.h + m.down());
    }
    for (Cell& cell : line.cells) {
      const Sides& m = cell.c->_margin;
      if (down && cell.c->_width.kind == Size::Kind::Fill)
        cell.w = cell.c->limit_width(line.thick - m.across());
      if (!down && cell.c->_height.kind == Size::Kind::Fill)
        cell.h = cell.c->limit_height(line.thick - m.down());
    }
  }
  return lines;
}

double Layout::fit_width(double widest) {
  const auto row = flow();
  if (_way == Way::Wrap) {
    double out = 0;
    for (const Line& line : wrapped(row, {widest, 0})) out = std::max(out, line.natural);
    return out;
  }
  if (_way == Way::WrapDown && _height.kind == Size::Kind::Pixels) {
    // Columns as tall as it is told to be: as wide as they come to.
    const auto lines = wrapped(row, {widest, limit_height(_height.amount) - _padding.down()});
    double out = gaps(lines.size(), between_lines());
    for (const Line& line : lines) out += line.thick;
    return out;
  }
  const auto own = [&](Component& c, double room) {
    return by_itself(c._width, [&] { return c.wide(std::max(0.0, room - c._margin.across())); },
                     [&](double w) { return c.limit_width(w); }) + c._margin.across();
  };
  double out = 0;
  if (_way == Way::Across) {
    out = gaps(row.size(), _spacing);
    for (Component* c : row) out += own(*c, widest - out);
  } else if (_way == Way::Grid) {
    const double each = (widest - gaps(std::size_t(_columns), _spacing)) / _columns;
    for (Component* c : row) out = std::max(out, own(*c, each));
    out = out * _columns + gaps(std::size_t(_columns), _spacing);
  } else {
    for (Component* c : row) out = std::max(out, own(*c, widest));
  }
  return out;
}

double Layout::fit_height(double width) {
  const auto row = flow();
  if (_way == Way::Wrap) {
    const auto lines = wrapped(row, {width, 0});
    double out = gaps(lines.size(), between_lines());
    for (const Line& line : lines) out += line.thick;
    return out;
  }
  const auto own = [](Component& c, double w) {
    return by_itself(c._height, [&] { return c.tall(w); },
                     [&](double h) { return c.limit_height(h); }) + c._margin.down();
  };
  const auto across = [](Component& c, double room) {
    room -= c._margin.across();
    const double natural = c._width.kind == Size::Kind::Fit ? c.wide(std::max(0.0, room)) : 0;
    return c.limit_width(come_to(c._width, room, natural));
  };
  double out = 0;
  if (_way == Way::Across) {
    const auto wides = widths(row, width);
    for (std::size_t i = 0; i < row.size(); ++i) out = std::max(out, own(*row[i], wides[i]));
  } else if (_way == Way::Grid) {
    const std::size_t columns = std::size_t(_columns);
    const double each = (width - gaps(columns, _spacing)) / _columns;
    for (std::size_t i = 0; i < row.size(); i += columns) {
      double line = 0;
      for (std::size_t k = i; k < std::min(i + columns, row.size()); ++k)
        line = std::max(line, own(*row[k], across(*row[k], each)));
      out += line + (i ? _spacing : 0);
    }
  } else {
    for (Component* c : row) {
      const double h = own(*c, across(*c, width));
      // Columns that wrap are measured as one column: how tall they are is what wraps them.
      const bool down = _way == Way::Down || _way == Way::WrapDown;
      out = down ? out + h : std::max(out, h);
    }
    if (_way == Way::Down || _way == Way::WrapDown) out += gaps(row.size(), _spacing);
  }
  return out;
}

void Layout::put(Component& c, Rectangle b) {
  b = b.moved(c._nudge_now);
  // Edges on whole pixels: a line one pixel thick stays one pixel, and stays sharp.
  const double l = std::round(b.left()), t = std::round(b.top());
  c.place({l, t, std::max(0.0, std::round(b.right()) - l), std::max(0.0, std::round(b.bottom()) - t)});
}

void Layout::arrange(const Rectangle& room) {
  // Each child's look for the space it has here, before any is measured; a hidden one too, since
  // a look may be what hides it.
  for (const auto& c : _children) c->fit_space(room.size());
  const auto row = flow();

  // One child in a cell of its own: its size there, and where it sits.
  const auto settle = [&](Component& c, const Rectangle& cell, Align across, Align along) {
    const double rw = std::max(0.0, cell.width - c._margin.across());
    const double rh = std::max(0.0, cell.height - c._margin.down());
    const double w = c.limit_width(
        come_to(c._width, rw, c._width.kind == Size::Kind::Fit ? c.wide(rw) : 0));
    const double h = c.limit_height(
        come_to(c._height, rh, c._height.kind == Size::Kind::Fit ? c.tall(w) : 0));
    put(c, {cell.x + c._margin.left + start_of(across, rw, w),
            cell.y + c._margin.top + start_of(along, rh, h), w, h});
  };
  const auto across_of = [&](const Component& c) { return c._aligned ? c._align : _across; };

  if (_way == Way::Stacked) {
    for (Component* c : row) settle(*c, room, across_of(*c), _along);
  } else if (_way == Way::Wrap || _way == Way::WrapDown) {
    const bool down = _way == Way::WrapDown;
    const double length = down ? room.height : room.width;
    double side = 0; // how far the lines so far go, down (or for columns across)
    for (const Line& line : wrapped(row, room.size())) {
      const std::size_t n = line.cells.size();
      double used = gaps(n, _spacing);
      for (const Cell& cell : line.cells)
        used += down ? cell.h + cell.c->_margin.down() : cell.w + cell.c->_margin.across();
      const double spare = length - used;
      double pen = _spread && spare > 0 ? 0 : start_of(_along, length, used);
      if (spare < 0) pen = 0;
      const double between = _spacing + (_spread && spare > 0 && n > 1 ? spare / double(n - 1) : 0);
      for (const Cell& cell : line.cells) {
        Component& c = *cell.c;
        const Sides& m = c._margin;
        if (down) {
          const double x = start_of(across_of(c), line.thick - m.across(), cell.w);
          put(c, {room.x + side + m.left + x, room.y + pen + m.top, cell.w, cell.h});
          pen += cell.h + m.down() + between;
        } else {
          const double y = start_of(across_of(c), line.thick - m.down(), cell.h);
          put(c, {room.x + pen + m.left, room.y + side + m.top + y, cell.w, cell.h});
          pen += cell.w + m.across() + between;
        }
      }
      side += line.thick + between_lines();
    }
  } else if (_way == Way::Grid) {
    const std::size_t columns = std::size_t(_columns);
    const double each = (room.width - gaps(columns, _spacing)) / _columns;
    double y = room.y;
    for (std::size_t i = 0; i < row.size(); i += columns) {
      const std::size_t end = std::min(i + columns, row.size());
      double line = 0;
      for (std::size_t k = i; k < end; ++k) {
        Component& c = *row[k];
        const double rw = each - c._margin.across();
        const double w = c.limit_width(
            come_to(c._width, rw, c._width.kind == Size::Kind::Fit ? c.wide(rw) : 0));
        const double h = by_itself(c._height, [&] { return c.tall(w); },
                                   [&](double tall) { return c.limit_height(tall); });
        line = std::max(line, h + c._margin.down());
      }
      for (std::size_t k = i; k < end; ++k)
        settle(*row[k], {room.x + double(k - i) * (each + _spacing), y, each, line},
               across_of(*row[k]), Align::Start);
      y += line + _spacing;
    }
  } else {
    const bool down = _way == Way::Down;
    std::vector<double> wide(row.size()), tall(row.size());
    if (down) {
      double left = room.height - gaps(row.size(), _spacing);
      const double all = left;
      for (std::size_t i = 0; i < row.size(); ++i) {
        Component& c = *row[i];
        const double rw = std::max(0.0, room.width - c._margin.across());
        wide[i] = c.limit_width(
            come_to(c._width, rw, c._width.kind == Size::Kind::Fit ? c.wide(rw) : 0));
        left -= c._margin.down();
        if (c._height.kind == Size::Kind::Fill) continue;
        tall[i] = c.limit_height(come_to(
            c._height, all, c._height.kind == Size::Kind::Fit ? c.tall(wide[i]) : 0));
        left -= tall[i];
      }
      share_out(left, row, tall, [](const Component& c) -> const Size& { return c._height; },
                [](const Component& c, double h) { return c.limit_height(h); });
    } else {
      wide = widths(row, room.width);
      for (std::size_t i = 0; i < row.size(); ++i) {
        Component& c = *row[i];
        tall[i] = c.limit_height(come_to(c._height, std::max(0.0, room.height - c._margin.down()),
                                         c._height.kind == Size::Kind::Fit ? c.tall(wide[i]) : 0));
      }
    }
    const auto length = [&](std::size_t i) {
      return down ? tall[i] + row[i]->_margin.down() : wide[i] + row[i]->_margin.across();
    };
    double used = gaps(row.size(), _spacing);
    for (std::size_t i = 0; i < row.size(); ++i) used += length(i);
    const double spare = (down ? room.height : room.width) - used;
    double pen = _spread && spare > 0 ? 0 : start_of(_along, down ? room.height : room.width, used);
    // Contents too long for the box run off its end, never off its beginning.
    if (spare < 0) pen = 0;
    const double between =
        _spacing + (_spread && spare > 0 && row.size() > 1 ? spare / double(row.size() - 1) : 0);
    for (std::size_t i = 0; i < row.size(); ++i) {
      Component& c = *row[i];
      const Sides& m = c._margin;
      if (down) {
        const double x = start_of(across_of(c), room.width - m.across(), wide[i]);
        put(c, {room.x + m.left + x, room.y + pen + m.top, wide[i], tall[i]});
      } else {
        const double y = start_of(across_of(c), room.height - m.down(), tall[i]);
        put(c, {room.x + pen + m.left, room.y + m.top + y, wide[i], tall[i]});
      }
      pen += length(i) + between;
    }
  }

  for (const auto& child : _children) {
    Component& c = *child;
    if (!c._shown || !c._pinned) continue;
    // A pinned child has the whole box to be in, padding and all.
    const double rw = std::max(0.0, _box.width - c._margin.across());
    const double rh = std::max(0.0, _box.height - c._margin.down());
    const double w = c.limit_width(
        come_to(c._width, rw, c._width.kind == Size::Kind::Fit ? c.wide(rw) : 0));
    const double h = c.limit_height(
        come_to(c._height, rh, c._height.kind == Size::Kind::Fit ? c.tall(w) : 0));
    const int spot = int(c._spot);
    put(c, {_box.x + c._margin.left + (rw - w) * (spot % 3) / 2 + c._offset.x,
            _box.y + c._margin.top + (rh - h) * (spot / 3) / 2 + c._offset.y, w, h});
  }
}

void Layout::place(const Rectangle& b) {
  Component::place(b);
  arrange(inside());
}

void Layout::draw_all(Graphics& g) {
  if (!_shown || _solid_now <= 0) return;
  const bool faint = !_enabled && (!_parent || _parent->_enabled);
  const auto solid = g.faded(_solid_now * (faint ? 0.4 : 1));
  draw_box(g);
  draw(g);
  if (clips()) {
    const auto only = g.clipped(box());
    for (const auto& c : _children) {
      if (c->_box.overlaps(box())) c->draw_all(g);
    }
  } else {
    for (const auto& c : _children) c->draw_all(g);
  }
  draw_over(g);
}

void Layout::place_child(Component& c, const Rectangle& box) {
  c.fit_space(box.size());
  put(c, box);
}

std::pair<int, int> VirtualList::wanted(int count) const {
  if (count <= 0) return {0, -1};
  const double step = _row + _spacing;
  // Seen: its box, within every scroll around it and the window.
  Rectangle seen = box();
  double top = seen.y, bottom = seen.y + seen.height;
  for (const Layout* up = parent(); up; up = up->parent()) {
    if (const auto* s = dynamic_cast<const ScrollView*>(up)) {
      const Rectangle in = s->inside();
      top = std::max(top, in.y), bottom = std::min(bottom, in.y + in.height);
    }
  }
  if (ui()) bottom = std::min(bottom, top + ui()->root().box().height);
  if (seen.height <= 0) top = seen.y, bottom = seen.y + (ui() ? ui()->root().box().height : 600);
  const int first = int(std::floor((top - seen.y) / step)) - _overscan;
  const int last = int(std::ceil((bottom - seen.y) / step)) + _overscan;
  return {std::clamp(first, 0, count - 1), std::clamp(last, 0, count - 1)};
}

int VirtualList::number_of(std::size_t i) const {
  for (const auto& [number, row] : _rows)
    if (row == _children[i].get()) return number;
  return -1 - int(i); // something else that was added to it
}

std::unique_ptr<Component> VirtualList::release(Component& child) {
  const auto row = std::find_if(_rows.begin(), _rows.end(), [&](const auto& r) { return r.second == &child; });
  if (row != _rows.end()) _let_go.push_back(row->first), _rows.erase(row);
  return Layout::release(child);
}

void VirtualList::fit_rows() {
  const int count = std::max(0, _how_many.get());
  const auto [first, last] = wanted(count);
  // Let go of rows well out of view, and of rows past the end.
  for (auto it = _rows.begin(); it != _rows.end();) {
    Layout& row = *it->second;
    const int i = it->first;
    ++it; // before the row goes, and its place in the map with it
    if (i < first - _overscan || i > last + _overscan || i >= count) row.remove();
  }
  for (const int i : std::exchange(_let_go, {}))
    if (_dropped) _dropped(i);
  for (int i = first; i <= last && count > 0; ++i) {
    if (_rows.contains(i)) continue;
    // Before the next row there is, wherever the list was scrolled from: Tab goes by their order.
    const auto next = _rows.upper_bound(i);
    std::size_t at = _children.size();
    while (next != _rows.end() && _children[--at].get() != next->second) {}
    auto made = std::make_unique<Layout>();
    Layout& row = *made;
    _rows[i] = &row; // before it is built, which may take it out
    insert(at, std::move(made));
    row.width(fill());
    if (_build) _build(row, i);
  }
}

double VirtualList::fit_width(double widest) {
  if (widest < endless / 2) return widest;
  double out = 0;
  for (const auto& [i, row] : _rows) out = std::max(out, row->wide(widest) + row->_margin.across());
  return out;
}

double VirtualList::fit_height(double) {
  const int count = std::max(0, _how_many.get());
  return count * _row + gaps(std::size_t(count), _spacing);
}

void VirtualList::place(const Rectangle& b) {
  Component::place(b);
  const Rectangle in = inside();
  for (const auto& [i, row] : _rows)
    place_child(*row, {in.x, in.y + i * (_row + _spacing), in.width, _row});
}

std::unique_ptr<Component> Repeat::release(Component& child) {
  const auto row = std::find(_rows.begin(), _rows.end(), &child);
  if (row != _rows.end()) *row = nullptr;
  return Layout::release(child);
}

void Repeat::fit_rows() {
  const auto wanted = std::size_t(std::max(0, _how_many.get()));
  for (; _rows.size() > wanted; _rows.pop_back())
    if (_rows.back()) _rows.back()->remove();
  _rows.resize(wanted);
  for (std::size_t i = 0; i < wanted; ++i) {
    if (_rows[i]) continue;
    // Right after the row before it, or before the next there is: something else may stand around
    // the rows. Looked for from the end, where a list that grows has it at once.
    const bool after = i > 0 && _rows[i - 1];
    const Component* beside = after ? _rows[i - 1] : nullptr;
    for (std::size_t next = i + 1; !beside && next < wanted; ++next) beside = _rows[next];
    std::size_t at = _children.size();
    while (beside && _children[at - 1].get() != beside) --at;
    if (beside && !after) --at;
    auto made = std::make_unique<Layout>();
    Layout& row = *made;
    _rows[i] = &row; // before it is built, which may take it out
    insert(at, std::move(made));
    row.width(fill());
    if (_build) _build(row, int(i));
  }
}

// ---- scrolling ----

namespace {
constexpr double bar_width = 10;
}

Vector2 ScrollView::furthest() const {
  const Rectangle in = inside();
  return {_sideways ? std::max(0.0, _content.x - in.width) : 0, std::max(0.0, _content.y - in.height)};
}

void ScrollView::place(const Rectangle& b) {
  Component::place(b);
  const Rectangle in = inside();
  // What is in it is laid out in as much room as it wants, and slid to where it is scrolled to.
  double width = in.width;
  if (_sideways) width = std::max(width, fit_width(endless));
  _content = {width, fit_height(width)};
  if (_content.y > in.height && !_sideways) {
    width = std::max(0.0, width - bar_width - 4); // clear of the bar
    _content = {width, fit_height(width)};
  }
  const Vector2 most = furthest();
  _target = {std::clamp(_target.x, 0.0, most.x), std::clamp(_target.y, 0.0, most.y)};
  _offset = {std::clamp(_offset.x, 0.0, most.x), std::clamp(_offset.y, 0.0, most.y)};
  arrange({in.x - std::round(_offset.x), in.y - std::round(_offset.y), width,
           std::max(in.height, _content.y)});
}

void ScrollView::update(double dt) {
  // Most of the way there in a tenth of a second, whatever the frame rate.
  const double t = dragging() ? 1 : 1 - std::exp(-dt * 24);
  _offset = lerp(_offset, _target, t);
  if (_offset.distance_to(_target) < 0.5) _offset = _target;
}

bool ScrollView::on_wheel(Vector2 by) {
  const Vector2 most = furthest(), before = _target;
  if (_sideways && by.x == 0 && most.y == 0) std::swap(by.x, by.y);
  _target.x = std::clamp(_target.x - by.x * 60, 0.0, most.x);
  _target.y = std::clamp(_target.y - by.y * 60, 0.0, most.y);
  return _target != before; // at its end, the wheel goes on to whatever holds it
}

Rectangle ScrollView::bar(bool across) const {
  const Vector2 most = furthest();
  const double far = across ? most.x : most.y;
  if (far <= 0) return {};
  const Rectangle& b = box();
  const double length = (across ? b.width : b.height) - 4;
  const double part = across ? inside().width / _content.x : inside().height / _content.y;
  const double size = std::max(24.0, length * part);
  const double at = (length - size) * (across ? _offset.x : _offset.y) / far;
  return across ? Rectangle{b.x + 2 + at, b.bottom() - bar_width - 2, size, bar_width}
                : Rectangle{b.right() - bar_width - 2, b.y + 2 + at, bar_width, size};
}

void ScrollView::on_press(Vector2 at) {
  const Rectangle down = bar(false), across = bar(true);
  _dragging = 0;
  if (!down.empty() && at.x >= down.x - 4) {
    _dragging = 1;
    // Outside the bar, take hold of its middle and bring it to the mouse.
    _grabbed = down.contains({down.center().x, at.y}) ? at.y - down.y : down.height / 2;
  } else if (!across.empty() && at.y >= across.y - 4) {
    _dragging = 2;
    _grabbed = across.contains({at.x, across.center().y}) ? at.x - across.x : across.width / 2;
  }
  on_drag(at);
}

void ScrollView::on_drag(Vector2 at) {
  const Vector2 most = furthest();
  if (_dragging == 1) {
    const double room = box().height - 4 - bar(false).height;
    if (room > 0) _target.y = std::clamp((at.y - _grabbed - box().y - 2) / room, 0.0, 1.0) * most.y;
  } else if (_dragging == 2) {
    const double room = box().width - 4 - bar(true).width;
    if (room > 0) _target.x = std::clamp((at.x - _grabbed - box().x - 2) / room, 0.0, 1.0) * most.x;
  }
}

void ScrollView::on_release(Vector2) { _dragging = 0; }

void ScrollView::draw_over(Graphics& g) {
  for (const bool across : {false, true}) {
    const Rectangle b = bar(across);
    if (!b.empty())
      g.fill_rectangle(b.grown(-2), theme().faint.faded(dragging() ? 0.9 : hovered() ? 0.6 : 0.35),
                       bar_width);
  }
}

void ScrollView::reveal(const Rectangle& b) { bring(b); }

Rectangle ScrollView::bring(const Rectangle& b) {
  // How far to go for what lies from `start` before one edge to `end` past the other: none when it
  // is within both, or over both.
  const auto by = [](double start, double end) {
    return start < 0 && end < 0 ? std::max(start, end) : start > 0 && end > 0 ? std::min(start, end) : 0.0;
  };
  const Rectangle in = inside(), there = b.moved(_offset - _target); // at the end of its glide
  if (_sideways) _target.x += by(there.left() - in.left(), there.right() - in.right());
  _target.y += by(there.top() - in.top(), there.bottom() - in.bottom());
  const Vector2 most = furthest();
  const Vector2 rest{std::clamp(_target.x, 0.0, most.x), std::clamp(_target.y, 0.0, most.y)};
  return b.moved(_offset - rest).common(in);
}

} // namespace zen
