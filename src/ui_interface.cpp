#include <zengine/ui/interface.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <typeinfo>

namespace zen {

namespace {
/// Whether a part is on the screen: shown, and all that is around it as well. What is hidden may be
/// about something that is gone, so nothing asks it for words.
bool is_seen(const Component* c) {
  if (!c) return false;
  for (; c; c = c->parent())
    if (!c->shown()) return false;
  return true;
}
} // namespace

void Interface::bury(std::unique_ptr<Component> c) {
  if (!c) return;
  // Out of the tree is out of everyone's hands, though it may still be in the middle of a call.
  const auto let_go = [&](auto& self, Component& each) -> void {
    forget(&each);
    if (auto* l = dynamic_cast<Layout*>(&each)) {
      for (std::size_t i = 0; i < l->count(); ++i) self(self, l->child(i));
    }
  };
  let_go(let_go, *c);
  _buried.push_back(std::move(c));
}

void Interface::forget(Component* c) {
  if (_open_menu == c) _open_menu = nullptr;
  if (_card == c) _card = nullptr;
  if (_hovered == c) _hovered = nullptr;
  if (_held == c) _held = nullptr;
  if (_focused == c) _focused = nullptr;
  if (_first_click == c) _first_click = nullptr;
  if (_telling == c) _telling = nullptr;
}

void Interface::focus(Component* c, bool by_keys) {
  _focused = c;
  _by_keys = by_keys;
  if (!c || !by_keys) return;
  // From the inside out: each shows where the one within it will have brought the part.
  Rectangle there = c->box().grown(8);
  for (Layout* l = c->parent(); l; l = l->parent()) {
    if (auto* scroll = dynamic_cast<ScrollView*>(l)) there = scroll->bring(there);
  }
}

bool Interface::wants_words() const { return _focused && _focused->takes_words(); }

Component* Interface::hit(Component& c, Vector2 where, bool telling) const {
  if (!c._shown) return nullptr;
  auto* layout = dynamic_cast<Layout*>(&c);
  if (layout && (!layout->clips() || c._box.contains(where))) {
    if (layout->over_all(where)) return &c;
    // The last drawn is on top, so it is asked first.
    for (std::size_t i = layout->_children.size(); i-- > 0;) {
      if (Component* found = hit(*layout->_children[i], where, telling)) return found;
    }
  }
  return c._box.contains(where) && (c.covers() || (telling && c._tooltip)) ? &c : nullptr;
}

Component* Interface::at(Vector2 where, bool telling) const {
  if (_open_menu)
    if (Component* in_menu = hit(*_open_menu, where, telling)) return in_menu;
  if (_focused && _focused->popup().contains(where)) return _focused;
  return hit(const_cast<Layout&>(_root), where, telling);
}

void Component::open_menu(std::vector<MenuItem> items, Vector2 at) {
  if (_interface) _interface->open_menu(std::move(items), at);
}

void Interface::open_menu(std::vector<MenuItem> items, Vector2 at) {
  close_menu();
  // Opened by a right click: what the parts it is in offer, under its own.
  if (!_also.empty()) {
    _also.front().line_before = _also.front().line_before || !items.empty();
    items.insert(items.end(), std::make_move_iterator(_also.begin()), std::make_move_iterator(_also.end()));
    _also.clear();
  }
  if (items.empty()) return;
  // A scroll, so that a menu taller than the window can still be gone through.
  Layout& m = _over.add<ScrollView>();
  _open_menu = &m;
  m.panel().padding(6).spacing(1).shadow();
  Component* first = nullptr;
  for (MenuItem& item : items) {
    if (item.line_before) m.add<Divider>();
    auto& b = m.add<Button>(Words(std::move(item.words)))
                  .quiet()
                  .width(fill())
                  .text_align(Align::Start)
                  .text_size(std::round(_theme->text_size * 0.9))
                  .enabled_when(Live<bool>(item.enabled))
                  .on_click([this, act = std::move(item.act)] {
                    close_menu();
                    if (act) act();
                  });
    if (!first && item.enabled) first = &b;
  }
  _menu_at = at;
  _card_of = nullptr;
  if (_card) _card->remove(), _card = nullptr;
  if (first) focus(first, false);
}

void Interface::close_menu() {
  if (!_open_menu) return;
  Layout* m = std::exchange(_open_menu, nullptr);
  if (_focused && _focused->_parent == m) _focused = nullptr;
  m->remove();
}

void Interface::collect(Component& c, std::vector<Component*>& out) const {
  if (!c._shown || !c._enabled) return;
  if (c.takes_focus()) out.push_back(&c);
  if (auto* layout = dynamic_cast<Layout*>(&c)) {
    for (const auto& each : layout->_children) collect(*each, out);
  }
}

void Interface::click(Component& c) {
  if (!c._enabled || !c._shown) return;
  c.on_clicked();
  // The nearest with a double click of its own hears the second click; found before the click
  // does what it does, which may take them out.
  Component* twice = &c;
  while (twice && !twice->_on_double) twice = twice->_parent;
  std::function<void()> second;
  if (twice) {
    if (_first_click == twice && _clock - _first_click_at < 0.4)
      second = twice->_on_double, _first_click = nullptr;
    else
      _first_click = twice, _first_click_at = _clock;
  }
  // Copied, because what it does may be to take the component out, and the function with it.
  if (const auto what = c._on_click) what();
  if (second) second();
}

Component* Interface::with_key(const Input& raw, Component& c) const {
  if (!c._shown || !c._enabled) return nullptr;
  if (c._key != Key::None && raw.pressed(c._key)) return &c;
  if (auto* layout = dynamic_cast<Layout*>(&c)) {
    for (const auto& each : layout->_children) {
      if (Component* found = with_key(raw, *each)) return found;
    }
  }
  return nullptr;
}

void Interface::move_focus(Vector2 toward) {
  std::vector<Component*> all;
  collect(_open_menu ? *_open_menu : _root, all);
  Component* best = nullptr;
  double nearest = 1e18;
  const Vector2 from = _focused->box().center();
  for (Component* c : all) {
    if (c == _focused) continue;
    const Vector2 gap = c->box().center() - from;
    const double along = gap.dot(toward);
    if (along <= 1) continue;
    // Straight ahead counts for more than near but off to the side.
    const double aside = std::abs(gap.x * toward.y) + std::abs(gap.y * toward.x);
    if (const double far = along + aside * 3; far < nearest) nearest = far, best = c;
  }
  if (best) focus(best, true);
}

void Interface::hover(Component* c) {
  if (c != _hovered) _rested = 0;
  for (Component* old = _hovered; old; old = old->_parent) old->_hovered = false;
  _hovered = c;
  for (Component* now = c; now; now = now->_parent) now->_hovered = true;
}

void Interface::let_go_of_mouse() {
  hover(nullptr);
  _held = _telling = nullptr;
}

void Interface::handle(const Input& raw, Input& left) {
  _buried.clear();
  _mouse = raw.mouse();

  Component* telling = raw.mouse_over() ? at(_mouse, true) : nullptr;
  while (telling && !telling->_tooltip) telling = telling->_parent;
  if (telling != _telling) _telling = telling, _told_for = 0;

  // ---- an open menu: Escape or a press outside it closes it ----
  if (_open_menu) {
    if (raw.pressed(Key::Escape)) {
      close_menu();
      left.take(Key::Escape);
      return;
    }
    const bool outside = !_open_menu->_box.contains(_mouse);
    if (outside && raw.pressed(Mouse::Left)) {
      close_menu(); // the press closes it, and does nothing else
      left.take_mouse();
      return;
    }
    if (outside && raw.pressed(Mouse::Right)) close_menu(); // and another may open where it was
  }

  // ---- the mouse ----
  Component* under = raw.mouse_over() ? at(_mouse) : nullptr;
  if (_held) {
    hover(under == _held ? _held : nullptr);
    if (raw.held(Mouse::Left)) {
      _held->on_drag(_mouse);
      left.take_mouse();
    } else {
      Component* c = std::exchange(_held, nullptr);
      const bool on_it = under == c && c->_enabled;
      left.take_mouse();
      c->on_release(_mouse);
      if (on_it) click(*c);
    }
  } else {
    hover(under);
    if (raw.pressed(Mouse::Left)) {
      const bool usable = under && under->_enabled;
      if (_focused != under) focus(usable && under->focus_on_click() ? under : nullptr);
      if (usable) {
        _held = under;
        under->on_press(_mouse);
        // Down and up again between two frames is still a click.
        if (_held && !raw.held(Mouse::Left)) {
          _held = nullptr;
          under->on_release(_mouse);
          click(*under);
        }
      }
    }
    if (raw.pressed(Mouse::Right) && (under || raw.mouse_over())) {
      // What the parts it is in offer for any part inside them, nearest last, asked before the
      // part's own menu may take it out. Over nothing that covers, the root is asked: offering
      // does not make a part cover, so a game still has the mouse there for itself.
      std::vector<MenuItem> also;
      Component* pressed = under ? under : &_root;
      for (Component* c = pressed; c; c = c->_parent)
        if (c->_offer_inside && c->_enabled) {
          auto items = c->_offer_inside(*pressed, _mouse);
          also.insert(also.begin(), std::make_move_iterator(items.begin()), std::make_move_iterator(items.end()));
        }
      _also = std::move(also);
      bool answered = false;
      for (Component* c = under; c; c = c->_parent) {
        if (c->_on_context && c->_enabled) {
          const auto what = c->_on_context; // copied: it may take the component out
          what(_mouse);
          answered = true;
          break;
        }
      }
      if (!answered && !_also.empty()) open_menu({}, _mouse);
      _also.clear();
    }
    if (under) {
      if (raw.wheel() != Vector2{}) {
        for (Component* c = under; c; c = c->_parent) {
          if (c->on_wheel(raw.wheel())) break;
        }
      }
      left.take_mouse();
    }
  }
  _cursor = _held ? _held->cursor(_mouse) : under && under->_enabled ? under->cursor(_mouse) : Cursor::Arrow;

  // ---- the keys ----
  if (_focused && _focused->on_keys(raw)) {
    left.take_keys();
    return;
  }
  // What has the keyboard is clicked by these, and an open menu is gone through by the arrows,
  // before either is a button's own key.
  static constexpr Key clicks[] = {Key::Enter, Key::PadEnter, Key::Space};
  static constexpr std::pair<Key, Vector2> ways[] = {{Key::Up, {0, -1}}, {Key::Down, {0, 1}},
                                                     {Key::Left, {-1, 0}}, {Key::Right, {1, 0}}};
  const bool in_menu = _open_menu && _focused && _focused->_parent == _open_menu;
  const bool by_focus = _focused && (_by_keys || in_menu);
  const auto pressed = [&](Key k) { return raw.pressed(k); };
  const bool used = (by_focus && std::ranges::any_of(clicks, pressed)) ||
                    (in_menu && std::ranges::any_of(ways, pressed, [](const auto& way) { return way.first; }));
  if (Component* c = used ? nullptr : with_key(raw, _root)) {
    left.take(c->_key);
    click(*c);
    return;
  }
  if (raw.pressed(Key::Tab) && !raw.alt()) {
    std::vector<Component*> all;
    collect(_open_menu ? *_open_menu : _root, all);
    if (!all.empty()) {
      const auto now = std::find(all.begin(), all.end(), _focused);
      const std::size_t n = all.size();
      std::size_t next = raw.shift() ? n - 1 : 0;
      if (now != all.end())
        next = (std::size_t(now - all.begin()) + (raw.shift() ? n - 1 : 1)) % n;
      focus(all[next], true);
      left.take(Key::Tab);
    }
  } else if (by_focus) {
    for (const auto& [key, way] : ways) {
      if (raw.repeated(key)) {
        move_focus(way);
        left.take(key);
        return;
      }
    }
    for (const Key key : clicks) {
      if (raw.pressed(key)) {
        left.take(key);
        click(*_focused);
        return;
      }
    }
  }
}

void Interface::lay_out(Vector2 size, double dt) {
  _size = size;
  const auto move_on = [dt](auto& self, Component& c) -> void {
    if (!c._shown) return;
    if (c._placed) c.update(dt); // it may ask where it is
    if (auto* layout = dynamic_cast<Layout*>(&c)) {
      for (std::size_t i = 0; i < layout->_children.size(); ++i) self(self, *layout->_children[i]);
    }
  };
  // What is shown, and which rows there are, is worked out before anything moves on: a part that is
  // hidden now, or a row that is gone, is asked for nothing more, as what it is about may be gone.
  _root.refresh();
  // What cannot be seen or used has no keyboard. Asked here, where it is known what is shown now: a
  // part may be given the keyboard in the same moment as it is shown.
  if (_focused && (!is_seen(_focused) || !_focused->_enabled)) _focused = nullptr;
  // Nor is it dragged any more. The rest of that press is nobody's: only a new one takes hold.
  if (_held && (!is_seen(_held) || !_held->_enabled)) _held = nullptr;
  if (_started) move_on(move_on, _root);
  _root.fit_space(size); // the root's space is the window's
  if (_root._shown) _root.place({0, 0, size.x, size.y});

  // Over everything: a hover card, once the mouse has rested on what has one and while it stays
  // there (none while a menu is open), and the open menu; each kept inside the window.
  const Component* carded = _open_menu || !is_seen(_hovered) ? nullptr : _hovered;
  while (carded && !carded->_card) carded = carded->_parent;
  if (_card && (carded != _card_of || _held)) {
    _card->remove(), _card = nullptr;
    _card_of = nullptr;
  }
  if (carded && !_card && !_held && _rested >= 0.45) {
    _card = &_over.add<Layout>();
    _card->panel().padding(10).spacing(4).shadow();
    _card_of = carded;
    _card_at = _mouse + Vector2{14, 20};
    carded->_card(*_card);
  }
  if (_open_menu || _card) {
    _over.refresh();
    const auto put = [&](Layout* c, Vector2 near) {
      if (!c) return;
      const double w = c->wide(std::max(0.0, size.x - 8));
      double h = c->tall(w);
      if (c == _open_menu) {
        c->height(h > size.y - 8 ? Size(std::max(40.0, size.y - 8)) : fit());
        h = std::min(h, size.y - 8);
      }
      Vector2 at = near;
      if (at.x + w > size.x - 4) at.x = std::max(4.0, size.x - 4 - w);
      if (at.y + h > size.y - 4) // a card goes above the mouse; a menu up to the edge
        at.y = std::max(4.0, near == _card_at ? near.y - 28 - h : size.y - 4 - h);
      c->at(at);
    };
    put(_card, _card_at);
    put(_open_menu, _menu_at);
    _over.fit_space(size);
    _over.place({0, 0, size.x, size.y});
  }

  if (!_started) {
    _started = true;
    // The first thing in a layout that asked for the keyboard has it from the start.
    const auto menu = [this](auto& self, Layout& l) -> bool {
      if (!l._shown) return false;
      if (l._menu) {
        std::vector<Component*> all;
        collect(l, all);
        if (!all.empty()) return focus(all.front(), true), true;
      }
      for (const auto& c : l._children) {
        if (auto* inner = dynamic_cast<Layout*>(c.get()); inner && self(self, *inner)) return true;
      }
      return false;
    };
    if (!_focused) menu(menu, _root);
  }
  _rested = _hovered && !_held ? _rested + dt : 0;
  _told_for = _telling && !_held ? _told_for + dt : 0;
  _clock += dt;
}

Rectangle Interface::seen_in(const Component& c) const {
  Rectangle seen{{}, _size};
  for (const Layout* l = c._parent; l; l = l->_parent)
    if (l->clips()) seen = seen.common(l->_box);
  return seen;
}

void Interface::draw(Graphics& g) {
  const auto letters = g.font(_theme->font);
  _root.draw_all(g);
  if (_focused && _by_keys && _focused->_shown && _focused->popup().empty()) {
    // The ring stands outside the box and is drawn over all, so it is cut off here where a scroll
    // around the part cuts the part off, with room for the ring itself at the edge.
    if (const Rectangle seen = seen_in(*_focused); seen.overlaps(_focused->_box)) {
      const auto only = g.clipped(seen.grown(4));
      g.draw_rectangle(_focused->_box.grown(3), _theme->accent, 2, _theme->rounded + 3);
    }
  }

  const auto over = g.layer(1000);
  if (_focused && _focused->_shown && !_focused->popup().empty()) _focused->draw_popup(g);
  if (_open_menu || _card) _over.draw_all(g);
  if (_open_menu || _card) return; // no words over a menu or a card

  if (!is_seen(_telling) || _told_for < 0.45) return;
  const std::string words = _telling->_tooltip->get();
  if (words.empty()) return;
  const double size = std::round(_theme->text_size * 0.85);
  const Vector2 room = g.measure_text(words, size, 320);
  Rectangle box{_mouse.x + 14, _mouse.y + 20, std::ceil(room.x) + 20, std::ceil(room.y) + 12};
  if (box.right() > _size.x - 4) box.x = std::max(4.0, _size.x - 4 - box.width);
  if (box.bottom() > _size.y - 4) box.y = _mouse.y - box.height - 8;
  const auto appear = g.faded((_told_for - 0.45) * 8);
  g.fill_shadow(box.moved({0, 3}), colors::black.faded(0.35), 12, 6);
  g.fill_rectangle(box, _theme->raised, 6);
  g.draw_rectangle(box, _theme->line, 1, 6);
  g.draw_text(words, box.grown(0).moved({10, 0}), size, _theme->text, Align::Start);
}

void Interface::draw_boxes(Graphics& g) const {
  const Component* under = nullptr;
  const auto walk = [&](auto& self, const Component& c, int deep) -> void {
    if (!c._shown) return;
    g.draw_rectangle(c._box, Color::hue(deep * 67.0, 0.7).faded(0.8), 1);
    if (c._box.contains(_mouse)) under = &c;
    if (const auto* layout = dynamic_cast<const Layout*>(&c)) {
      for (const auto& each : layout->_children) self(self, *each, deep + 1);
    }
  };
  walk(walk, _root, 0);
  if (!under) return;
  const Rectangle& b = under->_box;
  std::string_view is = typeid(*under).name();
  if (is.starts_with("class ")) is.remove_prefix(6);
  if (is.starts_with("zen::")) is.remove_prefix(5);
  const std::string words = std::format("{}  {} x {}  at {}, {}", is, b.width, b.height, b.x, b.y);
  const double wide = g.measure_text(words, 14).x + 12;
  const double x = std::clamp(b.x, 0.0, std::max(0.0, _size.x - wide));
  const double y = b.y >= 22 ? b.y - 22 : std::min(b.bottom(), _size.y - 22);
  g.fill_rectangle(b, Color(91, 140, 255, 40));
  g.fill_rectangle({x, y, wide, 22}, Color(20, 22, 28, 235), 4);
  g.draw_text(words, {x + 6, y + 2}, 14, colors::white);
}

namespace {
/// How a part is called among those beside it, in what is kept: by its name, when it has one and is
/// the first of them that does, and else by its number.
std::string called(const Layout& in, std::size_t i, int number) {
  const std::string& name = in.child(i).name();
  for (std::size_t before = 0; !name.empty() && before < i; ++before)
    if (in.child(before).name() == name) return std::to_string(number);
  return name.empty() ? std::to_string(number) : "#" + name;
}
} // namespace

void Interface::keep(Component& c, Paths& p) {
  if (&c == _focused && p.into) p.at = p.path;
  if (p.from && p.path == p.at && (c.takes_focus() || c.focus_on_click())) p.found = &c;
  if (p.into) {
    p.into->inside(p.path, [&](Keeper& k) { c.keep(k); }, false);
  } else if (const Kept* own = p.from->find(p.path)) {
    Keeper k = Keeper::loading(*own);
    c.keep(k);
    ++p.placed;
  }
  if (auto* layout = dynamic_cast<Layout*>(&c)) {
    const std::size_t length = p.path.size();
    for (std::size_t i = 0; i < layout->_children.size(); ++i) {
      p.path += '.';
      p.path += p.by_number ? std::to_string(i) : called(*layout, i, layout->number_of(i));
      keep(*layout->_children[i], p);
      p.path.resize(length);
    }
  }
}

bool Interface::keep(Keeper& k) {
  // Who has the keyboard is kept twice: by the way to it, as its scrolls and carets are, and by its
  // place among those that can have it, which is all that a Zengine from before reads and wrote.
  std::vector<Component*> all;
  collect(_root, all);
  Paths p;
  std::int64_t place = -1;
  bool by_keys = _by_keys;
  if (k.is_saving()) {
    k.inside("parts", [&](Keeper& parts) { p.into = &parts, keep(_root, p); });
    const auto found = std::find(all.begin(), all.end(), _focused);
    if (_focused && found != all.end()) place = found - all.begin();
    k("focus", place);
    k("by_keys", by_keys);
    k("at", p.at);
    return true;
  }
  Kept parts(Kept::Map{}), at;
  k("parts", parts);
  k("focus", place);
  k("by_keys", by_keys);
  k("at", at);
  p.from = &parts, p.by_number = !at.as_text();
  if (at.as_text()) p.at = *at.as_text();
  keep(_root, p);
  _held = nullptr;
  _focused = !p.by_number ? p.found : place >= 0 && place < std::int64_t(all.size()) ? all[std::size_t(place)] : nullptr;
  _by_keys = by_keys;
  _started = true;
  return p.placed == parts.map()->size() && (p.by_number || p.at.empty() || p.found);
}

} // namespace zen
