#include "player.hpp"

#include <zengine/bitmap.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace zen {

namespace fs = std::filesystem;
using detail::utf8;

namespace {

constexpr double bench_width = 372;
#if defined(_WIN32)
constexpr bool waits_for_the_window = true;
#else
constexpr bool waits_for_the_window = false;
#endif
constexpr const char* other_zengine = "was built with another Zengine, so it cannot begin here. Build it again.";
/// How much may be spent on remembering moments.
constexpr std::size_t most_moments = 256u << 20;

double now_ms() { return double(SDL_GetTicksNS()) / 1e6; }

template <class W, class... Args>
W* mount(loom::Switchboard& bus, const char* role, loom::WeaveId* id, Args&&... args) {
  auto weave = std::make_unique<W>(std::forward<Args>(args)...);
  W* raw = weave.get();
  *id = bus.register_weave(std::move(weave), loom::emit_default_grant(*raw), std::string(role));
  raw->zen_set_self(*id);
  return raw;
}

/// Short words that differ when what a game keeps does (FNV-1a), for telling whether two runs ended
/// alike. Where its files are is not of the game: the same run may be done again in another folder.
std::string fingerprint(Kept game) {
  if (game.map()) std::erase_if(*game.map(), [](const auto& each) { return each.first == "assets"; });
  std::uint64_t h = 0xcbf29ce484222325ull;
  for (const char c : game.to_bytes()) h = (h ^ std::uint8_t(c)) * 0x100000001b3ull;
  return std::format("{:016x}", h);
}

// A run as it is written to a file: how it began, and every step it was told. The game is the
// same each time it is told the same, so this is enough to see it again.
Kept write_step(const msg::Step& s) {
  Kept::List events;
  for (const msg::InputEvent& e : s.events)
    events.push_back(Kept(Kept::List{Kept(e.kind), Kept(e.which), Kept(e.x), Kept(e.y), Kept(e.text)}));
  return Kept(Kept::List{Kept(s.dt), Kept(s.times), Kept(s.width), Kept(s.height), Kept(std::move(events))});
}

msg::Step read_step(const Kept& k) {
  msg::Step s;
  const Kept::List* l = k.list();
  if (!l || l->size() < 5) return s;
  s.dt = (*l)[0].as_number().value_or(1.0 / 60);
  s.times = (*l)[1].as_whole().value_or(1);
  s.width = (*l)[2].as_number().value_or(1);
  s.height = (*l)[3].as_number().value_or(1);
  if (const Kept::List* events = (*l)[4].list()) {
    for (const Kept& e : *events) {
      const Kept::List* p = e.list();
      if (!p || p->size() < 5) continue;
      s.events.push_back({(*p)[0].as_whole().value_or(0), (*p)[1].as_whole().value_or(0),
                          (*p)[2].as_number().value_or(0), (*p)[3].as_number().value_or(0),
                          (*p)[4].as_text() ? *(*p)[4].as_text() : std::string{}});
    }
  }
  return s;
}

bool lets_go(const msg::InputEvent& e) {
  using Kind = Event::Kind;
  return e.kind == std::int64_t(Kind::KeyUp) || e.kind == std::int64_t(Kind::MouseUp) || e.kind == std::int64_t(Kind::Unfocused);
}

} // namespace

#if defined(_WIN32)
void Conductor::on(const msg::WakeOn& m, loom::Mail& mail) {
  if (mail.sender() != game) return;
  // A copy of our own: the game's goes with its code, when that is replaced.
  HANDLE copy = nullptr;
  const HANDLE here = GetCurrentProcess(), given = reinterpret_cast<HANDLE>(std::intptr_t(m.event));
  if (!given || !DuplicateHandle(here, given, here, &copy, 0, FALSE, DUPLICATE_SAME_ACCESS)) return;
  if (wakes) CloseHandle(reinterpret_cast<HANDLE>(std::intptr_t(wakes)));
  wakes = std::int64_t(reinterpret_cast<std::intptr_t>(copy));
}
bool Conductor::woken() {
  const HANDLE event = reinterpret_cast<HANDLE>(std::intptr_t(wakes));
  if (!event || WaitForSingleObject(event, 0) != WAIT_OBJECT_0) return false;
  ResetEvent(event); // before the update it is for: what comes after this wakes the game again
  return true;
}
Conductor::~Conductor() {
  if (wakes) CloseHandle(reinterpret_cast<HANDLE>(std::intptr_t(wakes)));
}
#else
void Conductor::on(const msg::WakeOn& m, loom::Mail& mail) {
  if (mail.sender() != game) return;
  // A copy of our own: the game's goes with its code, when that is replaced.
  const int copy = m.event > 0 ? fcntl(int(m.event), F_DUPFD_CLOEXEC, 1) : -1;
  if (copy < 0) return;
  if (wakes) close(int(wakes));
  wakes = copy;
}
bool Conductor::woken() {
  std::uint64_t rung = 0; // read before the update it is for: what comes after this wakes the game again
  return wakes && read(int(wakes), &rung, sizeof rung) == sizeof rung;
}
Conductor::~Conductor() {
  if (wakes) close(int(wakes));
}
#endif

