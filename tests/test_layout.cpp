#include <zengine/bitmap.hpp>
#include <zengine/graphics.hpp>
#include <zengine/rehearsal.hpp>
#include <zengine/ui/interface.hpp>

#include <filesystem>
#include <fstream>

using namespace zen;

namespace {
struct Screen {
  Theme theme;
  Assets assets;
  Interface ui{&theme, &assets};
  Layout& root = ui.root();
  Screen& laid(double w = 400, double h = 300) {
    ui.lay_out({w, h}, 1.0 / 60);
    return *this;
  }
};
} // namespace

ZEN_TEST("a column stacks, spaces and fills") {
  Screen s;
  s.root.padding(10).spacing(5);
  auto& a = s.root.add<Space>().size(50, 20);
  auto& b = s.root.add<Space>().size(fill(), fill());
  auto& c = s.root.add<Space>().size(percent(50) - 10, fill(2)).align_self(Align::End);
  s.laid();
  ZEN_CHECK(a.box() == Rectangle(10, 10, 50, 20));
  ZEN_CHECK(b.box() == Rectangle(10, 35, 380, 83)); // a third of the 250 left over
  ZEN_CHECK(c.box() == Rectangle(210, 123, 180, 167));
}

ZEN_TEST("a row shares what is left and respects limits") {
  Screen s;
  auto& row = s.root.add<Layout>().horizontal().size(fill(), 100).align(Align::Center);
  auto& a = row.add<Space>().size(fill(), 10).max_width(50);
  auto& b = row.add<Space>().size(fill(), 20);
  auto& c = row.add<Space>().size(100, 30).margin({5, 0});
  s.laid();
  ZEN_CHECK(a.box() == Rectangle(0, 45, 50, 10));
  ZEN_CHECK(b.box() == Rectangle(50, 40, 240, 20));
  ZEN_CHECK(c.box() == Rectangle(295, 35, 100, 30));
}

ZEN_TEST("a layout is as big as what is in it") {
  Screen s;
  auto& menu = s.root.add<Layout>().padding(8).spacing(4).pin(Spot::Middle);
  auto& wide = menu.add<Button>("A long one");
  auto& narrow = menu.add<Button>("B").width(fill());
  s.laid();
  ZEN_CHECK_SAME(narrow.box().width, wide.box().width);
  ZEN_CHECK_SAME(menu.box().width, wide.box().width + 16);
  ZEN_CHECK_NEAR(menu.box().center().x, 200, 1);
  ZEN_CHECK_NEAR(menu.box().center().y, 150, 1);
  ZEN_CHECK_SAME(menu.box().height, wide.box().height * 2 + 20);
}

ZEN_TEST("words wrap, and what is below them moves down") {
  Screen s;
  auto& text = s.root.add<Text>("the quick brown fox jumps over the lazy dog");
  auto& after = s.root.add<Space>().size(10, 10);
  s.laid(1000);
  const double one = text.box().height;
  ZEN_CHECK_SAME(after.box().y, one);
  s.laid(150);
  ZEN_CHECK(text.box().height >= 3 * one - 2);
  ZEN_CHECK_SAME(after.box().y, text.box().height);
}

ZEN_TEST("a grid has even columns and rows as tall as they need") {
  Screen s;
  auto& grid = s.root.add<Layout>().grid(3).spacing(10).width(fill());
  std::vector<Component*> cells;
  for (int i = 0; i < 5; ++i) cells.push_back(&grid.add<Space>().size(fill(), i == 1 ? 40 : 20));
  s.laid(320);
  ZEN_CHECK(cells[1]->box() == Rectangle(110, 0, 100, 40));
  ZEN_CHECK(cells[4]->box() == Rectangle(110, 50, 100, 20));
  ZEN_CHECK_SAME(grid.box().height, 70.0);
}

ZEN_TEST("what is not shown takes no room, and pins hold to a spot") {
  Screen s;
  bool there = false;
  s.root.add<Space>().size(10, 50).shown_when(&there);
  auto& after = s.root.add<Space>().size(10, 10);
  auto& corner = s.root.add<Space>().size(30, 20).pin(Spot::BottomRight, {-5, -5});
  s.laid();
  ZEN_CHECK_SAME(after.box().y, 0.0);
  ZEN_CHECK(corner.box() == Rectangle(365, 275, 30, 20));
  there = true;
  s.laid();
  ZEN_CHECK_SAME(after.box().y, 50.0);
}

ZEN_TEST("live values are read again every time") {
  Screen s;
  int score = 1;
  std::string name = "Ada";
  auto& a = s.root.add<Text>("{}: {}", &name, &score);
  auto& b = s.root.add<Text>(&score);
  auto& c = s.root.add<Text>([&] { return score * 2; });
  s.laid();
  ZEN_CHECK_SAME(a.words(), std::string("Ada: 1"));
  score = 5, name = "Bo";
  s.laid();
  ZEN_CHECK_SAME(a.words(), std::string("Bo: 5"));
  ZEN_CHECK_SAME(b.words(), std::string("5"));
  ZEN_CHECK_SAME(c.words(), std::string("10"));
}

ZEN_TEST("live yes-or-no values take functions") {
  int n = 0;
  Live<bool> none([] { return false; });
  Live<bool> some([&] { return n > 0; });
  ZEN_CHECK(!none.get() && !some.get());
  n = 1;
  ZEN_CHECK(some.get());
}

ZEN_TEST("rows come and go with the list") {
  Screen s;
  std::vector<int> things{1, 2, 3};
  auto& list = s.root.add<Repeat>([&] { return things.size(); }, [&](Layout& row, int i) {
    row.add<Text>([&things, i] { return things.at(std::size_t(i)); });
  });
  s.laid();
  ZEN_CHECK_SAME(list.count(), std::size_t(3));
  things.resize(1);
  s.laid();
  ZEN_CHECK_SAME(list.count(), std::size_t(1));
  things = {7, 8, 9, 10};
  s.laid();
  ZEN_CHECK_SAME(list.count(), std::size_t(4));
}

ZEN_TEST("a layout deep and wide is laid out quickly") {
  Screen s;
  const auto fill_up = [](auto& self, Layout& l, int deep) -> void {
    for (int i = 0; i < 4; ++i) {
      if (deep == 0) l.add<Text>("word {}", i);
      else self(self, l.add<Layout>().padding(1).width(deep % 2 ? fit() : fill()).horizontal(), deep - 1);
    }
  };
  fill_up(fill_up, s.root, 5); // 4096 words, six layouts down
  const auto from = std::chrono::steady_clock::now();
  for (int i = 0; i < 10; ++i) s.laid(4000, 3000);
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() / 10;
  std::printf("    %.2f ms for 4096 words\n", ms);
#ifndef __SANITIZE_ADDRESS__ // checked code is many times slower, and says nothing of this
  ZEN_CHECK(ms < 200);
#endif
}

ZEN_TEST("a layout is arranged by the space its parent gives it, not by the window") {
  Screen s;
  auto& holder = s.root.add<Layout>().size(300, fill());
  auto& panel = holder.add<Layout>().size(fill(), fit()).spacing(10);
  panel.within({.to_width = 500}, {.arrangement = Arrangement::Column})
      .within({.from_width = 500}, {.max_width = 700, .arrangement = Arrangement::Row});
  auto& a = panel.add<Space>().size(100, 40);
  auto& b = panel.add<Space>().size(100, 40);
  s.laid(1000, 600);
  ZEN_CHECK_SAME(panel.ranges_holding(), std::uint64_t(1));
  ZEN_CHECK(b.box() == Rectangle(0, 50, 100, 40)); // below a, though the window is wide
  holder.width(800);
  s.laid(1000, 600);
  ZEN_CHECK_SAME(panel.ranges_holding(), std::uint64_t(2));
  ZEN_CHECK(b.box() == Rectangle(110, 0, 100, 40)); // beside a, in the same run
  ZEN_CHECK_SAME(panel.box().width, 700.0);         // and no wider than its range lets it be
  holder.width(300);
  s.laid(1000, 600);
  ZEN_CHECK(b.box() == Rectangle(0, 50, 100, 40));
  ZEN_CHECK_SAME(panel.box().width, 300.0);         // the plain look's limit is back
  (void)a;
}

