#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <cstdio>
#include <format>
#include <optional>

namespace zen {

namespace detail {

namespace {
msg::InputEvent event(Event::Kind kind, std::int64_t which = 0, Vector2 at = {}, std::string text = {}) {
  return {std::int64_t(kind), which, at.x, at.y, std::move(text)};
}
} // namespace

RehearsalCore::RehearsalCore() {
  auto audience = std::make_unique<Audience>();
  _audience = audience.get();
  loom::Grant grant = loom::emit_default_grant(*audience);
  _audience_id = _bus.register_weave(
      std::move(audience), std::move(grant),
      std::vector<std::string>{role::conductor, role::screen, role::sound, role::shelf});
  _audience->zen_set_self(_audience_id);
  using namespace std::chrono;
  set_clock(local_days(year(2026) / January / 1) + hours(12));
}

void RehearsalCore::start(StageCore* core, loom::WeaveId id) {
  swap(core, id);
  _width = double(_audience->wish.width);
  _height = double(_audience->wish.height);
  step();
}

void RehearsalCore::swap(StageCore* core, loom::WeaveId id) {
  _core = core;
  _game = id;
  msg::Begin begin;
  begin.seed = 1;
  for (const auto& [slot, save] : _audience->saves) begin.saves.push_back(save);
  begin.remembered = _audience->remembered;
  msg::Step first; // as the player does: the clock, for start() to know
  first.number = _number, first.times = 0, first.width = _width, first.height = _height;
  _clock_told.reset();
  tell_clock(first.events);
  tell(first);
  tell(begin);
  listen();
}

void RehearsalCore::listen() {
  if (_audience->pictures != _seen) _marks = read_ink(as_text(_audience->picture.ink));
  _seen = _audience->pictures;
  for (const msg::Note& n : _audience->notes) _notes.push_back(n.words);
  _audience->notes.clear();
}

void RehearsalCore::send_events(std::vector<msg::InputEvent> events, int updates) {
  msg::Step s;
  s.times = updates ? updates : _a_picture;
  s.number = _number += s.times;
  s.dt = 1.0 / _a_second;
  s.width = _width, s.height = _height;
  s.events = std::move(events);
  tell_clock(s.events);
  tell(s);
  listen();
}

void RehearsalCore::step(int updates) {
  for (int left = updates; left > 0; left -= _a_picture) send_events({}, std::min(left, _a_picture));
}

void RehearsalCore::set_clock(std::chrono::local_time<std::chrono::minutes> here, std::chrono::minutes ahead) {
  _clock = {(here.time_since_epoch() - ahead).count(), ahead.count()};
}

void RehearsalCore::tell_clock(std::vector<msg::InputEvent>& events) {
  if (_clock_told == _clock) return;
  _clock_told = _clock;
  events.push_back(event(Event::Kind::Clock, _clock.first, {double(_clock.second), 0}));
}

void RehearsalCore::run(double seconds) { step(int(std::lround(seconds * _a_second))); }

void RehearsalCore::display(int updates_a_second, int updates_a_picture) {
  _a_second = std::max(1, updates_a_second), _a_picture = std::max(1, updates_a_picture);
}

void RehearsalCore::press(Key key) {
  hold(key);
  release(key);
}
void RehearsalCore::hold(Key key) { send_events({event(Event::Kind::KeyDown, std::int64_t(key))}); }
void RehearsalCore::release(Key key) { send_events({event(Event::Kind::KeyUp, std::int64_t(key))}); }
void RehearsalCore::repeat(Key key, int times) {
  for (int i = 0; i < times; ++i) send_events({event(Event::Kind::KeyAgain, std::int64_t(key))});
}
void RehearsalCore::type(const std::string& words) {
  if (_audience->picture.wants_words) send_events({event(Event::Kind::Typed, 0, {}, words)});
  else step();
}

void RehearsalCore::move_mouse(Vector2 to) {
  _mouse = to;
  send_events({event(Event::Kind::MouseMove, 0, to)});
}

void RehearsalCore::click(Vector2 at) {
  move_mouse(at);
  send_events({event(Event::Kind::MouseDown, 0, at)});
  send_events({event(Event::Kind::MouseUp, 0, at)});
  step();
}

void RehearsalCore::drag(Vector2 from, Vector2 to) {
  move_mouse(from);
  send_events({event(Event::Kind::MouseDown, 0, from)});
  for (int i = 1; i <= 8; ++i) move_mouse(lerp(from, to, i / 8.0));
  send_events({event(Event::Kind::MouseUp, 0, to)});
  step();
}

void RehearsalCore::turn_wheel(double notches) {
  send_events({event(Event::Kind::Wheel, 0, {0, notches})});
  step(20);
}

void RehearsalCore::click(const std::string& words) {
  // Of those that say it, and of those that only hold it: the first there is, and the first in view.
  struct Found {
    Component* there = nullptr;
    std::optional<Rectangle> seen;
  } exact, holds;
  Interface* const ui = _core->interface_of_top();
  const auto look = [&](auto& self, Component& c) -> void {
    if (!c.shown()) return;
    const std::string said = c.words();
    if (!said.empty() && said.find(words) != std::string::npos && !words.empty()) {
      Found& found = said == words ? exact : holds;
      if (!found.there) found.there = &c;
      const Rectangle seen = c.box().common(ui->seen_in(c));
      if (!found.seen && !seen.empty()) found.seen = seen;
    }
    if (auto* layout = dynamic_cast<Layout*>(&c)) {
      for (std::size_t i = 0; i < layout->count(); ++i) self(self, layout->child(i));
    }
  };
  if (ui) look(look, ui->root());
  const Found& found = exact.there ? exact : holds;
  if (!found.there)
    throw std::runtime_error("Nothing says \"" + words + "\" to click on. The screen says:\n" + this->words());
  if (!found.seen) {
    const Vector2 at = found.there->box().center();
    throw std::runtime_error(std::format("\"{}\" is there and out of view, at {:.0f}, {:.0f}, where nobody can click it. Scroll to it first: "
                                         "move the mouse over its list and turn the wheel. The screen says:\n{}", words, at.x, at.y, this->words()));
  }
  click(found.seen->center());
}

std::string RehearsalCore::words() const {
  std::string out;
  for (const Mark& m : _marks) {
    if (m.kind == Mark::Kind::Text && m.color.alpha > 0 && (!m.clip || m.clip->overlaps(m.covers())))
      out += m.text + "\n";
  }
  return out;
}

bool RehearsalCore::sees(const std::string& wanted) const {
  std::string all = words();
  if (all.find(wanted) != std::string::npos) return true;
  std::replace(all.begin(), all.end(), '\n', ' '); // words broken over two lines are still there
  return all.find(wanted) != std::string::npos;
}

Kept RehearsalCore::kept(const std::string& path) const {
  const Kept all = _core->kept();
  std::string full = "states/" + std::to_string(_core->depth() - 1) + "/kept";
  if (!path.empty()) full += "/" + path;
  const Kept* found = all.at(full);
  return found ? *found : Kept{};
}

void RehearsalCore::change(const std::string& path, Kept value) {
  tell(msg::Change{"states/" + std::to_string(_core->depth() - 1) + "/kept/" + path,
                   as_bytes(value.to_bytes())});
  step();
}

void RehearsalCore::recall(const std::string& snapshot) {
  tell(msg::Recall{as_bytes(snapshot)});
  _clock_told.reset();
  listen();
}

} // namespace detail

namespace testing {

namespace {
int failures = 0;
}

std::vector<Test>& all() {
  static std::vector<Test> tests;
  return tests;
}

bool add(const char* name, void (*run)()) {
  all().push_back({name, run});
  return true;
}

void failed(const char* file, int line, const std::string& what) {
  ++failures;
  std::printf("    %s(%d): %s\n", file, line, what.c_str());
}

int run_all(int argc, char** argv) {
  int ran = 0, bad = 0;
  for (const Test& t : all()) {
    bool wanted = argc < 2;
    for (int i = 1; i < argc; ++i) wanted |= std::string_view(t.name).find(argv[i]) != std::string_view::npos;
    if (!wanted) continue;
    ++ran;
    failures = 0;
    try {
      t.run();
    } catch (const std::exception& e) {
      failed(t.name, 0, std::string("threw: ") + e.what());
    }
    if (failures) ++bad;
    std::printf("%s  %s\n", failures ? "FAILED" : "ok    ", t.name);
    std::fflush(stdout);
  }
  std::printf("%d of %d passed\n", ran - bad, ran);
  return bad || ran == 0 ? 1 : 0;
}

} // namespace testing
} // namespace zen