Player::Player(Options options)
    : _options(std::move(options)), _assets(_options.assets), _wait(_bus), _clock(_options.clock) {
  // The window's messages wake the wait, which is what the player does, and so does the game's own
  // waker. Nothing else ends a rest but the next minute, for which the wait has its end.
  _wait.watch_own([this] {
    loom::host::WaitSet set;
#if defined(_WIN32)
    set.messages = true;
#endif
    if (_conductor && _conductor->wakes) set.handles.push_back(_conductor->wakes);
    return set;
  });

  loom::WeaveId id;
  _conductor = mount<Conductor>(_bus, role::conductor, &_conductor_id);
  _screen = mount<Screen>(_bus, role::screen, &id,
                          Screen::Options{_options.headless, _options.width, _options.height}, &_assets);
  _sounder = mount<Sounder>(_bus, role::sound, &id, &_assets, _options.silent || _options.headless);
  _shelf = mount<Shelf>(_bus, role::shelf, &id, _options.saves);

  if (!_options.weaves.empty()) {
    _kernel = std::make_unique<loom::Kernel>(
        _bus, loom::trust_every_artifact("the libraries of this one game, named by its own build"));
    _running_folder = _options.program.parent_path() / ".running" / std::to_string(SDL_GetTicksNS() ^ std::uint64_t(reinterpret_cast<std::uintptr_t>(this)));
    // What a run that crashed left there. Only what is a day old: another run may be starting now.
    if (std::error_code ignored; developing()) {
      const auto yesterday = fs::file_time_type::clock::now() - std::chrono::hours(24);
      for (const auto& old : fs::directory_iterator(_running_folder.parent_path(), ignored)) {
        std::error_code in_use;
        if (fs::last_write_time(old.path(), in_use) < yesterday) fs::remove_all(old.path(), in_use);
      }
    }
    for (const auto& [file, role] : _options.weaves)
      _loaded.push_back({utf8(file.stem()), role, file, {}, {}, 0, {}, false});
    // The game last, so that the weaves it speaks with are there when it begins.
    std::stable_partition(_loaded.begin(), _loaded.end(), [](const Loaded& w) { return w.role != role::game; });
    for (Loaded& w : _loaded) load(w);
  }
  _game = _options.built_in ? _options.built_in(_bus) : _loaded.back().id;
  _conductor->game = _game;
  _screen->game.from = _game;

  _bench = mount_stage<WorkbenchStage>(_bus, role::workbench);
  _screen->workbench.from = _bench;
  if (developing()) _workshop.emplace(*_options.recipe);

  if (!_options.replay.empty()) {
    std::ifstream in(_options.replay, std::ios::binary);
    const auto run = Kept::from_bytes(std::string(std::istreambuf_iterator<char>(in), {}));
    const Kept* steps = run ? run->find("steps") : nullptr;
    if (!steps || !steps->list()) throw std::runtime_error(utf8(_options.replay) + " is not a recorded run.");
    for (const Kept& s : *steps->list()) _replay.push_back(read_step(s));
    if (const Kept* seed = run->find("seed")) _options.seed = seed->as_whole().value_or(1);
    _recording = *run;
  }
}

Player::~Player() {
  _workshop.reset();
  _bus.drain_until_idle();
  for (const Loaded& w : _loaded) {
    if (_kernel && w.id.valid()) _kernel->unload(w.name);
  }
  std::error_code ignored;
  if (!_running_folder.empty()) fs::remove_all(_running_folder, ignored);
}

// ---- the game's code ----

