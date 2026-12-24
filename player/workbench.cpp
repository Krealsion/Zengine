#include "workbench.hpp"

#include <charconv>
#include <cmath>
#include <format>

namespace zen {

/// One value: drag it sideways to change a number, or click it to write another.
class ValueField : public Component {
public:
  ValueField(Workbench* bench, int row) : _bench(bench), _row(row) {}

protected:
  double fit_height(double) override { return 20; }
  bool covers() const override { return true; }
  Cursor cursor(Vector2) const override {
    const Kept* v = value();
    return !v || v->list() || v->map() ? Cursor::Arrow : v->is_number() ? Cursor::Across : Cursor::Hand;
  }

  void draw(Graphics& g) override {
    const Workbench::Row* r = row();
    if (!r) return;
    const bool changes = r->value && !r->value->list() && !r->value->map();
    if (changes && (hovered() || held())) g.fill_rectangle(box(), theme().raised, 4);
    double right = box().right() - 6;
    if (const Kept* red = r->value ? r->value->find("red") : nullptr) {
      const auto part = [&](const char* n) {
        const Kept* k = r->value->find(n);
        return k ? int(k->as_whole().value_or(0)) : 0;
      };
      (void)red;
      g.fill_rectangle({right - 28, box().y + 3, 28, 14}, Color(part("red"), part("green"), part("blue")), 3);
      right -= 34;
    }
    const auto only = g.clipped(box());
    const Color c = changes ? (r->value->is_text() ? Color::hex(0xc8e0a0) : Color::hex(0xa9c7ff)) : theme().faint;
    g.draw_text(r->words, {right, box().y + 1}, theme().text_size, c, Align::End);
  }