ZEN_TEST("a range moves a component and sizes it, and when it no longer holds all of it goes "
         "back") {
  Screen s;
  s.root.spacing(0);
  auto& top = s.root.add<Space>().size(50, 50);
  auto& help = s.root.add<Space>().size(80, 30);
  help.within({.from_width = 600, .from_height = 400},
              {.width = Size(120), .pin = Spot::BottomRight, .offset = Vector2(-8, -12)});
  s.laid(400, 300);
  ZEN_CHECK(help.box() == Rectangle(0, 50, 80, 30)); // in the column, under the first
  s.laid(800, 600);
  ZEN_CHECK(help.box() == Rectangle(800 - 120 - 8, 600 - 30 - 12, 120, 30));
  s.laid(800, 300); // wide but not tall: the range needs both
  ZEN_CHECK(help.box() == Rectangle(0, 50, 80, 30));
  (void)top;
}

ZEN_TEST("a look that would undo the space it made stays, rather than swapping every frame") {
  Screen s;
  // The holder fits what is in it, so the panel's look makes the holder's space, and the ranges are
  // written so that each look's space calls for the other.
  auto& holder = s.root.add<Layout>().horizontal();
  auto& panel = holder.add<Layout>().size(400, 20);
  panel.within({.to_width = 300}, {.width = Size(400)})
      .within({.from_width = 300}, {.width = Size(200)});
  std::vector<std::uint64_t> seen;
  for (int i = 0; i < 8; ++i) s.laid(1000, 600), seen.push_back(panel.ranges_holding());
  ZEN_CHECK_SAME(seen[6], seen[7]);
  ZEN_CHECK_SAME(seen[5], seen[7]);
}

ZEN_TEST("two clicks close together are heard by the nearest that listens for a double click") {
  Screen s;
  int clicks = 0, doubles = 0;
  auto& area = s.root.add<Layout>().size(200, 100).on_double_click([&] { ++doubles; });
  auto& button = area.add<Button>("Go").on_click([&] { ++clicks; });
  s.laid();
  s.ui.click(button);
  s.ui.lay_out({400, 300}, 0.1);
  s.ui.click(button);
  ZEN_CHECK_SAME(clicks, 2);
  ZEN_CHECK_SAME(doubles, 1);
  s.ui.lay_out({400, 300}, 0.1);
  s.ui.click(button);
  s.ui.lay_out({400, 300}, 0.5); // too slow: a click, and the start of another double
  s.ui.click(button);
  ZEN_CHECK_SAME(clicks, 4);
  ZEN_CHECK_SAME(doubles, 1);
}

ZEN_TEST("the right button asks the nearest with a context what can be done, from where it was") {
  Screen s;
  Vector2 asked{-1, -1};
  auto& area = s.root.add<Layout>().size(200, 100).at({50, 50}).on_context([&](Vector2 at) { asked = at; });
  area.add<Text>("words");
  s.laid();
  Input raw, left;
  raw.step(1.0 / 60, {{Event::Kind::MouseMove, 0, {60, 60}}, {Event::Kind::MouseDown, std::int64_t(Mouse::Right), {60, 60}}});
  left = raw;
  s.ui.handle(raw, left);
  ZEN_CHECK(asked == Vector2(60, 60));
}

ZEN_TEST("a chosen look sits over the plain look and under the ranges, and may hide a part") {
  Screen s;
  auto& map = s.root.add<Space>().size(100, 50);
  auto& legend = s.root.add<Space>().size(40, 40);
  map.within({.from_width = 800}, {.height = Size(80)});
  s.laid(400, 300);
  map.choose_look(RangeLook{.width = Size(300), .height = Size(200)});
  legend.choose_look(RangeLook{.shown = false});
  s.laid(400, 300).laid(400, 300);
  ZEN_CHECK(map.box() == Rectangle(0, 0, 300, 200));
  ZEN_CHECK(!legend.shown());
  s.laid(900, 300); // the range over the chosen look
  ZEN_CHECK(map.box() == Rectangle(0, 0, 300, 80));
  map.choose_look(std::nullopt);
  legend.choose_look(std::nullopt);
  s.laid(400, 300).laid(400, 300);
  ZEN_CHECK(map.box() == Rectangle(0, 0, 100, 50));
  ZEN_CHECK(legend.shown());
  ZEN_CHECK(map.space() == Vector2(400, 300));
}

namespace {
/// Mouse and keys, a frame at a time, through the interface.
struct Hands {
  Screen& s;
  Input raw;
  void frame(std::vector<Event> events) {
    raw.step(1.0 / 60, events);
    Input left = raw;
    s.ui.handle(raw, left);
    s.ui.lay_out({400, 300}, 1.0 / 60);
  }
  void drag(Vector2 from, Vector2 to) {
    frame({{Event::Kind::MouseMove, 0, from}, {Event::Kind::MouseDown, std::int64_t(Mouse::Left), from}});
    frame({{Event::Kind::MouseMove, 0, to}});
    frame({{Event::Kind::MouseUp, std::int64_t(Mouse::Left), to}});
  }
  void keys(std::vector<Key> down) {
    std::vector<Event> e;
    for (Key k : down) e.push_back({Event::Kind::KeyDown, std::int64_t(k), {}});
    frame(e);
    std::vector<Event> up;
    for (Key k : down) up.push_back({Event::Kind::KeyUp, std::int64_t(k), {}});
    frame(up);
  }
};
} // namespace

ZEN_TEST("words asked to be chosen are chosen with the mouse and copied; others are not") {
  Screen s;
  auto& words = s.root.add<Text>("Hello wide world").at({20, 20}).selectable(true);
  auto& still = s.root.add<Text>("not this one").at({20, 100}); // as words are unless asked
  s.laid();
  Hands h{s};
  const Rectangle b = words.box();
  h.drag({b.left() + 1, b.center().y}, {b.left() + b.width / 2, b.center().y});
  ZEN_CHECK(!words.chosen().empty());
  ZEN_CHECK(std::string("Hello wide world").starts_with(words.chosen()));
  h.keys({Key::LeftCtrl, Key::C});
  const auto copied = s.ui.take_copied();
  ZEN_CHECK(copied.has_value());
  ZEN_CHECK_SAME(copied.value_or(""), words.chosen());
  h.keys({Key::LeftCtrl, Key::A});
  ZEN_CHECK_SAME(words.chosen(), std::string("Hello wide world"));
  const Rectangle c = still.box();
  h.drag({c.left() + 1, c.center().y}, {c.right() - 1, c.center().y});
  ZEN_CHECK(still.chosen().empty());
  ZEN_CHECK(words.chosen().empty()); // something else was pressed: what was chosen went
}

ZEN_TEST("words inside something clicked leave the click to it") {
  Screen s;
  int clicked = 0;
  auto& card = s.root.add<Layout>().padding(10).at({20, 20}).on_click([&] { ++clicked; });
  auto& words = card.add<Text>("a card's words").selectable(true);
  s.laid();
  Hands h{s};
  const Vector2 on = words.box().center();
  h.frame({{Event::Kind::MouseMove, 0, on}, {Event::Kind::MouseDown, std::int64_t(Mouse::Left), on}});
  h.frame({{Event::Kind::MouseUp, std::int64_t(Mouse::Left), on}});
  ZEN_CHECK_SAME(clicked, 1);
  ZEN_CHECK(words.chosen().empty());
}

ZEN_TEST("a row that wraps puts what does not fit on a new line, and its fills take the rest") {
  Screen s;
  auto& w = s.root.add<Layout>().wrap().spacing(10).line_spacing(4).size(250, fit());
  auto& a = w.add<Space>().size(100, 20);
  auto& b = w.add<Space>().size(100, 30);
  auto& c = w.add<Space>().size(100, 20); // 100 + 10 + 100 + 10 + 100 > 250: a line of its own
  auto& d = w.add<Space>().size(fill(), 10);
  s.laid();
  ZEN_CHECK(a.box() == Rectangle(0, 0, 100, 20));
  ZEN_CHECK(b.box() == Rectangle(110, 0, 100, 30));
  ZEN_CHECK(c.box() == Rectangle(0, 34, 100, 20)); // below the first line's tallest, and 4
  ZEN_CHECK(d.box() == Rectangle(110, 34, 140, 10)); // what its line has left
  ZEN_CHECK_SAME(w.box().height, 54.0);          // as tall as its lines
  // Wider, all on one line; narrower, one a line.
  w.width(500);
  s.laid();
  ZEN_CHECK(c.box() == Rectangle(220, 0, 100, 20));
  ZEN_CHECK(d.box().y == 0 && d.box().width == 170);
  w.width(120);
  s.laid();
  ZEN_CHECK(b.box() == Rectangle(0, 24, 100, 30));
  ZEN_CHECK(c.box() == Rectangle(0, 58, 100, 20));
  ZEN_CHECK(d.box() == Rectangle(110, 58, 10, 10)); // a fill by itself is as small as it can be
}

