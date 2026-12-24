#pragma once

// What a game and the things around it say to each other. The game is one Loom weave, at the role
// "zengine.game"; the window, the sound, the saves and the one that keeps time are others. None
// holds a pointer to another: each of these crosses the bus, can be recorded there, and can be
// sent by anything else that is granted the right, such as a test.
//
// A game does not need this file. GameState says all of it in its own words.

#include <zen/weave/weave.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/// A shape whose name on the bus is not its name in the code. Who was built with one form of it
/// hears nothing of another by the same name and version, so a changed shape is a new version
/// (tests/test_messages.cpp).
#define ZENGINE_SHAPE(Name, spoken, version, ...)                                                  \
  using ZenSelf = Name;                                                                            \
  static constexpr const char* zen_name = spoken;                                                  \
  static constexpr std::uint32_t zen_version = version;                                            \
  template <int ZenLazy = 0>                                                                       \
  static auto zen_fields() {                                                                       \
    return std::make_tuple(__VA_ARGS__);                                                           \
  }                                                                                                \
  static_assert(true, "") /* swallow the trailing semicolon */

namespace zen::role {
inline constexpr const char* game = "zengine.game";
inline constexpr const char* conductor = "zengine.conductor"; ///< keeps time
inline constexpr const char* screen = "zengine.screen";
inline constexpr const char* sound = "zengine.sound";
inline constexpr const char* shelf = "zengine.shelf"; ///< keeps saves
inline constexpr const char* workbench = "zengine.workbench";
} // namespace zen::role

