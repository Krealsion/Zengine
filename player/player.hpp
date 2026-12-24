#pragma once

// The player runs a game: it opens the window, keeps time, and answers for everything outside the
// game. While a game is being made it also watches its code, puts new code in as soon as it is
// built, and remembers every moment of the last minute so that it can be gone back to.

#include "clock.hpp"
#include "screen.hpp"
#include "shelf.hpp"
#include "sounder.hpp"
#include "workbench.hpp"
#include "workshop.hpp"

#include <zen/host/reactor.hpp>
#include <zen/kernel/kernel.hpp>

#include <deque>
#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace zen {

/// Hears what the game and the workbench tell the one that keeps time. What to do about it is the
/// player's to say.
class Conductor : public loom::WeaveBase<
                      Conductor, msg::Held, loom::Accept<msg::Note, msg::WakeOn, msg::Quit, msg::Drive>,
                      loom::Emit<msg::Begin, msg::Step, msg::Recall, msg::AssetsChanged, msg::ShowBoxes,
                                 msg::Closing, msg::Watched, msg::PlaySound, msg::StopSound>> {
public:
  void on(const msg::Note& m, loom::Mail&) { notes.push_back(m); }
  void on(const msg::Quit&, loom::Mail& mail) { (mail.sender() == game ? quit : bench_quit) = true; }
  void on(const msg::Drive& m, loom::Mail&) { drives.push_back(m); }
  void on(const msg::WakeOn& m, loom::Mail& mail);
  /// Whether a thread of the game's has woken it since this was last asked.
  bool woken();

  Conductor() = default;
  ~Conductor() override;

  loom::WeaveId game;
  std::vector<msg::Note> notes;
  std::vector<msg::Drive> drives;
  bool quit = false, bench_quit = false;
  std::int64_t wakes = 0; ///< the event that says so, ours to close; 0 for none
};

class Player {
public:
  struct Event {
    double at = 0; ///< in the game's seconds
    msg::InputEvent what;
    std::string click; ///< words to click on, when it is that
  };
  struct Options {
    std::string name = "game";
    std::filesystem::path program;       ///< this program
    std::filesystem::path assets, saves;
    std::optional<Recipe> recipe;        ///< how the game is built, while it is being made
    std::vector<std::pair<std::filesystem::path, std::string>> weaves; ///< libraries, and their roles
    std::function<loom::WeaveId(loom::Switchboard&)> built_in;         ///< the game, when it is in this program
    bool headless = false, workbench = false, silent = false;
    std::filesystem::path picture;       ///< write what is on the screen here, and end
    double after = 0;                    ///< how many seconds in; without a picture, when to end
    std::vector<Event> script;
    std::filesystem::path record, replay;
    std::int64_t seed = 0;               ///< 0 takes one from the clock
    std::optional<ClockSet> clock;       ///< what the clock on the wall says as it begins; nothing takes the machine's
    int width = 0, height = 0;
  };

  explicit Player(Options options);
  ~Player();
  /// Run the game until it is over. What to exit the program with.
  int run();

  /// What the game keeps, as it stands, and the last of what it and the player said.
  Kept now();
  const std::deque<msg::Note>& said() const { return _said; }

private:
  struct Loaded {
    std::string name, role;
    std::filesystem::path file;       ///< the library as it is built
    std::filesystem::path running;    ///< the copy of it that is loaded
    std::filesystem::file_time_type stamp{};
    std::uintmax_t size = 0;
    loom::WeaveId id;
    bool changing = false;            ///< it was different at the last look too
    std::filesystem::file_time_type next_stamp{}; ///< what was there then, and since when it is so
    std::uintmax_t next_size = 0;
    double next_since = 0;
  };
  struct Moment {
    std::int64_t step = 0;
    loom::Bytes kept;
  };

  void load(Loaded& w);
  bool can_begin(const Loaded& w) const;
  std::filesystem::path copy_of(const Loaded& w);
  void look_for_new_code();
  bool renew(Loaded& w);
  void begin();
  /// Take the game to what it kept once: it knows then what it knew then.
  void recall(const loom::Bytes& kept);
  template <class M>
  void tell(loom::WeaveId to, const M& m) {
    _bus.send(to, loom::Message(loom::to_value(m), _conductor_id));
    _bus.drain_until_idle();
  }
  void own_keys();
  void drive(const msg::Drive& d);
  void step_game(int times);
  void go_to(std::int64_t step);
  void remember_moment();
  void step_workbench();
  void open_workbench(bool open);
  void play_script();
  std::vector<Mark> banner();
  void say(const std::string& words, bool trouble);
  void write_down(msg::Note note);
  /// Write down what went wrong, unless it was said already.
  void complain(const std::string& words);
  /// At which step a run that is written down or done again ends, and in what state.
  void say_where_it_ends();
  void write_picture(const std::filesystem::path& file, const Bitmap& picture);
  bool developing() const { return _options.recipe.has_value(); }

  Options _options;
  Assets _assets;
  loom::Switchboard _bus;
  std::unique_ptr<loom::Kernel> _kernel;
  loom::host::Reactor _wait;
  Conductor* _conductor = nullptr;
  Screen* _screen = nullptr;
  Sounder* _sounder = nullptr;
  Shelf* _shelf = nullptr;
  loom::WeaveId _conductor_id, _game, _bench;
  std::vector<Loaded> _loaded;
  std::optional<Workshop> _workshop;
  std::filesystem::path _running_folder;
  int _copies = 0;

  double _dt = 1.0 / 60;
  std::int64_t _step = 0, _bench_step = 0;
  bool _paused = false, _bench_open = false, _boxes = false, _fresh = false;
  bool _woken = false; ///< and no update taken since
  std::deque<Moment> _moments;
  std::size_t _moments_size = 0;
  std::int64_t _seed = 0;
  ClockTeller _clock;

  double _update_ms = 0, _draw_ms = 0;
  std::string _status;
  bool _status_bad = false, _had_banner = false;
  double _status_until = 0;
  std::vector<msg::Note> _notes; ///< for the workbench
  std::deque<msg::Note> _said;
  std::set<std::string> _complained; ///< what went wrong, since the code and the assets are as they are
  double _played = 0; ///< seconds since it began, also those in which the game rested
  std::size_t _scripted = 0;
  bool _script_in_bench = false;
  bool _picture_wanted = false; ///< F12
  Kept _recording{Kept::Map{}};
  std::vector<msg::Step> _replay;
  std::size_t _replayed = 0;
};

} // namespace zen