fs::path Player::copy_of(const Loaded& w) {
  if (!developing()) return w.file;
  // A library that is loaded cannot be written over, so what runs is always a copy, and the
  // compiler is free to make the next one.
  fs::create_directories(_running_folder);
  const fs::path to = _running_folder / std::format("{}-{}{}", w.name, ++_copies, utf8(w.file.extension()));
  // Under its own name once it is known to be whole: nothing was written to the file meanwhile.
  fs::path part = to;
  part += ".part";
  const auto stamp = fs::last_write_time(w.file);
  fs::copy_file(w.file, part, fs::copy_options::overwrite_existing);
  if (fs::last_write_time(w.file) != stamp) {
    std::error_code ignored;
    fs::remove(part, ignored);
    throw fs::filesystem_error("it is still being written", w.file, std::make_error_code(std::errc::text_file_busy));
  }
  fs::rename(part, to);
  return to;
}

void Player::load(Loaded& w) {
  w.stamp = fs::last_write_time(w.file);
  w.size = fs::file_size(w.file);
  w.running = copy_of(w);
  const loom::LoadResult r = _kernel->load(w.name, utf8(w.running), w.role);
  if (!r.ok) throw std::runtime_error("The code of " + w.name + " could not be loaded: " + r.error);
  w.id = r.id;
  if (!can_begin(w)) throw std::runtime_error("The code of " + w.name + " " + other_zengine);
}

/// Whether a game's code hears the Begin that starts it. One that does not would only stand there.
bool Player::can_begin(const Loaded& w) const {
  return w.role != role::game || _kernel->accepts(w.id, msg::Begin::zen_name, msg::Begin::zen_version);
}

bool Player::renew(Loaded& w) {
  const fs::path before = w.running;
  fs::path fresh;
  try {
    const auto stamp = fs::last_write_time(w.file); // as it was copied: what is written after that is newer code
    const auto size = fs::file_size(w.file);
    fresh = copy_of(w);
    w.stamp = stamp, w.size = size;
  } catch (const fs::filesystem_error&) {
    return false; // still being written: the next look finds it whole
  }

  const double from = now_ms();
  const loom::ReloadResult r = _kernel->reload_from(w.name, utf8(fresh));
  if (!r.reloaded) {
    // Loom swaps code behind a weave only when both hear the same messages. A game that now hears
    // others has to come back as another weave, and its state goes over by hand.
    const bool is_game = w.role == role::game;
    const msg::Held held = is_game ? held_by(_bus, w.id) : msg::Held{};
    _kernel->unload(w.name);
    const loom::LoadResult l = _kernel->load(w.name, utf8(fresh), w.role);
    if (l.ok) w.id = l.id;
    if (!l.ok || !can_begin(w)) {
      if (l.ok) {
        _kernel->unload(w.name);
        say(std::string("The new code ") + other_zengine, true);
      } else {
        say("The new code could not be loaded: " + (l.error.empty() ? r.error : l.error), true);
      }
      const loom::LoadResult old = _kernel->load(w.name, utf8(before), w.role);
      if (!old.ok) throw std::runtime_error("Neither the new code nor the old could be loaded: " + old.error);
      w.id = old.id;
      fresh = before;
    }
    if (is_game) {
      _game = _conductor->game = _screen->game.from = w.id;
      begin();
      recall(held.kept);
    }
  } else if (w.role == role::game) {
    begin(); // it keeps its place, and is told again what it does not carry with it
  }
  w.running = fresh;
  _complained.clear();
  std::error_code ignored;
  if (before != fresh) fs::remove(before, ignored);
  if (w.role == role::game) {
    tell(_game, msg::ShowBoxes{_boxes});
    step_game(0);
  }
  if (before != fresh) say(std::format("New code is running{} ({:.0f} ms)", w.role == role::game ? "" : " in " + w.name, now_ms() - from), false);
  return true;
}