namespace zen::msg {

/// A save. It has a name: one without is refused.
struct Save {
  std::string slot;
  loom::Bytes kept;
  ZENGINE_SHAPE(Save, "zengine.Save", 1, ZEN_FIELDS(slot, kept));
};

/// To the shelf: what is remembered between runs. It is no save, and no save's name reaches it.
struct Remember {
  loom::Bytes kept;
  ZENGINE_SHAPE(Remember, "zengine.Remember", 1, ZEN_FIELDS(kept));
};

/// To the game: what it needs to know of the outside. The first one starts it; another, sent when
/// its code has been replaced, only tells it again. Version 1 did not say what is remembered.
struct Begin {
  std::string assets; ///< the folder its files are in
  std::int64_t seed = 0;
  std::vector<Save> saves;
  loom::Bytes remembered; ///< as the last Remember said it, or empty
  bool being_made = true; ///< false for a game as it is handed to people
  ZENGINE_SHAPE(Begin, "zengine.Begin", 2, ZEN_FIELDS(assets, seed, saves, remembered, being_made));
};

struct InputEvent {
  std::int64_t kind = 0; ///< a zen::Event::Kind
  std::int64_t which = 0;
  double x = 0, y = 0;
  std::string text;
  ZENGINE_SHAPE(InputEvent, "zengine.InputEvent", 1, ZEN_FIELDS(kind, which, x, y, text));
};

/// To the game: move on by `times` updates of `dt` each, and draw. The events came since the last
/// one, and among them, when it is another than the game was last told, what the clock on the wall
/// says (zen::Event::Kind::Clock). The same steps given to the same game always end in the same place.
/// One of no updates that comes before the Begin only tells the clock, for the first state's start().
struct Step {
  std::int64_t number = 0;
  double dt = 0;
  std::int64_t times = 1;
  double width = 0, height = 0; ///< of the window's inside, as the game is to see it
  std::vector<InputEvent> events;
  ZENGINE_SHAPE(Step, "zengine.Step", 1, ZEN_FIELDS(number, dt, times, width, height, events));
};

/// To the screen: what the window should look like now.
struct Picture {
  std::int64_t step = 0;
  loom::Bytes ink; ///< what zen::read_ink reads
  std::int64_t cursor = 0;
  bool wants_words = false; ///< somebody is there to take the words the player types
  bool rests = false;       ///< nothing will change until the player does something or the minute is another
  ZENGINE_SHAPE(Picture, "zengine.Picture", 1, ZEN_FIELDS(step, ink, cursor, wants_words, rests));
};

/// To the screen: the window the game would like.
struct WindowWish {
  std::string title;
  std::int64_t width = 0, height = 0;
  bool scaled = true, resizable = true, pixelated = false;
  ZENGINE_SHAPE(WindowWish, "zengine.WindowWish", 1,
                ZEN_FIELDS(title, width, height, scaled, resizable, pixelated));
};

/// To the screen: how a game's window stands among the others. A game says it through
/// `GameState::window_ways`, and the stage sends it only once something in it is asked for, so a
/// screen that does not accept this shape still shows every game that asks for nothing.
struct WindowWays {
  bool on_top = false;    ///< above every other window, the game's own or not
  /// No frame or title: dragged by its top edge, sized by its lower right corner.
  bool frameless = false;
  /// "", top-right, top-left, bottom-right, bottom-left or middle: put there as this changes.
  std::string place;
  /// Like "Ctrl+Alt+M": pressed anywhere on the machine, it shows the window, or puts it away when
  /// it is in front. Ctrl, Alt, Shift or Win, with a letter, a digit, F1 to F24 or Space. It works
  /// on Windows only, and one that another program holds is said on the standard error.
  std::string hotkey;
  bool hide = false;      ///< put the window away now; its hotkey brings it back
  bool operator==(const WindowWays&) const = default;
  ZENGINE_SHAPE(WindowWays, "zengine.WindowWays", 1, ZEN_FIELDS(on_top, frameless, place, hotkey, hide));
};

/// To the screen: put these words on the clipboard.
struct Copy {
  std::string words;
  ZENGINE_SHAPE(Copy, "zengine.Copy", 1, ZEN_FIELDS(words));
};

/// To the sound: play a file, or a tone made from numbers when there is no file.
struct PlaySound {
  std::string file;
  double volume = 1, pitch = 1, side = 0;
  std::int64_t wave = 0;
  double from = 0, to = 0, seconds = 0;
  bool loops = false;
  std::string channel; ///< with a name, it takes the place of what plays there
  ZENGINE_SHAPE(PlaySound, "zengine.PlaySound", 1,
                ZEN_FIELDS(file, volume, pitch, side, wave, from, to, seconds, loops, channel));
};

/// To the sound: stop what plays on this channel, or everything when it has no name.
struct StopSound {
  std::string channel;
  ZENGINE_SHAPE(StopSound, "zengine.StopSound", 1, ZEN_FIELDS(channel));
};

/// To the shelf: forget a save.
struct DropSave {
  std::string slot;
  ZENGINE_SHAPE(DropSave, "zengine.DropSave", 1, ZEN_FIELDS(slot));
};

/// Said by the game, for whoever is watching it being made.
struct Note {
  std::string words;
  bool trouble = false;
  ZENGINE_SHAPE(Note, "zengine.Note", 1, ZEN_FIELDS(words, trouble));
};

/// To the conductor: an event of this process that a thread of the game's sets when the game is to
/// take an update though the player does nothing (GameState::waker). Said once, when the first
/// waker is made. The conductor resets it.
struct WakeOn {
  std::int64_t event = 0; ///< a Windows HANDLE
  ZENGINE_SHAPE(WakeOn, "zengine.WakeOn", 1, ZEN_FIELDS(event));
};

/// To the conductor: the game is over.
struct Quit {
  ZENGINE_SHAPE(Quit, "zengine.Quit", 1);
};

/// To the game: the program is about to end.
struct Closing {
  ZENGINE_SHAPE(Closing, "zengine.Closing", 1);
};

/// To the game: be as you were when this was kept.
struct Recall {
  loom::Bytes kept;
  ZENGINE_SHAPE(Recall, "zengine.Recall", 1, ZEN_FIELDS(kept));
};

/// To the game: change one kept value, such as "states/0/kept/ball/x".
struct Change {
  std::string path;
  loom::Bytes kept;
  ZENGINE_SHAPE(Change, "zengine.Change", 1, ZEN_FIELDS(path, kept));
};

/// To the game: draw the edges of every component over it, or stop.
struct ShowBoxes {
  bool on = false;
  ZENGINE_SHAPE(ShowBoxes, "zengine.ShowBoxes", 1, ZEN_FIELDS(on));
};

/// To the workbench: how the game is, each time the window is drawn.
struct Watched {
  std::int64_t now = 0, first = 0, last = 0; ///< the step shown, and those that can be gone back to
  double dt = 1.0 / 60; ///< how long one is
  bool paused = false, boxes = false;
  double update_ms = 0, draw_ms = 0;
  std::int64_t triangles = 0, held_bytes = 0;
  std::string status; ///< of the build
  bool trouble = false;
  std::vector<Note> notes; ///< new since the last one
  loom::Bytes kept;
  ZENGINE_SHAPE(Watched, "zengine.Watched", 1,
                ZEN_FIELDS(now, first, last, dt, paused, boxes, update_ms, draw_ms, triangles, held_bytes,
                           status, trouble, notes, kept));
};

/// To the conductor: "pause", "play", "step", "back", "goto" with a step's number, "again" to
/// start the game over, or "boxes".
struct Drive {
  std::string what;
  std::int64_t to = 0;
  ZENGINE_SHAPE(Drive, "zengine.Drive", 1, ZEN_FIELDS(what, to));
};

/// One of a game's files, by its name in the assets folder.
struct File {
  std::string name;
  loom::Bytes bytes; ///< all of it; of a picture its beginning, which says how big it is
  ZENGINE_SHAPE(File, "zengine.File", 1, ZEN_FIELDS(name, bytes));
};

/// To a game that can read no file, as one in Loom's box: those it brings with it, said before its Begin, and again
/// when they change or it was made anew. From then on it reads these and asks for no other.
struct Files {
  std::vector<File> files;
  ZENGINE_SHAPE(Files, "zengine.Files", 1, ZEN_FIELDS(files));
};

/// To whoever holds files open: the game's assets changed on disk.
struct AssetsChanged {
  ZENGINE_SHAPE(AssetsChanged, "zengine.AssetsChanged", 1);
};

/// All a game is, as it crosses into new code. It has one field, whatever the game keeps, so the
/// shape stays the same and code that keeps more, less or other things can still take it.
struct Held {
  loom::Bytes kept;
  ZENGINE_SHAPE(Held, "zengine.Held", 1, ZEN_FIELDS(kept));
};

} // namespace zen::msg

namespace zen {
/// What the stage at `id` keeps, as it stands between two messages.
inline msg::Held held_by(loom::Switchboard& bus, loom::WeaveId id) {
  const auto held = loom::admit(loom::parse(bus.snapshot_bytes(id)), loom::schema_of<msg::Held>());
  return held.ok() ? loom::from_value<msg::Held>(held.value()) : msg::Held{};
}
inline loom::Bytes as_bytes(std::string_view s) {
  const auto* const from = reinterpret_cast<const std::uint8_t*>(s.data());
  return loom::Bytes(from, from + s.size()); // as bytes, which are copied all at once
}
inline std::string_view as_text(const loom::Bytes& b) {
  return {reinterpret_cast<const char*>(b.data()), b.size()};
}
} // namespace zen