ZEN_TEST("a wrapped line gathers and aligns, and columns wrap too, by a range or by hand") {
  Screen s;
  auto& w = s.root.add<Layout>().wrap().spacing(10).size(250, fit())
                .gather(Align::Center).align(Align::End);
  auto& a = w.add<Space>().size(100, 20);
  auto& b = w.add<Space>().size(100, 30);
  auto& c = w.add<Space>().size(100, 20);
  s.laid();
  ZEN_CHECK(a.box() == Rectangle(20, 10, 100, 20)); // 210 of 250 in the middle; at the line's foot
  ZEN_CHECK(b.box() == Rectangle(130, 0, 100, 30));
  ZEN_CHECK(c.box() == Rectangle(75, 40, 100, 20)); // a line down: 30, and the spacing
  // Columns: each below the one before, a new column when the height runs out.
  auto& col = s.root.add<Layout>().wrap_down().spacing(5).size(fit(), 60).pin(Spot::TopRight);
  auto& x = col.add<Space>().size(40, 30);
  auto& y = col.add<Space>().size(20, 20);
  auto& z = col.add<Space>().size(30, 30);
  s.laid();
  ZEN_CHECK_SAME(col.box().width, 75.0); // two columns: 40, 5 and 30
  const double left = col.box().x;
  ZEN_CHECK(x.box() == Rectangle(left, 0, 40, 30));
  ZEN_CHECK(y.box() == Rectangle(left, 35, 20, 20));
  ZEN_CHECK(z.box() == Rectangle(left + 45, 0, 30, 30)); // past 60 down: the next column
  // A range makes a column wrap when its space is narrow.
  auto& r = s.root.add<Layout>().horizontal().spacing(10).size(fill(), fit());
  r.within(Range{.to_width = 300}, RangeLook{.arrangement = Arrangement::Wrap});
  for (int i = 0; i < 3; ++i) r.add<Space>().size(120, 10);
  s.laid(600, 300);
  ZEN_CHECK_SAME(r.box().height, 10.0);
  s.laid(260, 300);
  ZEN_CHECK_SAME(r.box().height, 30.0); // two lines: two of 120 and the third
  ZEN_CHECK(r.look_now().arrangement == Arrangement::Wrap);
}

ZEN_TEST("a long list builds only the rows that can be seen, as it is scrolled") {
  Screen s;
  auto& scroll = s.root.add<ScrollView>().size(fill(), 200);
  int made = 0;
  std::vector<int> dropped;
  auto& list = scroll.add<VirtualList>(Live<int>(10000), 20.0, [&made](Layout& row, int i) {
    ++made;
    row.add<Space>().size(fill(), 10).name(std::to_string(i));
  });
  list.on_dropped([&dropped](int i) { dropped.push_back(i); });
  for (int k = 0; k < 3; ++k) s.laid();
  ZEN_CHECK(list.built() <= 20u); // 200 / 20 seen, and 4 beyond below
  ZEN_CHECK_SAME(list.first_built(), 0);
  ZEN_CHECK_SAME(list.box().height, 200000.0); // the room of every row: the bar is true
  ZEN_CHECK(scroll.find("3") && scroll.find("3")->box().y == 60);
  // Far down: the rows there are built, those left above are let go.
  scroll.scroll_to({0, 100000});
  for (int k = 0; k < 60; ++k) s.laid(); // it glides there
  ZEN_CHECK(list.first_built() >= 4980 && list.last_built() <= 5025);
  ZEN_CHECK(list.built() <= 30u); // what is seen, 4 beyond each way, and what is not yet let go
  ZEN_CHECK(!dropped.empty() && dropped.front() == 0);
  const Component* row = scroll.find("5002");
  ZEN_CHECK(row && row->box().y == 5002 * 20 - 100000);
  ZEN_CHECK(made < 1000); // the rows passed on the way, not ten thousand
}

namespace {
/// One frame of what the player did, handled and laid out.
void did(Screen& s, Input& raw, std::vector<Event> events, double dt = 1.0 / 60) {
  raw.step(dt, std::move(events));
  Input left = raw;
  s.ui.handle(raw, left);
  s.ui.lay_out({400, 300}, dt);
}
Event at(Event::Kind k, Vector2 where, std::int64_t which = 0) { return {k, which, where}; }
Event key(Key k) { return {Event::Kind::KeyDown, std::int64_t(k), {}}; }
} // namespace

ZEN_TEST("a context menu offers what fits where it was opened, kept in the window, and closes") {
  Screen s;
  std::string done;
  Vector2 opened_at{-1, -1};
  auto& area = s.root.add<Layout>().size(fill(), fill());
  area.context_menu([&](Vector2 where) {
    opened_at = where;
    return std::vector<MenuItem>{{"Rename", [&] { done = "rename"; }},
                                 {"Take out", [&] { done = "take out"; }, false},
                                 {"Move here", [&] { done = "move"; }, true, true}};
  });
  s.laid();
  Input raw;
  const auto right = std::int64_t(Mouse::Right), left_button = std::int64_t(Mouse::Left);
  using K = Event::Kind;
  did(s, raw, {at(K::MouseMove, {390, 290}), at(K::MouseDown, {390, 290}, right)});
  did(s, raw, {at(Event::Kind::MouseUp, {390, 290}, right)});
  ZEN_CHECK(opened_at == Vector2(390, 290));
  Layout* menu = s.ui.open_menu_now();
  ZEN_CHECK(menu != nullptr);
  ZEN_CHECK(menu && menu->box().right() <= 400 && menu->box().bottom() <= 300); // kept inside
  // The arrow keys pass over what cannot be chosen; Enter chooses.
  did(s, raw, {key(Key::Down)});
  did(s, raw, {key(Key::Enter)});
  ZEN_CHECK_SAME(done, std::string("move"));
  ZEN_CHECK(s.ui.open_menu_now() == nullptr);
  // Opened again: a press outside closes it and does nothing else; so does Escape.
  did(s, raw, {at(Event::Kind::MouseDown, {100, 100}, right)});
  did(s, raw, {at(Event::Kind::MouseUp, {100, 100}, right)});
  ZEN_CHECK(s.ui.open_menu_now() != nullptr);
  done.clear();
  did(s, raw, {at(K::MouseMove, {5, 5}), at(K::MouseDown, {5, 5}, left_button)});
  did(s, raw, {at(Event::Kind::MouseUp, {5, 5}, left_button)});
  ZEN_CHECK(s.ui.open_menu_now() == nullptr && done.empty());
  did(s, raw, {at(Event::Kind::MouseDown, {100, 100}, right)});
  did(s, raw, {at(Event::Kind::MouseUp, {100, 100}, right)});
  // A click on an item chooses it.
  const Rectangle first = s.ui.open_menu_now()->child(0).box();
  did(s, raw, {at(K::MouseMove, first.center()), at(K::MouseDown, first.center(), left_button)});
  did(s, raw, {at(Event::Kind::MouseUp, first.center(), left_button)});
  ZEN_CHECK_SAME(done, std::string("rename"));
  did(s, raw, {at(Event::Kind::MouseDown, {100, 100}, right)});
  did(s, raw, {key(Key::Escape)});
  ZEN_CHECK(s.ui.open_menu_now() == nullptr);
}

ZEN_TEST("a hover card is built when the mouse rests on what has one, and goes when it leaves") {
  Screen s;
  int built = 0;
  auto& tower = s.root.add<Space>().size(100, 40).hover_card([&](Layout& card) {
    ++built;
    card.add<Text>("Archer").text_size(18);
    card.add<Text>("Range 120, damage 9").faint();
  });
  s.root.add<Space>().size(100, 40);
  s.laid();
  Input raw;
  did(s, raw, {at(Event::Kind::MouseMove, {50, 20})});
  ZEN_CHECK(s.ui.card_now() == nullptr); // not yet: it has not rested
  for (int i = 0; i < 40; ++i) did(s, raw, {});
  ZEN_CHECK(s.ui.card_now() != nullptr);
  ZEN_CHECK_SAME(built, 1);
  ZEN_CHECK(s.ui.card_now() && s.ui.card_now()->box().x >= 50); // beside the mouse
  for (int i = 0; i < 10; ++i) did(s, raw, {});
  ZEN_CHECK_SAME(built, 1); // built once while it stays
  did(s, raw, {at(Event::Kind::MouseMove, {50, 60})});
  ZEN_CHECK(s.ui.card_now() == nullptr);
  (void)tower;
}