  void on_press(Vector2 at) override {
    _from = at.x;
    _dragged = _number = false;
    _pressed.clear();
    const Kept* v = value();
    if (!v) return;
    _pressed = row()->path;
    _start = v->as_number().value_or(0), _whole = v->is_whole(), _number = v->is_number();
  }
  void on_drag(Vector2 at) override {
    const double by = at.x - _from;
    if (!_number || (!_dragged && std::abs(by) < 4)) return;
    _dragged = true;
    // A hundred pixels doubles a number, and moves a small one by about one.
    const double to = _start + by * std::max(1.0, std::abs(_start)) / 100;
    _bench->set(_pressed, _whole ? Kept(std::int64_t(std::llround(to))) : Kept(to));
  }
  void on_clicked() override {
    const Workbench::Row* r = row();
    if (_dragged || !r || !r->value || r->path != _pressed) return;
    if (const auto yes = r->value->as_bool()) {
      _bench->set(r->path, Kept(!*yes));
    } else if (r->value->is_number() || r->value->is_text()) {
      _bench->begin_edit(*r);
    }
  }

private:
  const Workbench::Row* row() const {
    return _row < int(_bench->_rows.size()) ? &_bench->_rows[std::size_t(_row)] : nullptr;
  }
  const Kept* value() const { return row() ? row()->value : nullptr; }
  Workbench* _bench;
  int _row;
  /// What was pressed. The game goes on, and may have another value in this row by the next picture.
  std::string _pressed;
  double _from = 0, _start = 0;
  bool _dragged = false, _whole = false, _number = false;
};

Workbench::Workbench() {
  theme.text_size = 14;
  theme.rounded = 6;
  theme.ground = Color::hex(0x101217);
  root.padding({12, 10}).spacing(8);

  auto& top = root.add<Layout>().horizontal().spacing(6).width(fill());
  top.add<Button>([this] { return std::string(_now.paused ? "Play" : "Pause"); })
      .width(fill()).primary().tooltip("F2").on_click([this] { drive(_now.paused ? "play" : "pause"); });
  top.add<Button>("Back").width(fill()).tooltip("One step back (F3)").on_click([this] { drive("back"); });
  top.add<Button>("Step").width(fill()).tooltip("One step on (F4)").on_click([this] { drive("step"); });
  top.add<Button>("Again").width(fill()).tooltip("Start the game over").on_click([this] { drive("again"); });

  root.add<Slider>(
          [this] {
            const double all = double(_now.last - _now.first);
            return all > 0 ? double(_now.now - _now.first) / all : 1.0;
          },
          [this](double v) { drive("goto", _now.first + std::llround(v * double(_now.last - _now.first))); }, 0, 1)
      .width(fill()).tooltip("Every moment that can be gone back to");
  root.add<Text>([this] {
    return std::format("{:.2f} s back   {:.2f} ms update   {:.2f} ms draw", double(_now.last - _now.now) * _now.dt,
                       _now.update_ms, _now.draw_ms);
  }).faint().text_size(13);

  auto& status = root.add<Layout>().panel().padding({10, 7}).width(fill()).shown_when([this] { return !_now.status.empty(); });
  status.add<Text>([this] { return _now.status; }).color([this] {
    return _now.trouble ? Color::hex(0xff9a9a) : theme.text;
  }).text_size(13);

  auto& title = root.add<Layout>().horizontal().width(fill()).align(Align::Center);
  title.add<Text>("What the game keeps");
  title.add<Space>().width(fill());
  title.add<Button>("Boxes").text_size(13).padding({10, 4}).chosen_when(&_now.boxes)
      .tooltip("Show the edges of every component").on_click([this] { drive("boxes"); });

  auto& tree = root.add<ScrollView>().size(fill(), fill(3)).background(theme.panel).rounded(6).padding({6, 4});
  _list = &tree.add<Repeat>([this] { return _rows.size(); }, [this](Layout& row, int i) { build_row(row, i); });
  _list->width(fill());

  root.add<Text>("Said");
  _log = &root.add<ScrollView>().size(fill(), fill(1)).background(theme.panel).rounded(6).padding(8);
  _log->add<Repeat>([this] { return _notes.size(); }, [this](Layout& row, int i) {
    row.add<Text>([this, i] { return _notes[std::size_t(i)].words; }).width(fill()).text_size(13).color([this, i] {
      return _notes[std::size_t(i)].trouble ? Color::hex(0xff9a9a) : theme.text;
    });
  }).width(fill());

  hear<msg::Watched>([this](const msg::Watched& m) { take(m); });
}

void Workbench::build_row(Layout& row, int i) {
  const auto at = [this, i]() -> const Row& {
    static const Row none;
    return i < int(_rows.size()) ? _rows[std::size_t(i)] : none;
  };
  row.horizontal().align(Align::Center).height(22);
  row.add<Canvas>([this, at](Graphics& g, Rectangle b) {
    const Row& r = at();
    const double x = b.x + r.depth * 12;
    if (r.opens) {
      const Vector2 c{x + 5, b.center().y};
      if (r.open) g.draw_path({c + Vector2{-3, -2}, c + Vector2{0, 2}, c + Vector2{3, -2}}, theme.faint, 1.5);
      else g.draw_path({c + Vector2{-2, -3}, c + Vector2{2, 0}, c + Vector2{-2, 3}}, theme.faint, 1.5);
    }
    g.draw_text(r.name, {x + 13, b.y + 2}, 14, r.depth == 0 ? theme.accent.lighter(0.3) : theme.text);
  }).size(fill(), 22).on_click([this, at] {
    const Row r = at();
    if (!r.opens) return;
    (r.open ? _closed : _opened).insert(r.path);
    (r.open ? _opened : _closed).erase(r.path);
  });
  row.add<ValueField>(this, i).size(percent(48), 20).shown_when([this, at] { return at().path != _editing; });
  row.add<TextBox>(&_edited).name("edit").size(percent(48), 22).padding({6, 1}).text_size(14)
      .shown_when([this, at] { return !_editing.empty() && at().path == _editing; })
      .on_enter([this] { end_edit(); });
}

void Workbench::take(const msg::Watched& m) {
  const std::size_t said = _notes.size() + m.notes.size();
  for (const msg::Note& n : m.notes) _notes.push_back(n);
  while (_notes.size() > 200) _notes.pop_front();
  if (said != _notes.size() || !m.notes.empty()) _log->scroll_to_end();
  _now = m;
  if (auto tree = Kept::from_bytes(as_text(m.kept))) _tree = std::move(*tree);
  _rows.clear();
  const Kept* states = _tree.find("states");
  if (!states || !states->list()) return;
  // The top state first: it is the one being played.
  for (std::size_t i = states->list()->size(); i-- > 0;) {
    const Kept& s = (*states->list())[i];
    const Kept *kept = s.find("kept"), *is = s.find("is");
    if (kept && is && is->as_text()) list(*kept, std::format("states/{}/kept", i), *is->as_text(), 0);
  }
}

void Workbench::list(const Kept& value, const std::string& path, const std::string& name, int depth) {
  if (_rows.size() > 2000) return;
  Row r{path, name, value.in_words(), depth, false, false, &value};
  const std::size_t inside = value.map() ? value.map()->size() : value.list() ? value.list()->size() : 0;
  r.opens = inside > 0;
  r.open = r.opens && (depth == 0 ? !_closed.contains(path) : _opened.contains(path));
  if (value.map()) {
    // A point or a small set of numbers says itself on one line.
    std::string together;
    bool numbers = inside > 0 && inside <= 4;
    for (const auto& [key, each] : *value.map()) {
      numbers = numbers && each.is_number();
      together += (together.empty() ? "" : ", ") + each.in_words();
    }
    if (depth == 0 || inside == 0) r.words = "";
    else if (numbers) r.words = value.find("red") ? "" : together;
  }
  const bool open = r.open;
  _rows.push_back(std::move(r));
  if (!open) return;
  if (value.map()) {
    for (const auto& [key, each] : *value.map()) list(each, path + "/" + key, key, depth + 1);
  } else if (value.list()) {
    for (std::size_t i = 0; i < inside; ++i) list((*value.list())[i], path + "/" + std::to_string(i), std::to_string(i), depth + 1);
  }
}

void Workbench::set(const std::string& path, Kept value) {
  tell(role::game, msg::Change{path, as_bytes(value.to_bytes())});
}

TextBox* Workbench::edit_box() const {
  for (std::size_t i = 0; i < _rows.size() && i < _list->count(); ++i) {
    if (_rows[i].path == _editing)
      return static_cast<TextBox*>(static_cast<Layout&>(_list->child(i)).find("edit"));
  }
  return nullptr;
}

void Workbench::begin_edit(const Row& row) {
  _editing = row.path;
  // A number as it is, and not rounded as it is shown.
  _edited = row.value->as_text()    ? *row.value->as_text()
            : row.value->is_whole() ? row.value->in_words()
                                    : std::format("{}", row.value->as_number().value_or(0));
  if (TextBox* box = edit_box()) {
    box->focus();
    box->select_all();
  }
}

void Workbench::update(double) {
  // Clicking away, or Escape, leaves the value as it was.
  const TextBox* box = _editing.empty() ? nullptr : edit_box();
  if (!box || !box->focused()) _editing.clear();
}

void Workbench::end_edit() {
  const Kept* was = _tree.at(_editing);
  if (was && was->is_text()) {
    set(_editing, Kept(_edited));
  } else if (was) {
    const char *from = _edited.data(), *end = from + _edited.size();
    std::int64_t whole = 0;
    double v = 0;
    if (const auto r = std::from_chars(from, end, whole); was->is_whole() && r.ec == std::errc{} && r.ptr == end)
      set(_editing, Kept(whole)); // by way of a double it could come out as another
    else if (std::from_chars(from, end, v).ec == std::errc{})
      set(_editing, was->is_whole() ? Kept(std::int64_t(std::llround(v))) : Kept(v));
  }
  _editing.clear();
}

} // namespace zen
