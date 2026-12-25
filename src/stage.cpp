#include "waker.hpp"

#include <zengine/stage.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <exception>

namespace zen {

using detail::whole_text;

namespace {

// The stage whose code is running, for a state's constructor to find. A state is only ever made
// by its stage, on the one thread the bus runs on.
StageCore* current = nullptr;

struct Entered {
  StageCore* before;
  explicit Entered(StageCore* now) : before(std::exchange(current, now)) {}
  ~Entered() { current = before; }
};

std::map<std::string, detail::StateKind, std::less<>>& kinds() {
  static std::map<std::string, detail::StateKind, std::less<>> all;
  return all;
}

} // namespace

const detail::StateKind& detail::add_kind(StateKind kind) {
  std::string name = kind.name;
  return kinds().insert_or_assign(std::move(name), std::move(kind)).first->second;
}

PlainStage::PlainStage(const detail::StateKind& first, Window window) : _core(first, std::move(window)) {
  _core.says(emitted_schemas());
}
PlainStage::~PlainStage() = default;
loom::Value PlainStage::snapshot() const {
  return detail::held_value(_core.held());
}
void PlainStage::revive(const loom::Value& v) {
  _core.revive(as_text(loom::from_value<msg::Held>(v).kept));
}

// ---- game state ----

namespace {
StageCore& stage_now() {
  if (!current)
    throw std::logic_error("A GameState was made by itself. Use push<T>(), or ZEN_GAME(T) for the "
                           "first one.");
  return *current;
}
} // namespace

GameState::GameState()
    : theme(stage_now()._theme_to_give ? *stage_now()._theme_to_give
            : stage_now().top()        ? stage_now().top()->theme
                                       : Theme{}),
      _interface(&theme, &stage_now()._assets), root(_interface.root()), input(stage_now()._input),
      random(stage_now()._random), wall_clock(stage_now()._wall_clock), _stage(stage_now()), _theme_given(theme) {}

GameState::~GameState() = default;

double GameState::width() const { return _stage._size.x; }
double GameState::height() const { return _stage._size.y; }
GameState* GameState::under() const { return _stage.under(this); }
void GameState::send(std::function<void(loom::Mail&)> what) { _stage._words.push_back(std::move(what)); }

bool GameState::may_say(const loom::Schema& shape) {
  std::pair<std::string, std::uint32_t> named{shape.name(), shape.version()};
  if (_stage._says.contains(named)) return true;
  if (_stage._refused.insert(named).second)
    complain("The game told a " + named.first + ", which is not among its Says<...>, so it was not "
             "sent. Name it in ZEN_GAME.");
  return false;
}

bool GameState::may_answer(const loom::Schema& shape) {
  if (_stage._hearing) return true;
  complain("The game answered with a " + shape.name() + " while it was hearing no message, so there was "
           "nobody to send it to. Call answer in what `hear` was given.");
  return false;
}

void GameState::pop() { _stage._moves.push_back({detail::Going::Replace, this, nullptr, {}}); }
void GameState::exit() { _stage._over = true; }

GameState& GameState::enter(const detail::StateKind& kind, detail::Going how) {
  std::unique_ptr<GameState> made = _stage.make(kind, &theme);
  GameState& out = *made;
  _stage._moves.push_back({how, this, std::move(made), StageCore::remembered_by(out)});
  return out;
}

void GameState::play(const std::string& file, Playing how) {
  msg::PlaySound m;
  m.file = whole_text(file), m.volume = how.volume, m.pitch = how.pitch, m.side = how.side;
  m.loops = how.loops, m.channel = whole_text(how.channel);
  send([m = std::move(m)](loom::Mail& mail) { mail.send_to_role(role::sound, m); });
}

void GameState::play(const Tone& t) {
  msg::PlaySound m;
  m.volume = t.volume, m.wave = std::int64_t(t.wave), m.from = t.from;
  m.to = t.to > 0 ? t.to : t.from, m.seconds = t.seconds;
  send([m = std::move(m)](loom::Mail& mail) { mail.send_to_role(role::sound, m); });
}

void GameState::stop_sound(const std::string& channel) {
  send([channel = whole_text(channel)](loom::Mail& mail) { mail.send_to_role(role::sound, msg::StopSound{channel}); });
}

void GameState::save_game(const std::string& name) {
  const std::string slot = whole_text(name);
  if (slot.empty()) return complain("save_game was given no name, so nothing was saved.");
  std::string bytes = _stage.kept_bytes();
  send([slot, kept = as_bytes(bytes)](loom::Mail& m) {
    m.send_to_role(role::shelf, msg::Save{slot, kept});
  });
  _stage._saves[slot] = std::move(bytes);
}

bool GameState::load_game(const std::string& name) {
  const std::string slot = whole_text(name);
  if (!has_save(slot)) return false;
  _stage._to_load = slot;
  return true;
}

bool GameState::has_save(const std::string& slot) const { return _stage._saves.contains(whole_text(slot)); }

void GameState::delete_save(const std::string& name) {
  const std::string slot = whole_text(name);
  if (slot.empty()) return complain("delete_save was given no name, so nothing was deleted.");
  _stage._saves.erase(slot);
  send([slot](loom::Mail& m) { m.send_to_role(role::shelf, msg::DropSave{slot}); });
}

std::vector<std::string> GameState::saves() const {
  std::vector<std::string> out;
  for (const auto& [slot, kept] : _stage._saves) out.push_back(slot);
  return out;
}

void GameState::note(std::string words) {
  send([words = std::move(words)](loom::Mail& m) {
    m.send_to_role(role::conductor, msg::Note{whole_text(words), false});
  });
}

void GameState::complain(std::string words) {
  send([words = std::move(words)](loom::Mail& m) {
    m.send_to_role(role::conductor, msg::Note{whole_text(words), true});
  });
}

Waker GameState::waker() { return _stage.waker(); }

// ---- stage ----

Waker StageCore::waker() {
  if (!_bell) {
    _bell = std::make_shared<detail::Bell>();
    _words.push_back([event = _bell->handle()](loom::Mail& mail) { mail.send_to_role(role::conductor, msg::WakeOn{event}); });
  }
  return Waker(_bell);
}

StageCore::~StageCore() {
  const Entered entered(this);
  while (!_stack.empty()) _stack.pop_back(); // from the top, as they came to lean on each other
}

GameState* StageCore::under(const GameState* s) const {
  for (std::size_t i = 0; i < _stack.size(); ++i) {
    if (_stack[i].get() == s) return i ? _stack[i - 1].get() : nullptr;
  }
  return top(); // made, and not yet on the stack
}

void StageCore::says(const std::vector<std::shared_ptr<const loom::Schema>>& shapes) {
  for (const auto& shape : shapes) _says.emplace(shape->name(), shape->version());
}

template <class F>
void StageCore::guarded(const char* doing, F&& what) {
  // A game being written throws. The player sees what it said, the game stands still, and new
  // code or a step back in time sets it going again.
  const Entered entered(this);
  try {
    what();
    return;
  } catch (const std::exception& e) {
    _trouble = std::string(doing) + ": " + e.what();
  } catch (...) {
    _trouble = std::string(doing) + ": something was thrown that is not a std::exception.";
  }
  _moves.clear();
  _words.push_back([words = _trouble](loom::Mail& m) {
    m.send_to_role(role::conductor, msg::Note{whole_text(words), true});
  });
}

std::unique_ptr<GameState> StageCore::make(const detail::StateKind& kind, const Theme* theme) {
  note_remembered(); // it may be the next of a kind that has something new to remember
  std::unique_ptr<GameState> made;
  {
    // The theme it begins with is there for its constructor to see and to change.
    struct Given {
      const Theme*& now;
      ~Given() { now = nullptr; }
    } until_made{_theme_to_give = theme};
    made = kind.make();
  }
  made->_theme_made = made->theme;
  made->_kind = &kind;
  if (const Kept* memory = _memory.find(kind.name)) {
    Keeper k = Keeper::loading(*memory);
    kind.remember(*made, k);
  }
  return made;
}

void StageCore::begin(const msg::Begin& m) {
  _asset_folder = m.assets;
  _being_made = m.being_made;
  _assets = Assets(detail::path_of(m.assets));
  if (_handed) _assets.hand(_handed);
  _saves.clear();
  for (const msg::Save& s : m.saves) {
    if (!s.slot.empty()) _saves[s.slot] = as_text(s.kept);
  }
  if (auto memory = Kept::from_bytes(as_text(m.remembered)); memory && memory->map() && !_begun) {
    _memory = std::move(*memory);
    _memory_said = as_text(m.remembered);
  }
  _words.push_back([w = _window](loom::Mail& mail) {
    mail.send_to_role(role::screen,
                      msg::WindowWish{whole_text(w.title), w.width, w.height, w.scaled, w.resizable, w.pixelated});
  });
  if (_begun) return;
  _begun = true;
  _size = Vector2(_window.width, _window.height);
  _random = Random(std::uint64_t(m.seed));
  guarded("Starting the game", [&] {
    _stack.push_back(make(_first));
    top()->start();
  });
}

void StageCore::drop_top(std::vector<std::unique_ptr<GameState>>& gone) {
  _stack.back()->leave();
  note_remembered(); // with what it did as it left, while it is still there to be asked
  gone.push_back(std::move(_stack.back()));
  _stack.pop_back();
}

void StageCore::catch_up(const Move& move) {
  // It was made before the one it follows had left. What was set on it since then holds: the state
  // that takes over has the last word, and only the rest comes from the one that left.
  const Kept* now = _memory.find(move.to->_kind->name);
  if (!now || !now->map()) return;
  const Kept own = remembered_by(*move.to);
  Kept fresh(Kept::Map{});
  for (const auto& [name, value] : *now->map()) {
    const Kept *is = own.find(name), *was = move.made.find(name);
    if (is && was && *is == *was) fresh[name] = value;
  }
  Keeper k = Keeper::loading(fresh);
  move.to->_kind->remember(*move.to, k);
}

void StageCore::settle_moves() {
  // What is taken away is kept until the end: a state may still be telling another about itself.
  std::vector<std::unique_ptr<GameState>> gone;
  for (int rounds = 0; !_moves.empty(); ++rounds) {
    if (rounds > 100) throw std::runtime_error("States keep pushing states as they start.");
    std::vector<Move> moves = std::exchange(_moves, {});
    for (Move& move : moves) {
      const auto at = std::find_if(_stack.begin(), _stack.end(),
                                   [&](const auto& s) { return s.get() == move.from; });
      // A state that asked twice, or that an earlier move already took away.
      if (at == _stack.end() && move.how != detail::Going::GoTo) continue;
      const std::size_t place = std::size_t(at - _stack.begin());
      GameState* const was_top = top();

      if (move.how == detail::Going::GoTo) {
        while (!_stack.empty()) drop_top(gone);
      } else if (move.how == detail::Going::Replace) {
        while (_stack.size() > place) drop_top(gone);
      } else if (top()) {
        top()->covered();
      }
      if (move.to) {
        catch_up(move);
        _stack.push_back(std::move(move.to));
        top()->start();
      } else if (top() && top() != was_top) {
        top()->uncovered();
      }
    }
  }
}

void StageCore::update_once(double dt) {
  std::size_t first = _stack.size() - 1;
  while (first > 0 && _stack[first]->runs_below) --first;
  if (first + 1 < _stack.size()) {
    // Those below see a player who does nothing.
    Input theirs = std::exchange(_input, Input{});
    for (std::size_t i = first; i + 1 < _stack.size(); ++i) {
      _stack[i]->update(dt);
      _stack[i]->_time += dt;
    }
    _input = std::move(theirs);
  }
  GameState* const s = top();
  _input._typed_asked = false;
  s->update(dt);
  s->_time += dt;
  settle_moves();
  if (_stack.empty()) _over = true;
}

void StageCore::apply_load() {
  const std::string slot = *std::exchange(_to_load, std::nullopt);
  const auto found = _saves.find(slot);
  if (found == _saves.end()) return;
  if (const auto kept = Kept::from_bytes(found->second)) take_back(*kept, false);
}

void StageCore::lay_out(double dt) {
  for (std::size_t i = 0; i < _stack.size(); ++i) {
    if (i + 1 < _stack.size()) _stack[i]->_interface.let_go_of_mouse();
    if (i + 1 == _stack.size() || _stack[i + 1]->see_through) _stack[i]->_interface.lay_out(_size, dt);
  }
}

void StageCore::step(const msg::Step& m) {
  std::vector<Event> events;
  events.reserve(m.events.size());
  for (const msg::InputEvent& e : m.events) {
    // It is no news of the player's, so a game at rest goes on resting.
    if (Event::Kind(e.kind) == Event::Kind::Clock) _wall_clock.say(e.which, e.x);
    else events.push_back({Event::Kind(e.kind), e.which, {e.x, e.y}, e.text});
  }
  if (!_begun) return;
  _size = {std::max(1.0, m.width), std::max(1.0, m.height)};
  const double moved_on = m.times > 0 ? m.dt : 0;
  _raw.step(moved_on, events);
  _input.step(moved_on, events);
  const bool woken = _bell && _bell->rung();
  _still = events.empty() && !woken ? _still + moved_on * double(m.times) : 0;

  if (_trouble.empty() && !_stack.empty() && !_over) {
    const auto doing = [&] { return "In " + top()->_kind->name; };
    const std::string in = doing();
    guarded(in.c_str(), [&] {
      for (std::int64_t i = 0; i < std::clamp<std::int64_t>(m.times, 0, 600) && !_stack.empty(); ++i) {
        if (i) _raw.step(m.dt, {}), _input.step(m.dt, {}); // nothing happened, and time went on
        GameState* const s = top();
        _input._over = _raw._over; // what covered the game there may be gone, with the mouse at rest
        s->_interface.handle(_raw, _input);
        settle_moves(); // a button may have left this state, whose update would be one too many
        if (_stack.empty()) {
          _over = true;
          break;
        }
        if (top() == s) update_once(m.dt);
        if (_to_load) apply_load();
        lay_out(m.dt);
      }
      if (m.times <= 0) lay_out(0); // only to be looked at
    });
  }
  if (++_since_remembered >= 120) {
    _since_remembered = 0;
    note_remembered();
  }
  draw(m.number);
  if (_over) {
    note_remembered();
    _words.push_back([](loom::Mail& mail) { mail.send_to_role(role::conductor, msg::Quit{}); });
  }
}

void StageCore::draw(std::int64_t step) {
  if (_stack.empty() && _trouble.empty()) return;
  Graphics g(_size, &_assets);
  msg::Picture picture;
  picture.step = _drawn = step;
  if (_trouble.empty()) {
    const std::string in = "Drawing " + top()->_kind->name;
    guarded(in.c_str(), [&] {
      std::size_t first = _stack.size() - 1;
      while (first > 0 && _stack[first]->see_through) --first;
      g.clear(_stack[first]->theme.ground);
      for (std::size_t i = first; i < _stack.size(); ++i) {
        g.next_band();
        _stack[i]->draw(g);
        g.next_band();
        _stack[i]->_interface.draw(g);
      }
      if (_boxes) {
        const auto over = g.layer(2000);
        top()->_interface.draw_boxes(g);
      }
    });
  }
  if (!_trouble.empty()) {
    (void)g.take_ink();
    draw_trouble(g);
  }
  picture.ink = as_bytes(g.take_ink());
  if (GameState* const s = top()) {
    Interface& ui = s->_interface;
    picture.cursor = std::int64_t(ui.cursor());
    picture.wants_words = ui.wants_words() || _input._typed_asked;
    // Half a second for a button to fade and a list to come to rest. Not while words are typed: the
    // caret blinks.
    picture.rests = !_trouble.empty() || (s->rests && _still > 0.5 && !ui.wants_words());
    // The window's ways, once a state asks one, each time they change.
    if (s->window_ways != _ways_sent) {
      msg::WindowWays ways = s->window_ways;
      ways.place = whole_text(ways.place), ways.hotkey = whole_text(ways.hotkey);
      s->window_ways.hide = false;
      _ways_sent = s->window_ways;
      _words.push_back([ways = std::move(ways)](loom::Mail& m) { m.send_to_role(role::screen, ways); });
    }
    if (auto copied = ui.take_copied()) {
      _words.push_back([words = std::move(*copied)](loom::Mail& m) {
        m.send_to_role(role::screen, msg::Copy{whole_text(words)});
      });
    }
  } else {
    picture.rests = true; // its first state could not be made, and that is all there is to show
  }
  for (std::string& words : _assets.complaints()) {
    _words.push_back([words = std::move(words)](loom::Mail& m) {
      m.send_to_role(role::conductor, msg::Note{whole_text(words), true});
    });
  }
  _rested = picture.rests;
  _words.push_back([picture = std::move(picture)](loom::Mail& m) {
    m.send_to_role(role::screen, picture);
  });
}

void StageCore::draw_trouble(Graphics& g) const {
  g.clear(Color::hex(0x1b1417));
  const double wide = std::min(720.0, _size.x - 48), x = (_size.x - wide) / 2;
  double y = _size.y * 0.28;
  g.fill_rectangle({x, y, 4, 34}, Color::hex(0xe5484d), 2);
  g.draw_text("The game stopped", {x + 18, y}, 28, colors::white);
  y += 56;
  const Vector2 room = g.measure_text(_trouble, 18, wide);
  g.draw_text(_trouble, {x, y, wide, room.y}, 18, Color::hex(0xf0c9c9), Align::Start);
  y += room.y + 28;
  g.draw_text(_being_made ? "Mend the code and save it, and the game goes on from where it was."
                          : "That should not have happened. Close it and start it again; what was saved is safe.", {x, y, wide, 48},
              16, Color::hex(0xa08c90), Align::Start);
}

// ---- what is kept ----

Kept StageCore::remembered_by(GameState& state) {
  Kept out(Kept::Map{});
  Keeper k = Keeper::saving(out);
  state._kind->remember(state, k);
  return out;
}

Kept StageCore::memory() const {
  Kept out = _memory;
  for (const auto& s : _stack) {
    Kept own = remembered_by(*s);
    if (!own.map()->empty()) out[s->_kind->name] = std::move(own);
  }
  return out;
}

void StageCore::note_remembered() {
  guarded("Remembering", [&] {
    _memory = memory();
    if (_memory.map()->empty()) return;
    std::string bytes = _memory.to_bytes();
    if (bytes == _memory_said) return;
    _words.push_back([kept = as_bytes(bytes)](loom::Mail& m) {
      m.send_to_role(role::shelf, msg::Remember{kept});
    });
    _memory_said = std::move(bytes);
  });
}

Kept StageCore::kept() const {
  if (_unmade) return *_unmade;
  detail::KeptWriter to;
  Keeper all(to);
  write_kept(all);
  all.close();
  return to.tree();
}

std::string StageCore::kept_bytes() const {
  if (_unmade) return _unmade->to_bytes();
  detail::KeptWriter to;
  Keeper all(to);
  write_kept(all);
  all.close();
  return std::string(as_text(to.bytes()));
}

void StageCore::write_kept(Keeper& to) const {
  // Straight into bytes: a game in a box is put down after each step it takes.
  to._to->name(*to._map, "states");
  to._to->list(_stack.size());
  const GameState* below = nullptr;
  for (const auto& s : _stack) {
    Keeper each(*to._to);
    each("is", s->_kind->name);
    each("time", s->_time);
    // Only what making it again would not give it: what the code says of a theme is the code's.
    if (s->_theme_given != (below ? below->theme : Theme{})) each("begins", s->_theme_given);
    if (s->theme != s->_theme_made) each("theme", s->theme);
    below = s.get();
    each.inside("kept", [&](Keeper& k) { s->_kind->keep(*s, k), s->_kind->remember(*s, k); });
    each.inside("ui", [&](Keeper& k) { s->_interface.keep(k); });
    each.close();
  }
  to("random", _random);
  to("raw", _raw);
  to("input", _input);
  to("clock", _wall_clock);
}

void StageCore::take_back(const Kept& from, bool input_too) {
  // Everything is made anew and then told what it was. New code, a save and a step back in time
  // all come this way, so a state that survives one survives the others. What it was before is
  // put back when a state cannot be made.
  if (!input_too) note_remembered(); // a best score made since it was last noted
  struct Before {
    StageCore& stage;
    std::vector<std::unique_ptr<GameState>> stack;
    Random random;
    Input raw, input;
    WallClock wall_clock;
    bool done = false;
    ~Before() {
      if (!done) {
        std::swap(stage._stack, stack);
        stage._random = random, stage._raw = raw, stage._input = input, stage._wall_clock = wall_clock;
      }
      while (!stack.empty()) stack.pop_back();
    }
  } before{*this, std::exchange(_stack, {}), _random, _raw, _input, _wall_clock};
  _moves.clear();
  _trouble.clear();
  Keeper k = Keeper::loading(from);
  k("random", _random);
  if (input_too) {
    k("raw", _raw);
    k("input", _input);
    k("clock", _wall_clock); // until the next step says what it is by then
  }
  const Kept* states = from.find("states");
  if (states && states->list()) {
    for (const Kept& each : *states->list()) {
      const Kept* is = each.find("is");
      const std::string* name = is ? is->as_text() : nullptr;
      const auto kind = name ? kinds().find(*name) : kinds().end();
      if (kind == kinds().end()) {
        _words.push_back([name = name ? *name : std::string("?")](loom::Mail& m) {
          m.send_to_role(role::conductor,
                         msg::Note{"There is no state called " + name + " any more.", true});
        });
        continue;
      }
      Theme begins;
      const Kept* given = each.find("begins");
      if (given) Keeper::load(*given, begins);
      _stack.push_back(make(kind->second, given ? &begins : nullptr));
      GameState& s = *top();
      Keeper own = Keeper::loading(each);
      own("time", s._time);
      own("theme", s.theme);
      if (const Kept* kept = each.find("kept")) {
        Keeper members = Keeper::loading(*kept);
        s._kind->keep(s, members);
        // A save is of one game, and what is remembered is of all of them: a best score must not
        // go back down because an old game was taken up again.
        if (input_too) s._kind->remember(s, members);
      }
      // Laid out first, so that there are components for what is kept of them to go to.
      s._interface.lay_out(_size, 0);
      if (const Kept* ui = each.find("ui")) {
        Keeper parts = Keeper::loading(*ui);
        if (!s._interface.keep(parts)) {
          // The rows of a long list are built where it is scrolled to: one layout moves it there, and
          // the next has them.
          s._interface.lay_out(_size, 0), s._interface.lay_out(_size, 0);
          Keeper again = Keeper::loading(*ui);
          s._interface.keep(again);
        }
      }
      s._interface.lay_out(_size, 0);
    }
  }
  if (_stack.empty()) {
    _stack.push_back(make(_first));
    top()->start();
  }
  before.done = true;
}

void StageCore::become(const char* doing, Kept from) {
  // Until all of it is made, the game is what it was told to be and not what there is of it: code
  // that throws in a constructor is mended, and takes the same game over.
  _unmade = std::move(from);
  // Also of states that are not on the stack, which the states kept say nothing of.
  if (const Kept* memory = _unmade->find("memory"); memory && memory->is_map()) _memory = *memory;
  guarded(doing, [&] {
    take_back(*_unmade, true);
    _unmade.reset();
  });
}

void StageCore::recall(std::string_view kept) {
  auto from = Kept::from_bytes(kept);
  if (!from || !_begun) return;
  _over = false;
  _still = 0;
  become("Going back", std::move(*from));
}

void StageCore::change(const std::string& path, std::string_view kept) {
  const auto value = Kept::from_bytes(kept);
  if (!value || !_begun) return;
  if (_unmade) {
    if (Kept* at = _unmade->at(path)) *at = *value;
    return;
  }
  guarded("Changing a value", [&] {
    // Told to the state as it stands, without making it again, so nothing else is disturbed.
    Kept all = this->kept();
    Kept* at = all.at(path);
    const Kept* states = all.find("states");
    if (!at || !states) return;
    *at = *value;
    for (std::size_t i = 0; i < _stack.size() && i < states->list()->size(); ++i) {
      if (const Kept* own = (*states->list())[i].find("kept")) {
        Keeper k = Keeper::loading(*own);
        _stack[i]->_kind->keep(*_stack[i], k);
        _stack[i]->_kind->remember(*_stack[i], k);
      }
    }
    _still = 0;
  });
}

loom::Bytes StageCore::held() const {
  if (_unmade) {
    Kept out = *_unmade;
    out["assets"] = _asset_folder;
    out["width"] = _size.x;
    out["height"] = _size.y;
    out["trouble"] = _trouble;
    if (!out.find("memory")) out["memory"] = memory(); // it is there when the game waits to be made
    return as_bytes(out.to_bytes());
  }
  detail::KeptWriter to(_kept_size + _kept_size / 16);
  Keeper all(to);
  write_kept(all);
  all("assets", _asset_folder);
  all("width", _size.x);
  all("height", _size.y);
  all("trouble", _trouble);
  const Kept memory_now = memory();
  all("memory", memory_now);
  all.close();
  loom::Bytes out = to.bytes();
  _kept_size = out.size();
  return out;
}

void StageCore::revive(std::string_view bytes) {
  auto from = Kept::from_bytes(bytes);
  const Kept* states = from ? from->find("states") : nullptr;
  if (!states || !states->list() || states->list()->empty()) return; // it had not begun
  Keeper k = Keeper::loading(*from);
  k("width", _size.x);
  k("height", _size.y);
  if (!_begun) {
    // New code, made a moment ago and not yet told where the files are: until its Begin comes, they are where they
    // were. One that has heard its Begin goes on elsewhere, and what it kept may be from another folder.
    k("assets", _asset_folder);
    _assets = Assets(detail::path_of(_asset_folder));
    if (_handed) _assets.hand(_handed);
  }
  _begun = true;
  become("Taking the game into its new code", std::move(*from));
}

void StageCore::assets_changed() {
  _assets.forget();
  _still = 0;
}

void StageCore::files(const msg::Files& m) {
  auto all = std::make_shared<std::map<std::string, std::string>>();
  for (const msg::File& f : m.files) (*all)[f.name] = as_text(f.bytes);
  _handed = std::move(all);
  _assets.hand(_handed);
  _still = 0;
}

void StageCore::closing() {
  // The window was closed. Every state hears it, with the stack still whole, so that one that
  // saves as it leaves saves all of the game. A game that broke down keeps the save it had.
  if (_trouble.empty()) {
    guarded("Leaving the game", [&] {
      for (std::size_t i = _stack.size(); i-- > 0;) _stack[i]->leave();
    });
  }
  _moves.clear();
  note_remembered();
}

void StageCore::hear(const std::type_info& type, const void* message) {
  if (!_trouble.empty()) return;
  struct Hearing {
    bool& now;
    ~Hearing() { now = false; }
  } until_heard{_hearing = true};
  guarded("Hearing a message", [&] {
    // Every state that listens, from the top, as they stood when it came.
    std::vector<GameState*> all;
    for (const auto& s : _stack) all.push_back(s.get());
    for (std::size_t i = all.size(); i-- > 0;) {
      for (const auto& [what, then] : all[i]->_hears) {
        if (*what == type) then(message);
      }
    }
    settle_moves();
    _still = 0;
  });
  // Nobody takes a step on a picture that rests. One more, that does not, and it is updated again.
  if (_rested) draw(_drawn);
}

void StageCore::speak(loom::Mail& mail) {
  const std::vector<Words> words = std::exchange(_words, {});
  for (const Words& each : words) each(mail);
}

} // namespace zen