ZEN_TEST("a scroll says how far it can go and whether it is at its end") {
  Screen s;
  auto& scroll = s.root.add<ScrollView>().size(200, 100);
  for (int i = 0; i < 10; ++i) scroll.add<Space>().size(fill(), 30);
  s.laid();
  ZEN_CHECK_SAME(scroll.furthest().y, 200.0); // 300 of words in 100 of room
  ZEN_CHECK(!scroll.at_end());
  scroll.scroll_to_end();
  s.laid();
  ZEN_CHECK(scroll.at_end());
  scroll.scroll_to({0, 150});
  ZEN_CHECK(!scroll.at_end());
}

ZEN_TEST("a fold shows what is in it while open, and its heading opens and closes it") {
  Screen s;
  bool open = true;
  auto& fold = s.root.add<Fold>("Group", &open);
  auto& in = fold.inside();
  in.add<Text>("one");
  in.add<Text>("two");
  s.root.add<Text>("after");
  s.laid();
  const double tall = fold.box().height;
  ZEN_CHECK(in.box().height > 20);
  s.ui.click(fold.child(0)); // the heading
  ZEN_CHECK(!open);
  s.laid();
  ZEN_CHECK(fold.box().height < tall - 20); // what is in it takes no room while closed
  ZEN_CHECK(s.root.child(1).box().y < fold.box().y + tall - 20); // what is after moves up
  s.ui.click(fold.child(0));
  ZEN_CHECK(open);
  s.laid();
  ZEN_CHECK_SAME(fold.box().height, tall);
}

ZEN_TEST("a theme of its own passes to all inside it, follows its change, and goes when taken off") {
  Screen s;
  Color fill(10, 120, 90);
  auto& box = s.root.add<Layout>().retheme([&](Theme& t) { t.raised = fill; });
  auto& inside = box.add<Layout>().add<Button>("In");
  auto& outside = s.root.add<Button>("Out");
  s.laid();
  ZEN_CHECK(inside.color_now() == fill);
  ZEN_CHECK(outside.color_now() == s.theme.raised);
  fill = Color(200, 40, 40);
  s.laid();
  ZEN_CHECK(inside.color_now() == fill);
  auto& words = box.add<Text>("w");
  box.retheme([](Theme& t) { t.text = Color(1, 2, 3); });
  s.laid();
  ZEN_CHECK(words.color_now() == Color(1, 2, 3));
  ZEN_CHECK(inside.color_now() == s.theme.raised);
  box.retheme(nullptr);
  s.laid();
  ZEN_CHECK(words.color_now() == s.theme.text);
  box.background(Color(4, 5, 6));
  s.laid();
  ZEN_CHECK(box.background_now() == Color(4, 5, 6) && box.border_now() == colors::clear);
}

ZEN_TEST("what a part offers for all inside it comes under a part's own menu, alone, or over nothing") {
  Screen s;
  std::string asked;
  s.root.offer_inside([&](Component& part, Vector2) {
    asked = part.name().empty() ? "(root)" : part.name();
    return std::vector<MenuItem>{{"Theme this part", [] {}}};
  });
  s.root.add<Space>().size(100, 40).name("own").context_menu([](Vector2) {
    return std::vector<MenuItem>{{"Rename", [] {}}};
  });
  s.root.add<Space>().size(100, 40).name("plain").on_click([] {});
  s.laid();
  Input raw;
  const auto right = std::int64_t(Mouse::Right);
  using K = Event::Kind;
  const auto right_click = [&](Vector2 p) {
    did(s, raw, {at(K::MouseMove, p), at(K::MouseDown, p, right)});
    did(s, raw, {at(K::MouseUp, p, right)});
  };
  right_click({50, 20});
  Layout* menu = s.ui.open_menu_now();
  ZEN_CHECK_SAME(asked, std::string("own"));
  ZEN_CHECK(menu && menu->count() == 3); // its own, a line, then what is offered inside
  ZEN_CHECK(menu && menu->child(0).words() == "Rename" && menu->child(2).words() == "Theme this part");
  did(s, raw, {key(Key::Escape)});
  right_click({50, 60});
  menu = s.ui.open_menu_now();
  ZEN_CHECK_SAME(asked, std::string("plain"));
  ZEN_CHECK(menu && menu->count() == 1 && menu->child(0).words() == "Theme this part");
  did(s, raw, {key(Key::Escape)});
  right_click({300, 250}); // nothing there covers: the root is asked, and does not take the mouse
  ZEN_CHECK_SAME(asked, std::string("(root)"));
  ZEN_CHECK(s.ui.open_menu_now() != nullptr);
}

ZEN_TEST("a list that gets shorter while it is open goes on with the rows that are left") {
  Screen s;
  Choices choices;
  for (int i = 0; i < 30; ++i) choices.push_back(std::format("choice {}", i));
  int chosen = 28;
  auto& list = s.root.add<DropDown>(&choices, &chosen);
  s.laid();
  Hands h{s};
  const auto drawn = [&] {
    Graphics g({400, 300}, &s.assets);
    s.ui.draw(g);
    std::string out;
    for (const Mark& m : read_ink(g.take_ink())) out += m.text + "\n";
    return out;
  };
  const Vector2 on = list.box().center();
  h.frame({{Event::Kind::MouseMove, 0, on}, {Event::Kind::MouseDown, std::int64_t(Mouse::Left), on}});
  h.frame({{Event::Kind::MouseUp, std::int64_t(Mouse::Left), on}});
  ZEN_CHECK(drawn().find("choice 27\n") != std::string::npos);
  choices.resize(10);
  s.laid();
  const std::string now = drawn();
  ZEN_CHECK(now.find("choice 9\n") != std::string::npos && now.find("choice 1\n") == std::string::npos);
  h.frame({{Event::Kind::KeyDown, std::int64_t(Key::Enter)}});
  ZEN_CHECK_SAME(chosen, 9); // the last there is, in place of the one that went
  choices.clear();
  s.laid();
  (void)drawn();
}

ZEN_TEST("what is hidden under a resting mouse is asked for no more words, and its card goes") {
  Screen s;
  // Each part is about an item. Once that is gone, nothing may ask about it.
  bool there = true, whole = true;
  int asked_of_nothing = 0;
  const auto about = [&] { return asked_of_nothing += !there, std::string("ten paces"); };
  auto& bag = s.root.add<Layout>().shown_when([&] { return whole; });
  auto& rope = bag.add<Text>("rope").shown_when([&] { return there; }).tooltip(about);
  auto& lamp = s.root.add<Space>().size(100, 40).shown_when([&] { return there; }).hover_card([&](Layout& card) {
    card.add<Text>(about);
  });
  s.laid();
  Input raw;
  const auto words = [&] {
    Graphics g({400, 300}, &s.assets);
    s.ui.draw(g);
    std::string out;
    for (const Mark& m : read_ink(g.take_ink()))
      if (m.text == "ten paces") out += m.text;
    return out;
  };
  const auto rest_on = [&](const Component& c) {
    did(s, raw, {at(Event::Kind::MouseMove, c.box().center())});
    for (int i = 0; i < 40; ++i) did(s, raw, {});
    return words();
  };
  for (const Component* c : {static_cast<const Component*>(&rope), static_cast<const Component*>(&lamp)}) {
    ZEN_CHECK_SAME(rest_on(*c), std::string("ten paces"));
    there = false;
    did(s, raw, {});
    ZEN_CHECK_SAME(words(), std::string());
    there = true;
    did(s, raw, {at(Event::Kind::MouseMove, {390, 290})});
  }
  // Hidden with all that is around it, it is as gone.
  ZEN_CHECK_SAME(rest_on(rope), std::string("ten paces"));
  whole = false, there = false;
  did(s, raw, {});
  ZEN_CHECK_SAME(words(), std::string());
  ZEN_CHECK_SAME(asked_of_nothing, 0);
}

