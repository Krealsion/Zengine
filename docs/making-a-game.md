# Making a game

Each part here is short, and each header in [include/zengine](../include/zengine) begins by saying
what it is for. Every example on this page is compiled by a test.

## States

A game is a stack of states: a menu, the game, a pause screen. Each is a class.

```cpp
class Play : public GameState {
public:
  int level = 1;
  ZEN_KEEP(level);

  Play() {}                          // make the screen: components and theme
  void start() override {}           // the player just got here
  void update(double dt) override {  // dt is in seconds
    if (input.pressed(Key::Escape)) push<PauseScreen>();
    if (input.pressed(Key::N)) replace<Play>().level = level + 1;
  }
  void draw(Graphics& g) override { g.clear(colors::black); }
  void leave() override { save_game(); } // it is being taken away, or the window was closed
};
```

The constructor runs again when the code changes and when a save is loaded; `start` does not. So the
screen goes in the constructor, and dealing the cards goes in `start`.

| | |
|---|---|
| `push<T>()` | put a state over this one |
| `pop()` | take this one away |
| `replace<T>()`, `go_to<T>()` | one in place of this one, or of all of them |
| `below<T>()` | the nearest state of that type below, or null |
| `exit()` | end the game |

`push`, `replace` and `go_to` hand the new state back, to be told things. Three members say how a
state stands over others: `see_through` draws the one below behind it, `runs_below` goes on updating
it, and `rests` says that nothing here moves by itself, so the game does no work until the player
does something.

```cpp
class PauseScreen : public GameState {
public:
  PauseScreen() {
    see_through = rests = true;
    root.background(colors::black.faded(0.5));
    auto& box = root.add<Layout>().panel().spacing(12).align(Align::Center).pin(Spot::Middle).menu();
    box.add<Text>("Paused").text_size(34);
    box.add<Button>("Go on").primary().key(Key::Escape).on_click([this] { pop(); });
    box.add<Button>("Give up").on_click([this] { exit(); });
  }
};
```

A static `window()` in the first state says what window the game would like:

```cpp
static Window window() { return {.title = "My game", .width = 960, .height = 540}; }
```

The game always sees that many pixels, and is drawn larger or smaller to fit the real window. With
`.scaled = false`, `width()` and `height()` are the real window's instead.

A state may also say how its window stands among the others, as it runs, through `window_ways`:

```cpp
window_ways.on_top = true;            // above every other window
window_ways.frameless = true;         // no frame: dragged by its top edge, sized by its lower right corner
window_ways.place = "top-right";      // or top-left, bottom-right, bottom-left, middle
window_ways.hotkey = "Ctrl+Alt+M";    // pressed anywhere on the machine: shown and brought forward, or put away
window_ways.hide = true;              // put away now (done once, then set back); the hotkey brings it back
```

Nothing is said to the screen until one of them is asked, so a game that asks none has an ordinary
window, and a screen from before `window_ways` gives one that asks an ordinary window too. The
hotkey is Windows' for now (`RegisterHotKey`): Ctrl, Alt, Shift or Win with a letter, a digit,
F1 to F24 or Space; one another program holds is said on the standard error, and does nothing.

## The screen

Components go into `root`, or into a `Layout` inside it, and every setting hands the component back.

```cpp
class Shop : public GameState {
public:
  int gold = 50, swords = 0;
  double volume = 0.8;
  bool hard = false;
  std::string name = "Ada";
  std::vector<std::string> found{"a key"};
  ZEN_KEEP(gold, swords, volume, hard, name, found);

  Shop() {
    auto& side = root.add<Layout>().panel().spacing(10).width(300).height(fill());
    side.add<Text>("{} has {} gold", &name, &gold);
    side.add<Button>("Sword, 20").width(fill())
        .enabled_when([this] { return gold >= 20; })
        .on_click([this] { gold -= 20, ++swords; });
    side.add<Text>("{} swords", &swords).shown_when([this] { return swords > 0; });
    side.add<TextBox>(&name).at_most(12);
    side.add<Slider>(&volume, 0, 1);
    side.add<CheckBox>("Hard", &hard);
    side.add<Repeat>([this] { return int(found.size()); }, [this](Layout& row, int i) {
      row.add<Text>([this, i] { return found[i]; });
    });
  }
};
```

**Nothing has to be told that a number changed.** Wherever a component takes words, a number, a
colour or a yes or no, it also takes a pointer to one or a function that works it out, and reads it
again every frame.

- **How big**: `width` and `height` take pixels, `percent(50)`, `fill()` for what is left, or `fit()`
  for as big as what is in it, which is the default.
- **Where**: a `Layout` goes down until told `horizontal()`, `grid(3)` or `stacked()`. `spacing`,
  `align`, `gather` and `spread` arrange what is in it. `wrap()` is a row that wraps, as words
  do: what does not fit goes on a new line, a `fill` takes what its line has left, and
  `line_spacing` is the room between lines; `wrap_down()` is a column that wraps into columns. `pin(Spot::TopRight, {-20, 20})` and `at({x, y})`
  take a component out of the row.
- **At each size**: `within(range, look)` gives a component another look while the space its
  parent gives it is in `range`: `panel.within({.to_width = 600}, {.arrangement =
  Arrangement::Column}).within({.from_width = 1200}, {.max_width = 1100, .align_self =
  Align::Center})`. A `RangeLook` may set the sizes and their limits, margin and padding, where it is
  (`pin`, `offset`, `in_flow`, `align_self`), and a layout's arrangement, columns, spacing, `align`
  and `gather`. Ranges are checked again whenever that space changes, so a game laid out by the
  window's real size (`Window` with `.scaled = false`) changes its arrangement as the window does,
  rather than being drawn larger.
