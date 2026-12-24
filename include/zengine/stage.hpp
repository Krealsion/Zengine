#pragma once

// The stage is the weave a game runs in: it holds the states, hands them what the player did, and
// sends off what they draw. StageCore is all of it that does not depend on which game it is;
// Stage ties that to Loom, for one game's first state and the messages it hears and says.

#include <zengine/game_state.hpp>
#include <zengine/messages.hpp>

#include <map>
#include <optional>
#include <set>

namespace zen {

/// The messages of other weaves a game hears and says, beyond what Zengine's own say.
template <class... T>
struct Hears {};
template <class... T>
struct Says {};

class StageCore {
public:
  StageCore(const detail::StateKind& first, Window window) : _first(first), _window(std::move(window)) {}
  ~StageCore();
  /// The shapes the weave it runs in declares it says. What is not among them is not sent, also
  /// where Loom would let it by, so that a game speaks no less once it is handed out.
  void says(const std::vector<std::shared_ptr<const loom::Schema>>& shapes);

  void begin(const msg::Begin& begin);
  void step(const msg::Step& step);
  void recall(std::string_view kept);
  void change(const std::string& path, std::string_view kept);
  void assets_changed();
  void files(const msg::Files& files);
  void show_boxes(bool on) { _boxes = on; }
  void closing();
  void hear(const std::type_info& type, const void* message);

  /// All it is, as new code or a step back takes it over; `held` is the same, as Loom carries it.
  std::string snapshot() const { return std::string(as_text(held())); }
  loom::Bytes held() const;
  void revive(std::string_view kept);

  /// Say what has gathered to be said.
  void speak(loom::Mail& mail);

  // What a test asks.
  GameState* top() const { return _stack.empty() ? nullptr : _stack.back().get(); }
  Interface* interface_of_top() const { return top() ? &top()->_interface : nullptr; }
  std::size_t depth() const { return _stack.size(); }
  const std::string& trouble() const { return _trouble; }
  Kept kept() const;

  /// The game's waker, and the player told of it, once.
  Waker waker();

private:
  friend class GameState;
  using Words = std::function<void(loom::Mail&)>;
  struct Move {
    detail::Going how;
    GameState* from;
    std::unique_ptr<GameState> to; ///< null to pop
    Kept made; ///< what `to` remembered when it was made, before anything was set on it
  };

  /// `theme` is what it begins with; when null, that of the state it will stand on.
  std::unique_ptr<GameState> make(const detail::StateKind& kind, const Theme* theme = nullptr);
  void settle_moves();
  void drop_top(std::vector<std::unique_ptr<GameState>>& gone);
  /// Tell the state a move puts in place what is remembered of its kind now, but for what was set
  /// on it.
  void catch_up(const Move& move);
  void update_once(double dt);
  void lay_out(double dt);
  void draw(std::int64_t step);
  void draw_trouble(Graphics& g) const;
  void take_back(const Kept& from, bool input_too);
  /// Be the game that was kept, or show why it cannot be made and go on keeping it.
  void become(const char* doing, const Kept& from);
  void apply_load();
  void note_remembered();
  /// What is remembered, with what the states on the stack have now.
  Kept memory() const;
  /// What a state remembers now, by its members' names.
  static Kept remembered_by(GameState& state);
  /// Write what `kept` gives, name by name.
  void write_kept(Keeper& to) const;
  std::string kept_bytes() const;
  template <class F>
  void guarded(const char* doing, F&& what);
  GameState* under(const GameState* s) const;