void Player::look_for_new_code() {
  if (!_workshop) return;
  _workshop->look();
  if (_workshop->building()) {
    _status = "Building...";
    _status_bad = false;
    _status_until = now_ms() + 1000;
  }
  if (const auto outcome = _workshop->finished()) {
    if (outcome->ok) {
      say(std::format("Built in {:.1f} s", outcome->seconds), false);
    } else {
      std::string all = "The build failed. The game goes on with the code it has.";
      for (std::size_t i = 0; i < std::min<std::size_t>(outcome->errors.size(), 5); ++i) all += "\n" + outcome->errors[i];
      say(all, true);
      _status_until = 1e18; // until it is put right
    }
  }
  if (_workshop->assets_changed()) {
    _assets.forget();
    _screen->forget_pictures();
    _sounder->forget_files();
    _complained.clear();
    tell(_game, msg::AssetsChanged{});
    step_game(0); // a picture of another size moves what is around it, also in a game that rests or is paused
  }
  if (_workshop->building()) return;
  for (Loaded& w : _loaded) {
    std::error_code bad;
    const auto stamp = fs::last_write_time(w.file, bad);
    const auto size = bad ? 0 : fs::file_size(w.file, bad);
    if (bad || size == 0 || (stamp == w.stamp && size == w.size)) continue;
    // Taken once it has stood as it is for a moment. Windows gives nobody a file that is being written; Linux does,
    // and half of a library is no code.
    const double now = now_ms();
    if (!std::exchange(w.changing, true) || stamp != w.next_stamp || size != w.next_size) w.next_stamp = stamp, w.next_size = size, w.next_since = now;
    else if (now - w.next_since >= 100) w.changing = !renew(w);
  }
}

void Player::say(const std::string& words, bool trouble) {
  _status = detail::whole_text(words); // the workbench is told it
  _status_bad = trouble;
  _status_until = now_ms() + (trouble ? 8000 : 1600);
  write_down({words, trouble});
}

void Player::write_down(msg::Note note) {
  note.words = detail::whole_text(note.words); // and it may quote a file, or a compiler
  std::FILE* to = note.trouble ? stderr : stdout;
  std::fprintf(to, "%s\n", note.words.c_str());
  std::fflush(to);
  if (_bench_open || _notes.size() < 200) _notes.push_back(note);
  _said.push_back(std::move(note));
  if (_said.size() > 200) _said.pop_front();
}

void Player::complain(const std::string& words) {
  if (_complained.insert(words).second) write_down({words, true});
}

void Player::say_where_it_ends() {
  write_down({std::format("The run ends at step {}, in state {}", _step, fingerprint(now())), false});
}

Kept Player::now() {
  return Kept::from_bytes(as_text(held_by(_bus, _game).kept)).value_or(Kept{});
}

// ---- time ----

void Player::begin() {
  msg::Begin m;
  m.assets = utf8(_options.assets);
  m.seed = _seed;
  m.being_made = developing();
  if (_options.replay.empty()) {
    m.saves = _shelf->all();
    m.remembered = _shelf->remembered();
  } else if (const Kept* saves = _recording.find("saves"); saves && saves->list()) {
    for (const Kept& s : *saves->list()) {
      const Kept::List* pair = s.list();
      if (pair && pair->size() == 2 && (*pair)[0].as_text())
        m.saves.push_back({*(*pair)[0].as_text(), as_bytes((*pair)[1].to_bytes())});
    }
    if (const Kept* remembered = _recording.find("remembered")) m.remembered = as_bytes(remembered->to_bytes());
  }
  // What the clock says comes before it, for the first state's start() to know.
  msg::Step first;
  first.number = _step, first.dt = _dt, first.times = 0;
  first.width = _screen->game.size.x, first.height = _screen->game.size.y;
  if (_options.replay.empty()) _clock.again(), _clock.tell(first.events, _played);
  else if (const Kept* said = _recording.find("clock")) first.events = read_step(*said).events;
  if (!_recording.find("steps")) {
    _recording["seed"] = _seed;
    Kept::List saves;
    for (const msg::Save& s : m.saves)
      saves.push_back(Kept(Kept::List{Kept(s.slot), Kept::from_bytes(as_text(s.kept)).value_or(Kept{})}));
    _recording["saves"] = Kept(std::move(saves));
    if (auto remembered = Kept::from_bytes(as_text(m.remembered))) _recording["remembered"] = std::move(*remembered);
    _recording["clock"] = write_step(first);
    _recording["steps"] = Kept(Kept::List{});
  }
  if (!first.events.empty()) tell(_game, first);
  tell(_game, m);
}

void Player::recall(const loom::Bytes& kept) {
  tell(_game, msg::Recall{kept});
  _clock.again();
}

