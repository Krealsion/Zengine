#pragma once

// A game is made of states: a menu, the game itself, a pause screen. Each is one class.
//
//   class Pong : public zen::GameState {
//   public:
//     void update(double dt) override { ball += speed * dt; }
//     void draw(zen::Graphics& g) override { g.fill_circle(ball, 8, zen::colors::white); }
//
//   private:
//     zen::Vector2 ball{400, 300}, speed{240, 180};
//     ZEN_KEEP(ball, speed);
//   };
//   ZEN_GAME(Pong)
//
// States stand on a stack. The top one is played; `push` puts another over it, `pop` takes it
// away again.

#include <zengine/graphics.hpp>
#include <zengine/input.hpp>
#include <zengine/keep.hpp>
#include <zengine/messages.hpp>
#include <zengine/random.hpp>
#include <zengine/sound.hpp>
#include <zengine/timer.hpp>
#include <zengine/ui/interface.hpp>
#include <zengine/waker.hpp>
#include <zengine/wall_clock.hpp>
#include <zengine/words.hpp>

#include <concepts>
#include <functional>
#include <memory>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

namespace zen {

class StageCore;
class GameState;

namespace detail {
/// What has to be known of a type of state to make one again from its name alone, when a save is
/// loaded or the code it was made by is gone.
struct StateKind {
  std::string name;
  std::unique_ptr<GameState> (*make)() = nullptr;
  void (*keep)(GameState&, Keeper&) = nullptr;
  void (*remember)(GameState&, Keeper&) = nullptr;
};
const StateKind& add_kind(StateKind kind);

template <class T>
struct KindOf {
  // Written down before main begins, for every T the program anywhere pushes: the state a save
  // names may not have been pushed yet in this run.
  static inline const StateKind& it = add_kind(
      {std::string(type_name<T>()), [] { return std::unique_ptr<GameState>(std::make_unique<T>()); },
       [](GameState& s, Keeper& k) {
         if constexpr (KeepAccess::keeps<T>) KeepAccess::keep(static_cast<T&>(s), k);
       },
       [](GameState& s, Keeper& k) {
         if constexpr (KeepAccess::remembers<T>) KeepAccess::remember(static_cast<T&>(s), k);
       }});
};
enum class Going { Push, Replace, GoTo };
} // namespace detail

/// The window a game would like. The state named in ZEN_GAME says it, in a
/// `static zen::Window window()`; no other state is asked.
struct Window {
  std::string title = "Zengine";
  int width = 960;
  int height = 600;
  /// The game always sees a window of that size, and is drawn larger or smaller to fit the real
  /// one. Set it false, and width() and height() are the real window's and change as it does.
  bool scaled = true;
  bool resizable = true;
  /// Pictures keep their hard pixels when drawn large, and a scaled game grows by whole times.
  bool pixelated = false;
};

class GameState {
public:
  /// Make the screen here: add components to `root`. It runs whenever the state is made, which is
  /// also when a save is loaded, when the game goes back in time, and when new code takes the game
  /// over; what should happen once in a game belongs in start(). What ZEN_KEEP and ZEN_REMEMBER
  /// name is put back after it has run.
  GameState();
  virtual ~GameState();
  GameState(const GameState&) = delete;
  GameState& operator=(const GameState&) = delete;

  /// The player just got here: once for each push, replace or go_to, and once for the first state.
  virtual void start() {}
  /// Move the game on by `dt` seconds.
  virtual void update(double dt) { (void)dt; }
  /// Draw it. The components are drawn over it afterwards.
  virtual void draw(Graphics& g) { (void)g; }
  /// Another state was put over this one, or taken away from over it.
  virtual void covered() {}
  virtual void uncovered() {}
  /// This state is being taken away, or the game is over: exit() was called or the window closed,
  /// and then every state on the stack hears it, the top one first. A save made here still holds
  /// this state.
  virtual void leave() {}

  /// Seconds this state has been played.
  double time() const { return _time; }

protected:
  // ---- the screen ----
  double width() const;
  double height() const;
  Rectangle screen() const { return {0, 0, width(), height()}; }
  /// How its components look. A state begins with the theme of the one that put it in place, may set
  /// its own in its constructor, and may change it as the game runs. When it is made again, after new
  /// code, a load or a step back, it begins with the same one, and what was changed since its
  /// constructor is put back; what the constructor sets is as the code says now.
  Theme theme;
  /// How its window stands among the others: above them, without a frame, in a corner, and shown
  /// or put away by a hotkey pressed anywhere. Change it as the game runs; `hide` is done once
  /// and set back. While all of it is as it was made, the window is an ordinary one.
  msg::WindowWays window_ways;

private:
  Interface _interface; // here so that it is made after theme and before root

protected:
  /// The layout that fills the window. Add components to it.
  Layout& root;

  // ---- the player ----
  Input& input;
  /// Luck that rewinds with the game.
  Random& random;
  /// The day and the time where the player is, to the minute.
  const WallClock& wall_clock;