ZEN_TEST("a tooltip shows on words, a bar and a picture, and takes no click from what is under them") {
  Screen s;
  int clicked = 0;
  auto& card = s.root.add<Layout>().on_click([&] { ++clicked; });
  Component* all[] = {&card.add<Text>("words").tooltip("why words"),
                      &card.add<Bar>(0.5).tooltip("why a bar"),
                      &s.root.add<Image>("none.png").size(50, 50).tooltip("why a picture")};
  auto& plain = s.root.add<Button>("no reason");
  s.laid();
  Input raw;
  const auto rest_on = [&](const Component& c) {
    did(s, raw, {at(Event::Kind::MouseMove, c.box().center())});
    for (int i = 0; i < 40; ++i) did(s, raw, {});
    Graphics g({400, 300}, &s.assets);
    s.ui.draw(g);
    std::string out;
    for (const Mark& m : read_ink(g.take_ink()))
      if (m.text.starts_with("why")) out += m.text;
    return out;
  };
  ZEN_CHECK_SAME(rest_on(*all[0]), std::string("why words"));
  ZEN_CHECK_SAME(rest_on(*all[1]), std::string("why a bar"));
  ZEN_CHECK_SAME(rest_on(*all[2]), std::string("why a picture"));
  ZEN_CHECK_SAME(rest_on(plain), std::string());

  Hands h{s};
  const auto click = [&](Vector2 on) {
    h.frame({{Event::Kind::MouseMove, 0, on}, {Event::Kind::MouseDown, std::int64_t(Mouse::Left), on}});
    h.frame({{Event::Kind::MouseUp, std::int64_t(Mouse::Left), on}});
  };
  click(all[0]->box().center());
  ZEN_CHECK_SAME(clicked, 1); // the card has it, as it does without the tooltip
  Input before;
  before.step(1.0 / 60, {{Event::Kind::MouseDown, std::int64_t(Mouse::Left), all[2]->box().center()}});
  Input left = before;
  s.ui.handle(before, left);
  ZEN_CHECK(left.clicked()); // and the game has the click on a picture that lies over it
}

ZEN_TEST("a picture keeps its shape unless it is given both sizes") {
  const std::filesystem::path folder =
      std::filesystem::temp_directory_path() / std::format("zengine-test-{}", std::uintptr_t(&folder));
  std::filesystem::create_directories(folder);
  {
    const std::string png = write_png(Bitmap(40, 20));
    std::ofstream(folder / "wide.png", std::ios::binary).write(png.data(), std::streamsize(png.size()));
  }
  Screen s;
  s.assets = Assets(folder);
  const auto drawn = [&](const Component& c) {
    Graphics g({400, 300}, &s.assets);
    s.ui.draw(g);
    for (const Mark& m : read_ink(g.take_ink()))
      if (m.kind == Mark::Kind::Image && c.box().contains(m.box.center())) return m.box.size();
    return Vector2{};
  };
  const auto put = [&](Size w, Size h) {
    s.root.clear();
    auto& image = s.root.add<Image>("wide.png").size(w, h);
    s.laid();
    return std::pair{image.box().size(), drawn(image)};
  };
  const auto as_told = [](double w, double h) { return std::pair{Vector2(w, h), Vector2(w, h)}; };
  ZEN_CHECK(put(fit(), fit()) == as_told(40, 20));
  ZEN_CHECK(put(100, fit()) == as_told(100, 50));
  ZEN_CHECK(put(fit(), 100) == as_told(200, 100));
  ZEN_CHECK(put(100, 100) == as_told(100, 100)); // both, so it is stretched
  ZEN_CHECK(put(fit(), 250) == std::pair(Vector2(400, 250), Vector2(400, 200))); // no wider than there is room
  ZEN_CHECK(put(fit(), fill()).second == Vector2(40, 20));
  std::error_code ignored;
  std::filesystem::remove_all(folder, ignored);
}

ZEN_TEST("a fold in a box that cannot be used stays as it is") {
  Screen s;
  bool open = false, usable = false;
  auto& box = s.root.add<Layout>().width(200).enabled_when(&usable);
  auto& fold = box.add<Fold>("Group", &open);
  s.laid();
  Hands h{s};
  const Vector2 on = fold.child(0).box().center();
  const auto click = [&] {
    h.frame({{Event::Kind::MouseMove, 0, on}, {Event::Kind::MouseDown, std::int64_t(Mouse::Left), on}});
    h.frame({{Event::Kind::MouseUp, std::int64_t(Mouse::Left), on}});
  };
  click();
  ZEN_CHECK(!open);
  usable = true;
  s.laid();
  click();
  ZEN_CHECK(open);
}

ZEN_TEST("what is hidden with the box around it lets go of the keyboard, and its list is not drawn") {
  Screen s;
  bool open = true;
  std::string words;
  Choices choices{"low", "high"};
  int chosen = 0;
  auto& panel = s.root.add<Layout>().shown_when(&open);
  auto& box = panel.add<TextBox>(&words).on_enter([&] { open = false; });
  auto& list = panel.add<DropDown>(&choices, &chosen);
  s.laid();
  Hands h{s};
  const auto typed = [](std::string t) { return Event{Event::Kind::Typed, 0, {}, std::move(t)}; };
  box.focus();
  h.frame({typed("hi")});
  h.frame({key(Key::Enter)});
  ZEN_CHECK(!box.focused() && !s.ui.wants_words());
  h.raw.step(1.0 / 60, {key(Key::W), typed("w")});
  Input left = h.raw;
  s.ui.handle(h.raw, left);
  ZEN_CHECK(left.pressed(Key::W)); // the game's again
  ZEN_CHECK_SAME(words, std::string("hi"));

  open = true;
  s.laid();
  const Vector2 on = list.box().center();
  h.frame({at(Event::Kind::MouseMove, on), at(Event::Kind::MouseDown, on)});
  h.frame({at(Event::Kind::MouseUp, on)});
  const auto drawn = [&] {
    Graphics g({400, 300}, &s.assets);
    s.ui.draw(g);
    std::string out;
    for (const Mark& m : read_ink(g.take_ink())) out += m.text + "\n";
    return out;
  };
  ZEN_CHECK(drawn().find("high") != std::string::npos);
  open = false;
  s.laid();
  ZEN_CHECK(drawn().find("high") == std::string::npos);
}

ZEN_TEST("a part hidden or made unusable while held is let go, and the press is nobody else's") {
  struct Handle : Component {
    std::string told;
    void on_press(Vector2) override { told += 'p'; }
    void on_drag(Vector2) override { told += 'd'; }
    void on_release(Vector2) override { told += 'r'; }
    void on_clicked() override { told += 'c'; }
    bool covers() const override { return true; }
  };
  const Vector2 from{20, 10}, to{80, 10};
  enum { Itself, Around, Unusable };
  for (const int how : {Itself, Around, Unusable}) {
    Screen s;
    bool gone = false;
    double value = 0;
    int below = 0;
    s.root.stacked();
    s.root.add<Space>().size(100, 60).on_click([&] { ++below; });
    auto& box = s.root.add<Layout>().shown_when([&] { return how != Around || !gone; });
    const auto part = [&](Component& c) {
      c.size(100, 30).shown_when([&] { return how != Itself || !gone; });
      c.enabled_when([&] { return how != Unusable || !gone; });
    };
    auto& slider = box.add<Slider>(&value, 0, 100);
    auto& handle = box.add<Handle>();
    part(slider), part(handle);
    s.laid();
    Input raw, game; // the game's own, which goes without what the parts use from frame to frame
    const auto frame = [&](std::vector<Event> events) {
      raw.step(1.0 / 60, events), game.step(1.0 / 60, events);
      s.ui.handle(raw, game);
      s.laid();
    };
    for (Component* c : {static_cast<Component*>(&slider), static_cast<Component*>(&handle)}) {
      const Vector2 down{0, c->box().y};
      frame({at(Event::Kind::MouseMove, from + down), at(Event::Kind::MouseDown, from + down)});
      ZEN_CHECK(c->held());
      const double was = value;
      gone = true;
      frame({});
      ZEN_CHECK(!c->held());
      frame({at(Event::Kind::MouseMove, to + down)});
      ZEN_CHECK_SAME(value, was);
      ZEN_CHECK(!game.held(Mouse::Left));
      gone = false; // back before the button is let go, it is still not held
      frame({});
      frame({at(Event::Kind::MouseMove, from + down)});
      gone = true;
      frame({});
      frame({at(Event::Kind::MouseUp, from + down)});
      ZEN_CHECK(!game.released(Mouse::Left));
      ZEN_CHECK_SAME(value, was);
      gone = false;
      frame({});
    }
    ZEN_CHECK_SAME(handle.told, std::string("pd")); // the frame in which it went, and no more
    ZEN_CHECK_SAME(below, 0);
  }
}