void Player::step_game(int times) {
  msg::Step s;
  if (_replayed < _replay.size() && times > 0) {
    s = _replay[_replayed++];
    _screen->game.events.clear();
  } else {
    s.dt = _dt;
    s.times = times;
    s.width = _screen->game.size.x;
    s.height = _screen->game.size.y;
    if (_fresh && times > 0) {
      // After going back, or new code, what is held down is no longer what the game thinks.
      s.events.push_back({std::int64_t(zen::Event::Kind::Unfocused), 0, 0, 0, ""});
      _fresh = false;
    }
    s.events.insert(s.events.end(), _screen->game.events.begin(), _screen->game.events.end());
    if (times > 0) _screen->game.events.clear(), _clock.tell(s.events, _played);
    else s.events.clear();
  }
  if (times > 0) {
    if (!_moments.empty() && _moments.back().step > _step) { // a new future, from here
      if (Kept* steps = _options.record.empty() ? nullptr : _recording.find("steps"); steps && steps->list()) {
        // What was undone is no part of the run that is written down either.
        for (std::int64_t last = _moments.back().step; last > _step && !steps->list()->empty(); steps->list()->pop_back())
          last -= read_step(steps->list()->back()).times;
      }
      while (!_moments.empty() && _moments.back().step > _step) {
        _moments_size -= _moments.back().kept.size();
        _moments.pop_back();
      }
    }
    _step += s.times;
    if (!_options.record.empty()) _recording["steps"].push(write_step(s));
  }
  s.number = _step;
  const double from = now_ms();
  tell(_game, s);
  _update_ms = lerp(_update_ms, now_ms() - from, 0.1);
  if (times > 0) remember_moment();
}

void Player::remember_moment() {
  if (!developing()) return;
  _moments.push_back({_step, held_by(_bus, _game).kept});
  _moments_size += _moments.back().kept.size();
  const auto most = std::size_t(60 / _dt);
  while (_moments.size() > 1 && (_moments.size() > most || _moments_size > most_moments)) {
    _moments_size -= _moments.front().kept.size();
    _moments.pop_front();
  }
}

void Player::go_to(std::int64_t step) {
  if (_moments.empty()) return;
  auto at = std::lower_bound(_moments.begin(), _moments.end(), step,
                             [](const Moment& m, std::int64_t s) { return m.step < s; });
  if (at == _moments.end()) --at;
  _paused = true;
  _fresh = true;
  _step = at->step;
  recall(at->kept);
  step_game(0);
}

// ---- the workbench ----

void Player::open_workbench(bool open) {
  _bench_open = open;
  _screen->keeps_f_keys = open;
  _screen->share(open ? bench_width : 0);
  if (!open && _paused) _paused = false;
  if (open) {
    msg::Begin m;
    m.assets = utf8(_options.assets);
    tell(_bench, m);
  }
  step_game(0);
}

void Player::drive(const msg::Drive& d) {
  if (d.what == "pause") _paused = true;
  if (d.what == "play") _paused = false;
  if (d.what == "goto") go_to(d.to);
  if (d.what == "back") {
    // To the moment before this one. Where a picture took several updates, that is more than one
    // step away, and one step back would be this same moment again.
    const auto now = std::lower_bound(_moments.begin(), _moments.end(), _step,
                                      [](const Moment& m, std::int64_t s) { return m.step < s; });
    go_to(now == _moments.begin() ? _step : std::prev(now)->step);
  }
  if (d.what == "step") {
    _paused = true;
    if (!_moments.empty() && _moments.back().step > _step) go_to(_step + 1);
    else step_game(1);
  }
  if (d.what == "again") {
    recall(as_bytes(Kept(Kept::Map{}).to_bytes()));
    _paused = false;
    _fresh = true;
  }
  if (d.what == "boxes") {
    _boxes = !_boxes;
    tell(_game, msg::ShowBoxes{_boxes});
    step_game(0);
  }
}

void Player::own_keys() {
  for (const auto& [key, again] : std::exchange(_screen->own_keys, {})) {
    if (key == Key::F12 && !again) _picture_wanted = true;
    if (!developing()) continue;
    if (key == Key::F1 && !again) open_workbench(!_bench_open);
    if (key == Key::F2 && !again) drive({_paused ? "play" : "pause"});
    if (key == Key::F3) drive({"back"});
    if (key == Key::F4) drive({"step"});
  }
  for (const msg::Drive& d : std::exchange(_conductor->drives, {})) drive(d);
}