  // ---- other states ----
  // These happen when the update they are called in is over, so it is safe to go on after them.
  /// Put another state over this one, and hand it back to be told things:
  /// `push<Level>().number = 3;`
  template <std::derived_from<GameState> T>
  T& push();
  /// Put another state in the place of this one.
  template <std::derived_from<GameState> T>
  T& replace();
  /// Take every state away and start again with this one.
  template <std::derived_from<GameState> T>
  T& go_to();
  /// Take this state away. The game ends when there is none left.
  void pop();
  /// The nearest state below this one that is a T, or null.
  template <class T>
  T* below() const {
    for (GameState* s = under(); s; s = s->under()) {
      if (T* found = dynamic_cast<T*>(s)) return found;
    }
    return nullptr;
  }
  /// End the game.
  void exit();

  /// Set it and the state below is drawn behind this one: for a pause screen or a dialog.
  bool see_through = false;
  /// Set it and the state below also goes on being updated, without the player's input.
  bool runs_below = false;
  /// Set it when nothing here moves by itself. Half a second after the player last did something,
  /// the game then stops updating and drawing until the player does something more. It takes one
  /// update when `wall_clock` says another minute.
  bool rests = false;

  // ---- sound ----
  /// Play a .wav from the game's assets.
  void play(const std::string& file, Playing how = {});
  void play(const Tone& tone);
  /// Stop what plays on this channel, or every sound when no channel is named.
  void stop_sound(const std::string& channel = {});

  // ---- saves ----
  /// Keep the whole game, every state on the stack, under a name. Any words make a name; with
  /// none, nothing is saved and the console says so.
  void save_game(const std::string& slot = "save");
  /// Go back to it when this update is over: every state is made again and told what it was. False
  /// when there is no such save.
  bool load_game(const std::string& slot = "save");
  bool has_save(const std::string& slot = "save") const;
  void delete_save(const std::string& slot = "save");
  /// The names of the saves there are, in order.
  std::vector<std::string> saves() const;

public:
  // ---- other weaves ----
  // Public, so that a helper the game makes (a client of another weave's, say) can speak and hear
  // for it; what it says and hears is still among the game's Says<...> and Hears<...>.
  /// Say something to whoever holds a role on the bus; tell_all says it to every weave that accepts
  /// the shape. The shape has to be among the game's Says<...>, or nothing is sent and the console
  /// says so: `ZEN_GAME(Pong, zen::Hears<Reply>, zen::Says<Question>)`.
  template <class T>
  void tell(std::string role, T message) {
    if (!may_say(*loom::schema_of<T>())) return;
    send([role = std::move(role), message = std::move(message)](loom::Mail& m) {
      m.send_to_role(role, message);
    });
  }
  template <class T>
  void tell_all(T message) {
    if (!may_say(*loom::schema_of<T>())) return;
    send([message = std::move(message)](loom::Mail& m) { m.publish(message); });
  }
  /// Do this when such a message arrives, wherever on the stack this state is. Call it in the
  /// constructor, and name the shape among the game's Hears<...>.
  template <class T>
  void hear(std::function<void(const T&)> what) {
    _hears.emplace_back(&typeid(T), [what = std::move(what)](const void* message) {
      what(*static_cast<const T*>(message));
    });
  }
  /// Answer whoever sent the message that is being heard, once, with Loom's word that this is the
  /// answer to it. Call it in what `hear` was given, while that runs, and name the shape among the
  /// game's Says<...>; anywhere else there is nobody to answer, so nothing is sent and the console
  /// says so.
  template <class T>
  void answer(T message) {
    if (!may_say(*loom::schema_of<T>()) || !may_answer(*loom::schema_of<T>())) return;
    send([message = std::move(message)](loom::Mail& m) { m.answer(message); });
  }

protected:
  // ---- threads of its own ----
  /// For a thread that waits for something from outside: it calls `wake()` when that has come, and
  /// the game, also one at rest, takes an update in which to look. On Windows, as the hotkey.
  Waker waker();

  // ---- while making it ----
  /// Write a line to the workbench and the console.
  template <class... Args>
  void log(std::format_string<const Args&...> text, const Args&... values) {
    note(std::format(text, values...));
  }

private:
  friend class StageCore;
  GameState* under() const;
  void send(std::function<void(loom::Mail&)> what);
  bool may_say(const loom::Schema& shape);
  bool may_answer(const loom::Schema& shape);
  void note(std::string words);
  /// As note, in the way of what went wrong.
  void complain(std::string words);
  GameState& enter(const detail::StateKind& kind, detail::Going how);

  StageCore& _stage;
  double _time = 0;
  Theme _theme_given; ///< the one it began with
  Theme _theme_made;  ///< that one as its constructor left it
  const detail::StateKind* _kind = nullptr;
  std::vector<std::pair<const std::type_info*, std::function<void(const void*)>>> _hears;
};

template <std::derived_from<GameState> T>
T& GameState::push() {
  static_assert(std::default_initializable<T>,
                "zen: a state is made with no arguments, so that it can be made again when a save "
                "is loaded. Set its members afterwards: push<Level>().number = 3;");
  return static_cast<T&>(enter(detail::KindOf<T>::it, detail::Going::Push));
}
template <std::derived_from<GameState> T>
T& GameState::replace() {
  return static_cast<T&>(enter(detail::KindOf<T>::it, detail::Going::Replace));
}
template <std::derived_from<GameState> T>
T& GameState::go_to() {
  return static_cast<T&>(enter(detail::KindOf<T>::it, detail::Going::GoTo));
}

} // namespace zen