ZEN_TEST("a scroll hidden while its bar is dragged glides again when it is back") {
  Screen s;
  bool there = true;
  auto& scroll = s.root.add<ScrollView>().size(200, 100).shown_when(&there);
  auto& tall = scroll.add<Space>().size(20, 1000);
  s.laid();
  Hands h{s};
  const Vector2 on{195, 5};
  h.frame({at(Event::Kind::MouseMove, on), at(Event::Kind::MouseDown, on)});
  there = false;
  h.frame({});
  h.frame({at(Event::Kind::MouseUp, on)});
  there = true;
  h.frame({});
  scroll.scroll_to({0, 500});
  h.frame({});
  ZEN_CHECK(tall.box().y < 0 && tall.box().y > -400); // on its way, and not there at once
}

ZEN_TEST("a long list that is cleared, or whose row takes itself out, builds its rows again") {
  Screen s;
  int many = 5;
  std::string says = "old";
  std::vector<int> dropped;
  auto& list = s.root.add<ScrollView>().size(fill(), 200).add<VirtualList>(&many, 20.0, [&](Layout& row, int i) {
    row.add<Button>("{} {}", says, i).name(std::to_string(i)).on_click([&row] { row.remove(); });
  });
  list.on_dropped([&dropped](int i) { dropped.push_back(i); });
  s.laid().laid();
  says = "new";
  s.ui.click(*list.find("2"));
  ZEN_CHECK_SAME(list.built(), std::size_t(4));
  s.laid();
  ZEN_CHECK(dropped == std::vector<int>{2});
  ZEN_CHECK_SAME(list.built(), std::size_t(5));
  ZEN_CHECK(list.find("2") && list.find("2")->words() == "new 2" && list.find("2")->box().y == 40);
  ZEN_CHECK(list.find("3") && list.find("3")->words() == "old 3");
  dropped.clear();
  list.clear();
  ZEN_CHECK_SAME(list.built(), std::size_t(0));
  s.laid();
  std::sort(dropped.begin(), dropped.end());
  ZEN_CHECK(dropped == (std::vector<int>{0, 1, 2, 3, 4}));
  ZEN_CHECK_SAME(list.count(), std::size_t(5));
  ZEN_CHECK(list.find("0") && list.find("0")->words() == "new 0");
}

ZEN_TEST("a row that takes itself out leaves a row for each thing there is, in order") {
  Screen s;
  std::vector<std::string> things{"a", "b", "c"};
  int read_past = 0;
  auto& list = s.root.add<Repeat>([&] { return things.size(); }, [&](Layout& row, int i) {
    row.name(std::to_string(i));
    row.add<Button>([&, i] {
         const bool there = std::size_t(i) < things.size();
         read_past += !there;
         return there ? things[std::size_t(i)] : std::string("nothing");
       })
        .on_click([&, i] {
          things.erase(things.begin() + i);
          row.remove();
        });
  });
  s.laid();
  const auto rows = [&] {
    std::string out;
    double below = -1;
    for (std::size_t i = 0; i < list.count(); ++i) {
      auto& row = static_cast<Layout&>(list.child(i));
      ZEN_CHECK(row.box().y > below);
      below = row.box().y;
      out += row.name() + row.child(0).words() + " ";
    }
    return out;
  };
  const Component* first = &list.child(0);
  Hands h{s};
  const Vector2 on = list.child(1).box().center();
  h.frame({at(Event::Kind::MouseMove, on), at(Event::Kind::MouseDown, on)});
  h.frame({at(Event::Kind::MouseUp, on)}); // out while its own click is answered
  ZEN_CHECK_SAME(rows(), std::string("0a 1c "));
  ZEN_CHECK(&list.child(0) == first); // which nothing happened to
  things = {"a", "b", "c", "d"};
  s.laid();
  ZEN_CHECK_SAME(rows(), std::string("0a 1b 2c 3d "));
  // Taken out while the list is as long as it was: each is built again where it stood.
  list.child(2).remove(), list.child(0).remove();
  s.laid();
  ZEN_CHECK_SAME(rows(), std::string("0a 1b 2c 3d "));
  list.child(3).remove(), things.pop_back();
  s.laid();
  ZEN_CHECK_SAME(rows(), std::string("0a 1b 2c "));
  list.clear();
  ZEN_CHECK_SAME(list.count(), std::size_t(0));
  s.laid();
  ZEN_CHECK_SAME(rows(), std::string("0a 1b 2c "));
  ZEN_CHECK_SAME(read_past, 0);
}

ZEN_TEST("what is added to a Repeat beside its rows is not a row, and stays") {
  Screen s;
  int many = 2;
  auto& list = s.root.add<Repeat>(&many, [](Layout& row, int i) { row.add<Text>("{}", i); });
  list.add<Text>("head");
  s.laid();
  list.add<Text>("foot");
  const auto all = [&] {
    s.laid();
    std::string out;
    for (std::size_t i = 0; i < list.count(); ++i) {
      const auto* row = dynamic_cast<Layout*>(&list.child(i));
      out += (row ? row->child(0) : list.child(i)).words() + " ";
    }
    return out;
  };
  ZEN_CHECK_SAME(all(), std::string("head 0 1 foot "));
  many = 3;
  ZEN_CHECK_SAME(all(), std::string("head 0 1 2 foot "));
  list.child(1).remove();
  ZEN_CHECK_SAME(all(), std::string("head 0 1 2 foot "));
  many = 1;
  ZEN_CHECK_SAME(all(), std::string("head 0 foot "));
}

ZEN_TEST("a list that is hidden is not asked how long it is, and has the rows it needs when it is back") {
  Screen s;
  bool there = true;
  int many = 3, asked_of_nothing = 0;
  const auto how_many = [&] { return asked_of_nothing += !there, many; };
  const auto row = [](Layout& r, int i) { r.add<Text>("row {}", i); };
  auto& all = s.root.add<Repeat>(how_many, row).shown_when(&there);
  auto& seen = s.root.add<ScrollView>().size(fill(), 100).add<VirtualList>(how_many, 20.0, row).shown_when(&there);
  s.laid();
  there = false;
  s.laid().laid();
  ZEN_CHECK_SAME(asked_of_nothing, 0);
  there = true, many = 2;
  s.laid();
  ZEN_CHECK_SAME(all.count(), std::size_t(2));
  ZEN_CHECK_SAME(seen.count(), std::size_t(2));
  ZEN_CHECK(all.box().height > 0 && seen.box().height == 40);
}

ZEN_TEST("a part moves on from the picture after the one it is first placed in, however small it is") {
  struct Grows : Component {
    int moved = 0;
    double tall = 0;
    double fit_width(double) override { return tall; }
    double fit_height(double) override { return tall; }
    void update(double) override { ++moved, tall += 5; }
    void draw(Graphics&) override {}
  };
  Screen s;
  auto& grows = s.root.add<Grows>();
  s.laid();
  ZEN_CHECK_SAME(grows.moved, 0);
  s.laid().laid();
  ZEN_CHECK_SAME(grows.moved, 2);
  auto& late = s.root.add<Grows>(); // made while the interface runs
  s.laid();
  ZEN_CHECK_SAME(late.moved, 0);
  s.laid();
  ZEN_CHECK_SAME(late.moved, 1);
}

ZEN_TEST("a part is not asked for its value any more in the picture it is hidden in") {
  Screen s;
  bool there = true, ticked = false;
  std::string words = "abcdef";
  auto& panel = s.root.add<Layout>().shown_when(&there);
  auto& box = panel.add<TextBox>(&words);
  panel.add<CheckBox>("", &ticked);
  s.laid();
  Hands h{s};
  box.focus();
  h.keys({Key::End});
  // What stands there now is not theirs to see: it stands for a value that is gone.
  there = false, words = "", ticked = true;
  s.ui.lay_out({400, 300}, 0.1); // long enough for a tick to fade in
  there = true, words = "abcdef", ticked = false;
  s.ui.lay_out({400, 300}, 0);
  Graphics g({400, 300}, &s.assets);
  s.ui.draw(g);
  for (const Mark& m : read_ink(g.take_ink())) ZEN_CHECK(m.kind != Mark::Kind::Line && m.kind != Mark::Kind::Shape);
  box.focus();
  h.frame({Event{Event::Kind::Typed, 0, {}, "x"}});
  ZEN_CHECK_SAME(words, std::string("abcdefx"));
}

