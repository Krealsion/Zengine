# Making a game

## Summary

This guide takes you from a copy of the starter to a game with several screens, drawing, sound and
a window of its own. It is for a person who can write C++ and has not used Zengine before. Every
C++ example is compiled and played by the test suite.

It covers what a state is and how states follow one another, the window, drawing, time, luck and
sound, speaking with other pieces of code, and handing the finished game to somebody. The other
guides each take one part further: [screens](screens.md), [input](input.md),
[keeping state](keeping-state.md), [changing a running game](changing-a-running-game.md) and
[testing a game](testing-a-game.md).

### Glossary

- **State**: one screenful of a game, as a class: a menu, the game itself, a pause screen.
- **Stack**: the states a game has now, one over another. The top one is played.
- **Component**: something on the screen that Zengine lays out and draws, such as a button.
- **Weave**: a separate piece of code that speaks in messages. A whole game is one weave.

## Begin from the starter

The [starter](../starter) is a small whole game in three files. The
[front page](../README.md#start-your-own) says how to copy it and build it.

- `CMakeLists.txt` says where Zengine is, and `zen_add_game(my-game game.cpp)` names the game and
  its source files.
- `game.cpp` is the game: one state, and `ZEN_GAME(MyGame)` as its last line, which says that the
  game begins with that state.
- `test.cpp` plays the game without a window.

Change `game.cpp` a little at a time while the game runs. The rest of this guide is what you can put
in it.

## Make each screen a state

A state is a class derived from `GameState`. This one counts levels. `input.pressed` is true once,
as a key goes down.

```cpp
class Play : public GameState {
public:
  int level = 1;
  ZEN_KEEP(level);

  Play() { root.add<Text>("Level {}", &level); }  // make the screen
  void start() override {}                        // the player just got here
  void update(double dt) override {               // dt is in seconds
    if (input.pressed(Key::Escape)) push<PauseScreen>();
    if (input.pressed(Key::N)) replace<Play>().level = level + 1;
  }
  void draw(Graphics& g) override { g.clear(colors::black); }
  void leave() override { save_game(); }          // it is taken away, or the game is over
};
```

The constructor and `start` have different work. The constructor makes the screen, and it runs
again whenever the state is made again: when you change the code, load a save or step back in time.
`start` runs once, when the player gets there. So components go in the constructor, and dealing the
cards goes in `start`.

`ZEN_KEEP(level)` names what has to outlast all of that. [Keeping state](keeping-state.md) is about
that line.

### Move between states

| Call | What it does |
|---|---|
| `push<T>()` | puts a state over this one |
| `pop()` | takes this one away, and any over it |
| `replace<T>()` | puts one in place of this one |
| `go_to<T>()` | puts one in place of them all |
| `below<T>()` | gives the nearest state of that type below this one, or null |
| `exit()` | ends the game |

Each takes effect when the update it is called in is over, so the lines after it still run. `push`,
`replace` and `go_to` hand back the new state, and you can set its members before it starts:
`replace<Play>().level = level + 1`.

### Say how a state stands over another

Three members of a state decide what happens to the one below it, and how busy the game is.

- `see_through = true` draws the state below behind this one.
- `runs_below = true` goes on updating the state below, which sees none of the player's input.
- `rests = true` says that nothing here moves by itself, so the game stops updating and drawing
  until the player does something, but for one update a minute, which a clock on the screen needs.

A pause screen is see-through and rests.

```cpp
class PauseScreen : public GameState {
public:
  PauseScreen() {
    see_through = rests = true;
    root.background(colors::black.faded(0.5));
    auto& box = root.add<Layout>().panel().spacing(12).pin(Spot::Middle).menu();
    box.add<Text>("Paused").text_size(34);
    box.add<Button>("Go on").primary().key(Key::Escape).on_click([this] { pop(); });
    box.add<Button>("Give up").on_click([this] { exit(); });
  }
};
```

[Pong](../games/pong.cpp) has four states that work together this way: a menu, the game, a pause
screen and an ending.

## Ask for a window

The state named in `ZEN_GAME` says what window the game would like, in a static function.

```cpp
static Window window() { return {.title = "My game", .width = 960, .height = 540}; }
```

The game then always sees 960 by 540 pixels, and is drawn larger or smaller to fit the real window,
so you can place things by those numbers. The window begins as much larger as the person's screen is
set to show everything, and no larger than the screen. A game that should show more in a larger
window sets `.scaled = false`: `width()` and `height()` are then the real window's, and change with
it.

### Keep the window on top, or call it with a hotkey

A small tool or an overlay can also say how its window stands among the others on the desktop. Set
the members of `window_ways` as the game runs.

```cpp
window_ways.on_top = true;          // above every other window
window_ways.frameless = true;       // dragged by its top edge, sized by its lower right corner
window_ways.place = "top-right";    // or top-left, bottom-right, bottom-left, middle
window_ways.hotkey = "Ctrl+Alt+M";  // pressed anywhere: shows the window, or puts it away
window_ways.hide = true;            // put away now, once; the hotkey brings it back
```

The hotkey works on Windows. When another program already has it, the game says so on the standard
error and goes on without it.

## Draw the game

`draw` is handed a `Graphics`, which fills and outlines rectangles, circles, ovals and shapes, and
draws lines, text and images. x grows to the right and y grows down. Later things cover earlier
ones, and the state's components are drawn over them all.

An image is named by its file in the `assets` folder beside the game's `CMakeLists.txt`:
`g.draw_image("ship.png", box)`. Save the picture again while the game runs, and it changes on the
screen.

To move, turn, scale, fade or clip what comes next, hold what those calls return in a variable.
Everything goes back as it was at the end of the block.

```cpp
void draw_ship(Graphics& g, Vector2 at, double angle) {
  const auto moved = g.moved(at);
  const auto turned = g.turned(angle);
  g.fill_shape({{18, 0}, {-12, -11}, {-6, 0}, {-12, 11}}, colors::white);
  const auto light = g.glowing(); // adds to what is under it, as light does
  g.fill_circle({-10, 0}, 16, colors::orange.faded(0.7), colors::orange.faded(0));
}
```

For a world larger than the window, `const auto view = g.camera(center, zoom);` puts the point
`center` of that world in the middle of the window. [Drawing](reference/drawing.md) lists every
call.

## Use time, luck and sound

`update` is told how many seconds have gone by, so multiply every speed by `dt`. A `Timer` counts
those seconds for you, `random` gives luck, and `play` plays a sound.

```cpp
class Duck : public GameState {
public:
  Vector2 at{100, 100};
  Timer quack{2.0};
  int quacks = 0;
  ZEN_KEEP(at, quack, quacks);

  void update(double dt) override {
    at += input.direction() * 200 * dt;  // the arrows or WASD
    if (quack.every(dt)) {               // once in two seconds
      ++quacks;
      at += random.direction() * 20;
      play(Tone{.from = 300, .to = 180, .seconds = 0.15});
    }
  }
};
```

Take luck from `random` and time from `dt`, never from the computer's own clock. The game then goes
the same way again when you step back in time or replay a run, and a test of it ends the same every
time.

A `Tone` is a sound made from a few numbers, so a game can be heard before it has any files.
`play("quack.wav")` plays a file from the assets. A sound with a `channel` takes the place of what
plays there, which is how music changes:
`play("cave.wav", {.volume = 0.5, .loops = true, .channel = "music"})`.

## Speak with other weaves

A game can speak with a weave in a library of its own: an opponent, a narrator, a link to something
outside. The two share a small header of shapes and nothing else, and each can be changed while the
other runs. [examples/riddles.cpp](../examples/riddles.cpp) and
[examples/riddler.cpp](../examples/riddler.cpp) are such a pair, whole.

Each shape has a name, a version and its fields.

```cpp
struct Riddle {
  std::int64_t how_hard = 1;
  ZEN_SHAPE(Riddle, 1, ZEN_FIELDS(how_hard));
};
struct Answer {
  std::string words;
  ZEN_SHAPE(Answer, 1, ZEN_FIELDS(words));
};
```

The game has three things to say.

- `tell("riddler", Riddle{3})` sends a message to whoever holds the role `riddler`.
- `hear<Answer>([this](const Answer& a) { ... })`, in the constructor, says what to do when one
  arrives.
- `ZEN_GAME(Game, Hears<Answer>, Says<Riddle>)` names both, so that they are let through. What is
  told and not named there is not sent, and the console says so.

CMake is told about the other weave, and gives it its role.

```cmake
zen_add_weave(riddler riddler.cpp)
zen_add_game(game game.cpp WEAVES riddler=riddler)
```

Loom's own guide,
[writing a weave](https://github.com/Krealsion/Loom/blob/main/docs/guides/writing-a-weave.md), is
about the other side.

## Hand the game to somebody

`zen_add_game(my-game ...)` also makes a target called `my-game-ship`: the game as other people get
it, with its code inside the program, its assets and the licences beside it, and none of the tools
for changing it.

```powershell
cmake --build build --config Release --target my-game-ship
```

The whole of it is then in `build/ship/my-game`, ready to be put in a zip file. Keep its `licences`
folder with it, and read [what else the licence asks](../README.md#when-you-hand-a-game-to-somebody)
before you hand it to anyone.

## Closing summary

You can now make a game of several states and finish it. You should be able to do the following:

- Say what goes in a state's constructor and what goes in `start`.
- Put a pause screen over a game, and take it away again.
- Draw something that moves and turns, and leave the drawing as you found it.
- Make something happen every two seconds, the same way each time the game is replayed.
- Have the game speak with a weave in another library.

If one of these feels out of reach, its section above is the place to read again. For a screen with
more on it than a few buttons, go on to [screens](screens.md).