  const detail::StateKind& _first;
  Window _window;
  std::vector<std::unique_ptr<GameState>> _stack;
  const Theme* _theme_to_give = nullptr; ///< while a state is made that is told what to begin with
  std::optional<Kept> _unmade; ///< the game as it was told to be, while its states cannot be made
  std::vector<Move> _moves;
  std::vector<Words> _words;
  Input _raw, _input;
  Random _random;
  WallClock _wall_clock;
  Assets _assets;
  std::shared_ptr<const std::map<std::string, std::string>> _handed; ///< the files, when it was given them
  std::string _asset_folder;
  std::set<std::pair<std::string, std::uint32_t>> _says, _refused; ///< shapes; refused: said so once
  Vector2 _size{960, 600};
  std::map<std::string, std::string> _saves; ///< the kept bytes of each, by slot
  Kept _memory{Kept::Map{}};                 ///< what states remember, by type
  std::string _memory_said;
  /// As the screen was last told, with `hide` set back; nothing is sent while all of it is as made.
  msg::WindowWays _ways_sent;
  std::optional<std::string> _to_load;
  std::string _trouble;
  std::shared_ptr<detail::Bell> _bell; ///< null until a waker is asked for
  bool _being_made = true;
  double _still = 0; ///< seconds since the player last did something, or the game was woken
  std::int64_t _drawn = 0; ///< the step of the last picture
  bool _rested = false;    ///< it said that nothing changes until the player does something
  int _since_remembered = 0;
  mutable std::size_t _kept_size = 0; ///< of the last snapshot, which the next will be about as large as
  bool _begun = false, _over = false, _boxes = false;
  bool _hearing = false; ///< a message of another weave's, which can be answered
};

namespace detail {

/// msg::Held with these bytes in it, which are handed on and not copied.
inline loom::Value held_value(loom::Bytes kept) {
  loom::Value v(loom::schema_of<msg::Held>());
  v.set("kept", loom::Cell::bytes(std::move(kept)));
  return v;
}

/// What every stage does with Zengine's own messages. `Self` has a StageCore called `core()`.
template <class Self>
class StageHandlers {
public:
  void on(const msg::Begin& m, loom::Mail& mail) { core().begin(m), core().speak(mail); }
  void on(const msg::Step& m, loom::Mail& mail) { core().step(m), core().speak(mail); }
  void on(const msg::Recall& m, loom::Mail& mail) { core().recall(as_text(m.kept)), core().speak(mail); }
  void on(const msg::Change& m, loom::Mail& mail) {
    core().change(m.path, as_text(m.kept)), core().speak(mail);
  }
  void on(const msg::AssetsChanged&, loom::Mail&) { core().assets_changed(); }
  void on(const msg::Files& m, loom::Mail&) { core().files(m); }
  void on(const msg::ShowBoxes& m, loom::Mail&) { core().show_boxes(m.on); }
  void on(const msg::Closing&, loom::Mail& mail) { core().closing(), core().speak(mail); }

private:
  StageCore& core() { return static_cast<Self*>(this)->core(); }
};

template <class... Heard>
using StageAccepts = loom::Accept<msg::Begin, msg::Step, msg::Recall, msg::Change, msg::AssetsChanged,
                                  msg::Files, msg::ShowBoxes, msg::Closing, Heard...>;
template <class... Said>
using StageEmits = loom::Emit<msg::Picture, msg::WindowWish, msg::WindowWays, msg::Copy, msg::PlaySound, msg::StopSound,
                              msg::Save, msg::DropSave, msg::Remember, msg::Note, msg::WakeOn, msg::Quit, Said...>;

template <class First>
Window window_of() {
  if constexpr (requires { { First::window() } -> std::convertible_to<Window>; }) {
    return First::window();
  } else {
    return {};
  }
}

} // namespace detail

/// The stage of a game that speaks with no weaves but Zengine's. It is compiled once, in Zengine,
/// and not in each game: that is a second less to wait each time a game's code changes.
class PlainStage : public loom::WeaveBase<PlainStage, msg::Held, detail::StageAccepts<>,
                                          detail::StageEmits<>>,
                   public detail::StageHandlers<PlainStage> {
public:
  PlainStage(const detail::StateKind& first, Window window);
  ~PlainStage() override;
  loom::Value snapshot() const override;
  void revive(const loom::Value& v) override;
  StageCore& core() { return _core; }

private:
  StageCore _core;
};

template <class First, class Hear = Hears<>, class Say = Says<>>
class Stage;

template <class First>
class Stage<First, Hears<>, Says<>> : public PlainStage {
public:
  Stage() : PlainStage(detail::KindOf<First>::it, detail::window_of<First>()) {}
};

template <class First, class... Heard, class... Said>
class Stage<First, Hears<Heard...>, Says<Said...>>
    : public loom::WeaveBase<Stage<First, Hears<Heard...>, Says<Said...>>, msg::Held,
                             detail::StageAccepts<Heard...>,
                             detail::StageEmits<Said...>>,
      public detail::StageHandlers<Stage<First, Hears<Heard...>, Says<Said...>>> {
public:
  Stage() : _core(detail::KindOf<First>::it, detail::window_of<First>()) {
    _core.says(this->emitted_schemas());
  }

  using detail::StageHandlers<Stage>::on;
  template <class T>
    requires(std::same_as<T, Heard> || ...)
  void on(const T& m, loom::Mail& mail) {
    _core.hear(typeid(T), &m), _core.speak(mail);
  }

  loom::Value snapshot() const override { return detail::held_value(_core.held()); }
  void revive(const loom::Value& v) override {
    _core.revive(as_text(loom::from_value<msg::Held>(v).kept));
  }

  StageCore& core() { return _core; }

private:
  StageCore _core;
};

/// Mount a stage written into this program on a bus, at `role`.
template <class S>
loom::WeaveId mount_stage(loom::Switchboard& bus, std::string role, S** stage = nullptr) {
  auto weave = std::make_unique<S>();
  S* raw = weave.get();
  loom::Grant grant = loom::emit_default_grant(*raw);
  loom::allow_poke_answers(grant);
  loom::allow_describe_answers(grant);
  const loom::WeaveId id = bus.register_weave(std::move(weave), std::move(grant), std::move(role));
  raw->zen_set_self(id);
  if (stage) *stage = raw;
  return id;
}

} // namespace zen

/// This is a game, and it begins with this state. It stands once, in one .cpp file, outside any
/// namespace. A game that speaks with other weaves names what it hears and says:
/// `ZEN_GAME(Pong, zen::Hears<Reply>, zen::Says<Question>)`.
#if defined(ZENGINE_AS_WEAVE)
#define ZEN_GAME(...)                                                                              \
  namespace zen_the_game {                                                                         \
  class Game final : public ::zen::Stage<__VA_ARGS__> {};                                          \
  }                                                                                                \
  ZEN_EXPORT_WEAVE(zen_the_game::Game)
#elif defined(ZENGINE_IN_TEST)
// A test includes the game's source and makes its own.
#define ZEN_GAME(...)
#else
#define ZEN_GAME(...)                                                                              \
  loom::WeaveId zen_mount_game(loom::Switchboard& bus) {                                           \
    return ::zen::mount_stage<::zen::Stage<__VA_ARGS__>>(bus, ::zen::role::game);                  \
  }
#endif