void Player::step_workbench() {
  msg::Watched w;
  w.now = _step;
  w.first = _moments.empty() ? _step : _moments.front().step;
  w.last = _moments.empty() ? _step : _moments.back().step;
  w.dt = _dt;
  w.paused = _paused, w.boxes = _boxes;
  w.update_ms = _update_ms, w.draw_ms = _draw_ms;
  w.triangles = std::int64_t(_screen->painter().triangles());
  w.held_bytes = std::int64_t(_moments_size);
  if (now_ms() < _status_until) w.status = _status, w.trouble = _status_bad;
  w.notes = std::exchange(_notes, {});
  w.kept = held_by(_bus, _game).kept;
  tell(_bench, w);

  msg::Step s;
  s.number = ++_bench_step;
  s.dt = _dt;
  s.width = _screen->workbench.size.x;
  s.height = _screen->workbench.size.y;
  s.events = std::exchange(_screen->workbench.events, {});
  tell(_bench, s);
}

std::vector<Mark> Player::banner() {
  if (_bench_open || !developing() || now_ms() > _status_until) return {};
  const Vector2 size = _screen->size() / _screen->density();
  Graphics g(size, &_assets);
  const auto fade = g.faded(std::min(1.0, (_status_until - now_ms()) / 250));
  const double wide = std::min(size.x - 24, 760.0);
  const Vector2 room = g.measure_text(_status, 14, wide - 28);
  const Rectangle box{12, size.y - room.y - 30, room.x + 28, room.y + 18};
  g.fill_shadow(box, colors::black.faded(0.5), 16, 8);
  g.fill_rectangle(box, _status_bad ? Color(64, 24, 28, 245) : Color(24, 28, 36, 235), 8);
  g.draw_text(_status, {box.x + 14, box.y, wide - 28, box.height}, 14, _status_bad ? Color::hex(0xffc4c4) : colors::white, Align::Start);
  return read_ink(g.take_ink());
}

// ---- running ----

void Player::play_script() {
  while (_scripted < _options.script.size() && _options.script[_scripted].at <= _played) {
    const Event& e = _options.script[_scripted++];
    if (e.click.empty()) {
      _screen->pretend(_script_in_bench ? _screen->workbench : _screen->game, e.what);
      continue;
    }
    Pane* panes[] = {&_screen->workbench, &_screen->game};
    bool found = false;
    for (Pane* pane : panes) {
      for (const Mark& m : pane->marks) {
        if (found || m.kind != Mark::Kind::Text || m.text.find(e.click) == std::string::npos) continue;
        const Vector2 at = m.covers().center();
        using Kind = zen::Event::Kind;
        for (const Kind k : {Kind::MouseMove, Kind::MouseDown, Kind::MouseUp})
          _screen->pretend(*pane, {std::int64_t(k), 0, at.x, at.y, ""});
        found = true;
        _script_in_bench = pane == &_screen->workbench; // where the keys go from now on
      }
    }
    if (!found) std::fprintf(stderr, "Nothing on the screen says \"%s\" to click on.\n", e.click.c_str());
  }
}

void Player::write_picture(const fs::path& file, const Bitmap& picture) {
  std::ofstream out(file, std::ios::binary);
  const std::string png = write_png(picture);
  out.write(png.data(), std::streamsize(png.size()));
  if (out) std::printf("%s\n", utf8(file).c_str());
  else std::fprintf(stderr, "The picture could not be written to %s.\n", utf8(file).c_str());
  std::fflush(stdout);
}