ZEN_TEST("words that change under a caret or a choice leave neither in the middle of a character") {
  Screen s;
  std::string words;
  const auto put = [&](std::string_view typed, std::string_view sign) {
    if (const auto i = words.find(typed); i != words.npos) words.replace(i, typed.size(), sign);
  };
  auto& box = s.root.add<TextBox>(&words).on_change([&] {
    put(":)", "\xF0\x9F\x99\x82");
    put("->", "\xE2\x86\x92");
  });
  std::string told = "abcdef";
  auto& text = s.root.add<Text>(&told).selectable(true);
  s.laid();
  Hands h{s};
  const auto typed = [](std::string t) { return Event{Event::Kind::Typed, 0, {}, std::move(t)}; };
  box.focus();
  for (const char* c : {"h", "i", ":", ")", "!", "-", ">", "b"}) h.frame({typed(c)});
  ZEN_CHECK(words == "hi\xF0\x9F\x99\x82!\xE2\x86\x92" "b");
  for (int i = 0; i < 4; ++i) h.keys({Key::Backspace});
  ZEN_CHECK_SAME(words, std::string("hi"));
  // The game puts other words there, and the caret after the second byte is in the middle of one.
  words = "d\xC3\xA9j\xC3\xA0";
  s.laid();
  h.frame({typed("x")});
  ZEN_CHECK(words == "d\xC3\xA9xj\xC3\xA0");

  text.focus();
  s.laid();
  text.choose(1, 4);
  told = "\xC3\xA9\xC3\xA9\xE2\x86\x92";
  s.laid();
  ZEN_CHECK(text.chosen() == "\xC3\xA9");
}

ZEN_TEST("a text box whose on_change shortens its words goes on from their end") {
  Screen s;
  std::string words = "abcdef";
  auto& box = s.root.add<TextBox>(&words).on_change([&] { words.resize(std::min<std::size_t>(words.size(), 1)); });
  s.laid();
  Hands h{s};
  const auto down = [](Key k) { return Event{Event::Kind::KeyDown, std::int64_t(k)}; };
  const auto typed = [](std::string t) { return Event{Event::Kind::Typed, 0, {}, std::move(t)}; };
  box.focus();
  h.frame({down(Key::End)});
  h.frame({down(Key::Backspace), typed("z")}); // both in one frame
  ZEN_CHECK_SAME(words, std::string("a"));
  words = "abcdef";
  h.frame({down(Key::LeftCtrl), down(Key::A)});
  h.frame({down(Key::Delete), down(Key::X)}); // Ctrl is still down
  h.frame({{Event::Kind::KeyUp, std::int64_t(Key::LeftCtrl)}});
  words = "abcdef";
  h.frame({down(Key::End)});
  h.frame({down(Key::Backspace), down(Key::Delete), {Event::Kind::Pasted, 0, {}, "yy"}});
  ZEN_CHECK_SAME(words, std::string("a"));
}

ZEN_TEST("a long list has its rows in order, so Tab goes from each to the one below it") {
  Screen s;
  auto& scroll = s.root.add<ScrollView>().size(fill(), fill());
  auto& list = scroll.add<VirtualList>(Live<int>(100), 40.0, [](Layout& row, int i) {
    row.add<Button>("{}", i);
  });
  s.laid().laid();
  // Down, and part of the way back: what is built last stands above what was there.
  for (const double to : {2000.0, 1000.0}) {
    scroll.scroll_to({0, to});
    for (int k = 0; k < 60; ++k) s.laid();
  }
  Hands h{s};
  int before = list.first_built() - 1;
  for (std::size_t i = 0; i < list.built(); ++i) {
    h.keys({Key::Tab});
    ZEN_CHECK_SAME(s.ui.focused()->words(), std::to_string(++before));
  }
}

ZEN_TEST("Tab brings what it reaches into view, also in a scroll within a scroll, and mid-glide") {
  Screen s;
  auto& outer = s.root.add<ScrollView>().size(fill(), fill());
  outer.add<Space>().height(500);
  auto& inner = outer.add<ScrollView>().size(fill(), 120);
  for (int i = 0; i < 20; ++i) inner.add<Button>("in {}", i).height(40);
  outer.add<Space>().height(500);
  outer.add<Button>("last").height(40);
  s.laid().laid();
  Hands h{s};
  const auto rest = [&] { for (int k = 0; k < 60; ++k) s.laid(); };
  const auto seen = [&](const Rectangle& in) {
    const Rectangle b = s.ui.focused()->box();
    return b.top() >= in.top() && b.bottom() <= in.bottom();
  };
  const Rectangle window{0, 0, 400, 300};
  for (int i = 0; i < 20; ++i) {
    h.keys({Key::Tab});
    rest();
    ZEN_CHECK(seen(window) && seen(inner.box()));
  }
  h.keys({Key::Tab});
  rest();
  ZEN_CHECK_SAME(s.ui.focused()->words(), std::string("last"));
  ZEN_CHECK(seen(window));
  h.keys({Key::LeftShift, Key::Tab}); // back up to the last in the inner one
  rest();
  ZEN_CHECK(seen(window) && seen(inner.box()));

  // What is in view now and is about to be scrolled away is brought back.
  inner.scroll_to({});
  h.keys({Key::LeftShift, Key::Tab});
  rest();
  ZEN_CHECK_SAME(s.ui.focused()->words(), std::string("in 18"));
  ZEN_CHECK(seen(window) && seen(inner.box()));
}

ZEN_TEST("the ring around what has the keyboard goes out of view with it") {
  Screen s;
  s.root.add<Text>("a heading").height(60);
  auto& scroll = s.root.add<ScrollView>().size(fill(), 100);
  for (int i = 0; i < 10; ++i) scroll.add<Button>("{}", i).height(40);
  s.laid();
  Hands{s}.keys({Key::Tab});
  const auto ring = [&](double scrolled) -> std::optional<Rectangle> {
    scroll.scroll_to({0, scrolled});
    for (int k = 0; k < 60; ++k) s.laid();
    Graphics g({400, 300}, &s.assets);
    s.ui.draw(g);
    for (const Mark& m : read_ink(g.take_ink()))
      if (m.kind == Mark::Kind::Stroke && m.color == s.theme.accent)
        return m.clip ? m.box.common(*m.clip) : m.box;
    return std::nullopt;
  };
  ZEN_CHECK(ring(0) == s.ui.focused()->box().grown(3)); // whole, at the very edge of the scroll too
  const auto half = ring(20);
  ZEN_CHECK(half && half->top() >= scroll.box().top() - 4 && half->bottom() > scroll.box().top());
  ZEN_CHECK(!ring(100)); // and not over the heading
}

ZEN_TEST("a scroll's bar is taken hold of where it is seen, also over what is in the scroll") {
  Screen s;
  int clicks = 0;
  auto& scroll = s.root.add<ScrollView>().sideways().size(200, 100);
  for (int i = 0; i < 10; ++i)
    scroll.add<Button>("{}", i).size(fill(), 40).on_click([&] { ++clicks; });
  s.laid().laid();
  Hands h{s};
  h.drag({193, 10}, {193, 60});
  for (int k = 0; k < 60; ++k) s.laid();
  ZEN_CHECK(scroll.scrolled().y > 100);
  ZEN_CHECK_SAME(clicks, 0);
  h.drag({193, 10}, {193, 10}); // the bar has gone down from here, and a button is seen
  ZEN_CHECK_SAME(clicks, 1);
}

ZEN_TEST("fills keep to their limits and to the room there is, where both can be had") {
  Screen s;
  auto& row = s.root.add<Layout>().horizontal().size(fill(), 10);
  auto& side = row.add<Space>().size(fill(), 10).max_width(250);
  auto& main = row.add<Space>().size(fill(), 10).min_width(600);
  s.laid(800);
  ZEN_CHECK_SAME(side.box().width, 200.0); // the side gives way before the row is too wide
  ZEN_CHECK_SAME(main.box().right(), 800.0);
  s.laid(1000);
  ZEN_CHECK_SAME(side.box().width, 250.0);
  ZEN_CHECK_SAME(main.box().right(), 1000.0);
  s.laid(500);
  ZEN_CHECK_SAME(main.box().width, 600.0); // where they cannot, the limit holds

  // One held up and one held down at once, with room left for the first.
  row.clear();
  auto& a = row.add<Space>().size(fill(1), 10).min_width(180);
  auto& b = row.add<Space>().size(fill(3), 10).max_width(60);
  s.laid(400);
  ZEN_CHECK_SAME(b.box().width, 60.0);
  ZEN_CHECK_SAME(a.box().width, 340.0);
}

