#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <cstdio>

namespace zen {

namespace detail {

RehearsalCore::RehearsalCore() {
  auto audience = std::make_unique<Audience>();
  _audience = audience.get();
  loom::Grant grant = loom::emit_default_grant(*audience);
  _audience_id = _bus.register_weave(
      std::move(audience), std::move(grant),
      std::vector<std::string>{role::conductor, role::screen, role::sound, role::shelf});
  _audience->zen_set_self(_audience_id);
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
  tell(begin);
  listen();
}

void RehearsalCore::listen() {
  if (_audience->pictures != _seen) _marks = read_ink(as_text(_audience->picture.ink));
  _seen = _audience->pictures;
  for (const msg::Note& n : _audience->notes) _notes.push_back(n.words);
  _audience->notes.clear();
}

void RehearsalCore::send_events(std::vector<msg::InputEvent> events) {
  msg::Step s;
  s.number = ++_number;
  s.dt = 1.0 / 60;
  s.width = _width, s.height = _height;
  s.events = std::move(events);
  tell(s);
  listen();
}

void RehearsalCore::step(int updates) {
  for (int i = 0; i < updates; ++i) send_events({});
}

void RehearsalCore::run(double seconds) { step(int(std::lround(seconds * 60))); }

namespace {
msg::InputEvent event(Event::Kind kind, std::int64_t which = 0, Vector2 at = {}, std::string text = {}) {
  return {std::int64_t(kind), which, at.x, at.y, std::move(text)};
}
} // namespace

void RehearsalCore::press(Key key) {
  hold(key);
  release(key);
}
void RehearsalCore::hold(Key key) { send_events({event(Event::Kind::KeyDown, std::int64_t(key))}); }
void RehearsalCore::release(Key key) { send_events({event(Event::Kind::KeyUp, std::int64_t(key))}); }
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
  Component* exact = nullptr;
  Component* holds = nullptr;
  const auto look = [&](auto& self, Component& c) -> void {
    if (!c.shown()) return;
    const std::string said = c.words();
    if (!said.empty() && said == words && !exact) exact = &c;
    if (!words.empty() && said.find(words) != std::string::npos && !holds) holds = &c;
    if (auto* layout = dynamic_cast<Layout*>(&c)) {
      for (std::size_t i = 0; i < layout->count(); ++i) self(self, layout->child(i));
    }
  };
  if (Interface* ui = _core->interface_of_top()) look(look, ui->root());
  Component* found = exact ? exact : holds;
  if (!found)
    throw std::runtime_error("Nothing says \"" + words + "\" to click on. The screen says:\n" + this->words());
  click(found->box().center());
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