int Player::run() {
  _seed = _options.seed;
  if (_seed == 0) SDL_GetCurrentTime(&_seed);
  begin();
  if (!_screen->wished())
    throw std::runtime_error("The game did not begin: it was told to, and asked for no window to be shown in.");
  if (_options.workbench) open_workbench(true);
  if (!_options.headless) _dt = 1 / std::clamp(std::round(_screen->refresh_rate()), 50.0, 240.0);

  double last = now_ms(), gathered = 0;
  bool ended_replay = false;
  while (true) {
    if (!_screen->listen()) break;
    own_keys();
    look_for_new_code();
    play_script();

    const double now = now_ms(), gone = now - std::exchange(last, now);
    _played += _options.headless ? _dt : gone / 1000;
    gathered += gone;
    const double step_ms = _dt * 1000;
    // A display is never quite at the rate it says. Close enough to one step is one step.
    if (std::abs(gathered - step_ms) < step_ms * 0.25) gathered = step_ms;
    int times = int(gathered / step_ms);
    gathered -= times * step_ms;
    if (times > 6) times = 1, gathered = 0; // it was stopped in a debugger, or asleep
    if (_options.headless) times = 1;

    if (_conductor->woken()) _woken = true; // kept while it is hidden or paused, for when it goes on
    const bool still = _screen->game.picture.rests && _screen->game.events.empty() && !_fresh && !_woken && !_clock.news(_played) && _replayed >= _replay.size();
    const bool stands = _paused || _screen->hidden();
    _sounder->pause(stands);
    // What is done in the meantime is not for the game, but what is let go is up when it goes on.
    if (stands) std::erase_if(_screen->game.events, [](const msg::InputEvent& e) { return !lets_go(e); });
    else if (still && !_options.headless) {}
    else if (times > 0) _woken = false, step_game(times);
    if (_bench_open && (times > 0 || _options.headless)) step_workbench();

    for (msg::Note& n : std::exchange(_conductor->notes, {})) {
      if (n.trouble) _complained.insert(n.words);
      write_down(std::move(n));
    }
    if (_conductor->quit) break;
    if (!_replay.empty() && _replayed >= _replay.size() && !std::exchange(ended_replay, true)) {
      say_where_it_ends();
      if (_options.headless && _options.picture.empty()) break;
    }

    const std::vector<Mark> over = banner();
    const bool due = _options.after > 0 && _played >= _options.after;
    const bool for_file = due && !_options.picture.empty();
    const bool draw = _screen->changed() || !over.empty() || _had_banner || _picture_wanted || for_file;
    _had_banner = !over.empty();
    if (draw && !_screen->hidden()) {
      Bitmap picture;
      _screen->show(over, _picture_wanted || for_file ? &picture : nullptr);
      _draw_ms = lerp(_draw_ms, _screen->paint_ms(), 0.1);
      for (const std::string& words : _screen->painter().complaints()) complain(words);
      for (const std::string& words : _assets.complaints()) complain(words);
      if (for_file) write_picture(_options.picture, picture);
      if (std::exchange(_picture_wanted, false) && !_options.saves.empty()) {
        std::error_code ignored;
        fs::create_directories(_options.saves, ignored);
        write_picture(_options.saves / std::format("picture-{}.png", _step), picture);
      }
    }
    if (due) break;

    if (_options.headless) {
      (void)_wait.after_turn(0);
    } else if ((still || stands) && !_bench_open && over.empty()) {
      // Nothing moves. The wait ends when the player does something; while the game is being made
      // it also ends ten times a second, to look whether its code changed. What the player does comes
      // to SDL alone on Linux, and to nothing that can be waited on, so there it is looked for.
      const bool expects = developing() || _scripted < _options.script.size() || _options.after > 0;
      // And with the next minute, unless it stands: then it is told as it goes on.
      if (!waits_for_the_window) (void)_wait.after_turn(15);
      else if (expects) (void)_wait.after_turn(100);
      else if (stands) (void)_wait.after_turn();
      else (void)_wait.after_turn(1 + std::int64_t(_clock.seconds_left(_played) * 1000));
      gathered = step_ms; // what was slept through is not caught up with
      _played += (now_ms() - std::exchange(last, now_ms())) / 1000;
    } else if (draw) {
      (void)_wait.after_turn(0); // showing it waited for the display
    } else {
      (void)_wait.after_turn(std::max<std::int64_t>(1, std::int64_t(step_ms - gathered - 1)));
    }
    _bus.drain_until_idle();
  }

  // Before the states hear that it is over, as a run done again is told of before it goes on.
  if (!_options.record.empty() || (!_replay.empty() && !ended_replay)) say_where_it_ends();
  tell(_game, msg::Closing{});
  for (msg::Note& n : std::exchange(_conductor->notes, {})) write_down(std::move(n));
  if (!_options.record.empty()) {
    std::ofstream out(_options.record, std::ios::binary);
    const std::string bytes = _recording.to_bytes();
    out.write(bytes.data(), std::streamsize(bytes.size()));
  }
  const Kept ended = now();
  const Kept* trouble = ended.find("trouble");
  return trouble && trouble->as_text() && !trouble->as_text()->empty() ? 1 : 0;
}

} // namespace zen