ZEN_TEST("what fits and some pixels more has those pixels in a layout that fits it") {
  Screen s;
  auto& box = s.root.add<Layout>();
  auto& wide = box.add<Text>("words").width(fit() + 20).height(fit() + 10);
  auto& grid = s.root.add<Layout>().grid(1);
  auto& tall = grid.add<Text>("words").height(fit() + 10);
  s.laid();
  ZEN_CHECK_SAME(box.box().size() == wide.box().size(), true);
  ZEN_CHECK_SAME(grid.box().height, tall.box().height);
  ZEN_CHECK_SAME(tall.box().height, wide.box().height);
}

ZEN_TEST("a slider with steps stops at the last of them, and not between") {
  Screen s;
  double value = 0;
  int whole = 0;
  auto& a = s.root.add<Slider>(&value, 0, 10).step(4);
  auto& b = s.root.add<Slider>(&whole, 1, 20).step(5);
  auto& c = s.root.add<Slider>(&value, 0, 0.3).step(0.1);
  s.laid();
  Hands h{s};
  const auto to_the_end = [&](const Component& c) {
    h.drag(c.box().center(), {c.box().right() + 50, c.box().center().y});
  };
  to_the_end(a);
  ZEN_CHECK_SAME(value, 8.0);
  to_the_end(b);
  ZEN_CHECK_SAME(whole, 16);
  a.focus();
  h.keys({Key::Right});
  ZEN_CHECK_SAME(value, 8.0);
  h.keys({Key::Left});
  ZEN_CHECK_SAME(value, 4.0);
  to_the_end(c);
  ZEN_CHECK_SAME(value, 0.3); // a step that a double cannot say is still the last
}

ZEN_TEST("Enter and Space click what has the keyboard, before a button whose key they are") {
  Screen s;
  std::string did;
  s.root.add<Button>("a").on_click([&] { did += 'a'; });
  auto& b = s.root.add<Button>("b").key(Key::Enter).on_click([&] { did += 'b'; });
  s.root.add<Button>("c").key(Key::Space).on_click([&] { did += 'c'; });
  b.context_menu([&](Vector2) {
    return std::vector<MenuItem>{{"1", [&] { did += '1'; }}, {"2", [&] { did += '2'; }}};
  });
  s.laid();
  Hands h{s};
  h.keys({Key::Enter}), h.keys({Key::Space});
  ZEN_CHECK_SAME(did, std::string("bc")); // nothing has the keyboard
  h.keys({Key::Tab});
  h.keys({Key::Enter}), h.keys({Key::Space});
  ZEN_CHECK_SAME(did, std::string("bcaa"));
  did.clear();
  const Vector2 on = b.box().center();
  h.frame({at(Event::Kind::MouseDown, on, std::int64_t(Mouse::Right))});
  h.frame({at(Event::Kind::MouseUp, on, std::int64_t(Mouse::Right))});
  h.keys({Key::Down}), h.keys({Key::Enter});
  ZEN_CHECK_SAME(did, std::string("2"));
}

ZEN_TEST("a panel's corners follow the theme as it changes") {
  Screen s;
  s.root.add<Layout>().panel().size(100, 100);
  s.root.add<Layout>().panel().size(100, 100).rounded(5);
  const auto corners = [&] {
    s.laid();
    Graphics g({400, 300}, &s.assets);
    s.ui.draw(g);
    std::vector<double> out;
    for (const Mark& m : read_ink(g.take_ink()))
      if (m.kind == Mark::Kind::Fill) out.push_back(m.rounded);
    return out;
  };
  ZEN_CHECK(corners() == (std::vector<double>{12, 5}));
  s.theme.rounded = 2;
  ZEN_CHECK(corners() == (std::vector<double>{3, 5}));
}

ZEN_TEST("a row that is taken out while it is built is gone from a long list too") {
  Screen s;
  auto& list = s.root.add<ScrollView>().size(fill(), 200).add<VirtualList>(Live<int>(5), 20.0, [](Layout& row, int i) {
    row.add<Text>("{}", i);
    if (i == 2) row.remove(); // there is nothing to show of this one
  });
  Hands h{s};
  for (int k = 0; k < 3; ++k) {
    s.laid();
    ZEN_CHECK_SAME(list.built(), std::size_t(4));
    ZEN_CHECK_SAME(list.count(), std::size_t(4));
    if (list.built() != list.count()) return; // it holds one that is about to be deleted
    h.frame({});
  }
}

ZEN_TEST("a long list in a scroll that goes sideways is as wide as the widest of its rows") {
  Screen s;
  auto& scroll = s.root.add<ScrollView>().sideways().size(fill(), 100);
  auto& list = scroll.add<VirtualList>(Live<int>(100), 20.0, [](Layout& row, int i) {
    row.add<Space>().size(i == 3 ? 700 : 50, 10);
  });
  s.laid().laid();
  ZEN_CHECK_SAME(list.box().width, 700.0);
  ZEN_CHECK_SAME(scroll.furthest().x, 300.0);
  // Where its rows are all narrow, and where there is an end to the room, it takes the room.
  scroll.scroll_to({0, 1000});
  for (int k = 0; k < 60; ++k) s.laid();
  ZEN_CHECK_SAME(list.box().width, 400.0);
  auto& around = s.root.add<Layout>();
  around.add<VirtualList>(Live<int>(2), 20.0, [](Layout& row, int) { row.add<Space>().size(50, 10); });
  s.laid();
  ZEN_CHECK_SAME(around.box().width, 400.0);
}

ZEN_TEST("a fold is opened and closed from the keyboard too") {
  Screen s;
  bool open = false;
  s.root.add<Fold>("More", &open).inside().add<Button>("inside");
  s.laid();
  Hands h{s};
  h.keys({Key::Tab});
  ZEN_CHECK(s.ui.focused() && s.ui.focused()->words() == "More");
  h.keys({Key::Space});
  ZEN_CHECK(open);
  h.keys({Key::Tab});
  ZEN_CHECK(s.ui.focused() && s.ui.focused()->words() == "inside");
  h.keys({Key::Up});
  h.keys({Key::Enter});
  ZEN_CHECK(!open);
}

ZEN_TEST("every row of an open list can be seen and clicked, however little room there is") {
  for (const double above : {0.0, 60.0, 130.0, 200.0, 255.0}) {
    Screen s;
    Choices all;
    for (int i = 0; i < 12; ++i) all.push_back("choice " + std::to_string(i));
    int chosen = 6;
    s.root.add<Space>().height(above);
    auto& drop = s.root.add<DropDown>(&all, &chosen);
    s.laid();
    Hands h{s};
    const auto rows = [&] {
      Graphics g({400, 300}, &s.assets);
      s.ui.draw(g);
      std::map<std::string, Rectangle> out; // of the list, which is drawn over all else
      for (const Mark& m : read_ink(g.take_ink()))
        if (m.kind == Mark::Kind::Text && m.layer > 0) out[m.text] = m.covers();
      return out;
    };
    for (int i = 0; i < 12; ++i) {
      h.drag(drop.box().center(), drop.box().center());
      const auto open = rows();
      ZEN_CHECK(open.contains(all[std::size_t(chosen)])); // it opens where the chosen one is
      for (const auto& [words, box] : open) ZEN_CHECK(box.top() >= 0 && box.bottom() <= 300);
      const std::string& wanted = all[std::size_t(i)];
      const Vector2 on = open.begin()->second.center();
      for (int k = 0; k < 12 && !rows().contains(wanted); ++k)
        h.frame({at(Event::Kind::MouseMove, on), {Event::Kind::Wheel, 0, {0, i < chosen ? 1.0 : -1.0}}});
      const auto now = rows();
      ZEN_CHECK(now.contains(wanted));
      if (!now.contains(wanted)) return;
      const Vector2 row = now.at(wanted).center();
      h.drag(row, row);
      ZEN_CHECK_SAME(chosen, i);
    }
  }
}

ZEN_TEST("an open list at its end is still within its rows when its box moves to where there is more room") {
  Screen s;
  Choices all(12, "choice");
  int chosen = 11;
  double above = 130;
  auto& drop = s.root.add<DropDown>(&all, &chosen).nudge([&] { return Vector2{0, above}; });
  s.laid();
  Hands h{s};
  h.drag(drop.box().center(), drop.box().center());
  const auto rows = [&] {
    Graphics g({400, 300}, &s.assets);
    s.ui.draw(g);
    int out = 0;
    for (const Mark& m : read_ink(g.take_ink())) out += m.kind == Mark::Kind::Text && m.layer > 0;
    return out;
  };
  const int before = rows();
  above = 0;
  s.laid();
  ZEN_CHECK(before < 5 && rows() > before && rows() <= 8);
}