- **Looks**: `background`, `border`, `rounded`, `shadow`, `faded`, and the state's `theme`.
  `pattern(Pattern{"dots", color, 12, 2})` lays lines, dots or checks over the background, and
  `shader("r = x; g = 0.5 + 0.5 * sin(t); b = y")` fills it with formulas worked out for each
  pixel (`zengine/shade.hpp`). A `Text` with `selectable(true)` has words that can be chosen with
  the mouse and copied; without it, they take no click from what is under them.
- **There are**: `Text`, `Button`, `CheckBox`, `Slider`, `Bar`, `TextBox`, `DropDown`, `Image`, `Canvas`,
  `Space`, `Divider`, `Layout`, `ScrollView`, `Repeat` and `VirtualList`, a long list that builds
  only the rows that can be seen, every row as tall as it says, inside a `ScrollView`.
- **Groups that fold away**: `Fold(title, &open)`, a heading with a triangle that shows or hides
  what is added to its `inside()`, as a 3D editor's side panels do; `open` is yours, so keep it.
- **Over the rest**: `tooltip(words)` shows words when the mouse rests on a component;
  `hover_card([](Layout& card) { ... })` shows a card built of components there instead (a
  title, numbers, colours). `context_menu([](Vector2 at) { return std::vector<MenuItem>{...}; })`
  opens a menu on the right button, its items worked out for where it was pressed
  (`{"Sell", sell}`, `enabled = false`, `line_before = true`); it stays in the window, and closes
  on a choice, a press outside it or Escape; the arrow keys and Enter work in it.

Tab and the arrow keys work without being asked for. **Boxes** in the workbench outlines every
component, and says what the mouse is on and how big it is.

For one of your own, derive from `Component` and draw inside `box()`:

```cpp
class Gauge : public Component {
public:
  explicit Gauge(const double* value) : _value(value) { size(80, 80); }

protected:
  void draw(Graphics& g) override {
    g.draw_circle(box().center(), 38, theme().line, 6);
    const double angle = pi * (0.75 + 1.5 * *_value);
    g.draw_line(box().center(), box().center() + Vector2::from_angle(angle) * 28, theme().accent, 4);
  }

private:
  const double* _value;
};
```

## Drawing

`Graphics` fills and outlines rectangles, circles, ovals and shapes, and draws lines, paths, text
and images. Edges are smooth at any size and angle. A name from the `assets` folder is all an image
needs; save the picture again while the game runs, and it changes.

To move, turn, scale, fade or clip what comes next, hold what those calls return. Things go back as
they were at the end of the block.

```cpp
void draw_ship(Graphics& g, Vector2 at, double angle) {
  const auto moved = g.moved(at);
  const auto turned = g.turned(angle);
  g.fill_shape({{18, 0}, {-12, -11}, {-6, 0}, {-12, 11}}, colors::white);
  const auto light = g.glowing(); // adds to what is under it, as light does
  g.fill_circle({-10, 0}, 16, colors::orange.faded(0.7), colors::orange.faded(0));
}
```

`g.camera(center, zoom)` looks at a part of a larger world, and `g.layer(1)` draws above everything on a
lower layer.

## The player, time and luck

```cpp
class Duck : public GameState {
public:
  Vector2 at{100, 100};
  Timer quack{2.0};
  int quacks = 0;
  ZEN_KEEP(at, quack, quacks);

  void update(double dt) override {
    at += input.direction() * 200 * dt;         // the arrows or WASD
    if (input.clicked()) at = input.mouse();
    if (input.held(Key::Space)) at.y -= 300 * dt;
    if (quack.every(dt)) {
      ++quacks;
      play(Tone{.from = 300, .to = 180, .seconds = 0.15}); // or play("quack.wav")
      at += random.direction() * 20;
    }
  }
};
```

Take luck from `random` and time from `dt`, not from the computer. Then the game goes the same way
again when it is rewound or replayed.

`input` also knows `released`, `held_for`, `repeated`, `tapped`, `double_tapped`, the wheel and the words
typed. A click on a button is not also a click on the game behind it.

## Keeping things

`save_game()` and `load_game()` take a name for the slot, or use one called `save`. `has_save`,
`delete_save` and `saves` do what they say.

`ZEN_REMEMBER(best)` is for what outlives every game, such as a best score or the volume. It is
there again the next time the program starts, with nothing to call.

```cpp
class Run : public GameState {
public:
  int score = 0, best = 0;
  ZEN_KEEP(score);
  ZEN_REMEMBER(best);
  void update(double) override { best = std::max(best, score); }
};
```

A struct of your own needs a `ZEN_KEEP` too. Pointers cannot be kept: keep an index or a name.

## Other weaves

A game can speak with any Loom weave. Give both sides the same small header of shapes:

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

The game says `tell("riddler", Riddle{3})`, listens with `hear<Answer>(...)` in its constructor, and ends
with `ZEN_GAME(Game, Hears<Answer>, Says<Riddle>)`. CMake is told about the other weave with

```cmake
zen_add_weave(riddler riddler.cpp)
zen_add_game(game game.cpp WEAVES riddler=riddler)
```

and it is rebuilt and replaced while the game runs, as the game is.

## Running it

`my-game --help` lists what the program can be told. The most useful:

| | |
|---|---|
| `--workbench` | begin with the workbench open |
| `--picture out.png --after 3` | play three seconds without a window, and write what is on the screen |
| `--do 1.5:press:Space` | something the player does then; also `hold`, `release`, `type`, `click`, `move`, `wheel` |
| `--record run`, `--replay run` | write down what the player does, and do it again |
| `--saves folder` | keep saves there and not in the usual place |
