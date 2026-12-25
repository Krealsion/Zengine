# Making a screen

## Summary

This guide leaves you able to make a menu, a settings screen or a panel over a game out of
components, arrange it for windows of different sizes, and give it a look of its own. It assumes you
know what a state is, from [making a game](making-a-game.md). Every C++ example is compiled and
played by the test suite.

A whole screen to read beside it is [examples/settings.cpp](../examples/settings.cpp). From the top
of the repository, `.\play settings` runs it.

![A settings screen: a text box, a slider, a list and two boxes to tick on the left, a summary on
the right](pictures/settings.png)

### Glossary

- **Component**: something on the screen that Zengine lays out, draws and gives the mouse to.
- **Layout**: a component that puts other components in order. Every state has one, `root`, which
  fills the window.
- **Live value**: a value a component reads again every frame, given as a pointer or a function.

## Put components in a layout

You add components to `root`, or to a `Layout` inside it, in the state's constructor. `add` hands
the new component back, and so does every setting, so a component is described in one sentence.

```cpp
class Shop : public GameState {
public:
  int gold = 50, swords = 0;
  std::string name = "Ada";
  std::vector<std::string> found{"a key"};
  ZEN_KEEP(gold, swords, name, found);

  Shop() {
    auto& side = root.add<Layout>().panel().spacing(10).width(300).height(fill());
    side.add<Text>("{} has {} gold", &name, &gold);
    side.add<Button>("Sword, 20").width(fill())
        .enabled_when([this] { return gold >= 20; })
        .on_click([this] { gold -= 20, ++swords; });
    side.add<Text>("{} swords", &swords).shown_when([this] { return swords > 0; });
    side.add<TextBox>(&name).name("name").at_most(12);
    side.add<Repeat>([this] { return int(found.size()); }, [this](Layout& row, int i) {
      row.add<Text>([this, i] { return found[std::size_t(i)]; });
    });
  }
};
```

### Give a component a value it can read again

Nothing here has to be told that `gold` changed. Wherever a component takes words, a number, a
colour or a yes or no, it also takes a pointer to one, or a function that works one out, and reads
it again every frame. That is a live value.

Point at members of the state. An element of a vector moves when the vector grows, so look it up in
a function by its place each time, as the row above does with `found`. A `CheckBox` and a `TextBox`
take a pointer alone: for one in a row, `reserve` the most the vector will hold before anything
[points into it](keeping-state.md#point-at-what-is-kept).

### Know what there is to add

| Component | What it is |
|---|---|
| `Text`, `Image`, `Bar`, `Divider`, `Space` | words, a picture, how full something is, a thin line, empty room |
| `Button`, `CheckBox`, `Slider`, `DropDown`, `TextBox` | what a player clicks, drags, picks or types; the last four change the member you give them |
| `Layout`, `ScrollView`, `Fold` | what holds others: in order, scrolled, or folded away under a heading |
| `Repeat`, `VirtualList` | a row for each thing in a list; the second builds only the rows in view |
| `Canvas` | a box you draw in yourself |

[Components](reference/components.md) lists each with all its settings.

## Choose how big and where

A layout puts each component below the one before. `horizontal()` puts each to the right instead,
`grid(3)` makes three even columns, `stacked()` lays them over one another, and `wrap()` goes to a
new line when a row is full, as words do. `spacing` is the room between them, and `align` says where
each sits across the way they go.

`width` and `height` take one of four sizes.

| Size | What it means |
|---|---|
| `120` | that many pixels |
| `percent(50)` | half of the parent's room |
| `fill()` | the room that is left, shared with the others that fill; `fill(2)` takes two shares |
| `fit()` | as big as what is in it, which is what a component is until told otherwise |

`fill` takes the room its parent has, so give the parent a size too. A `fill()` button in a layout
that fits its buttons is as wide as the widest of them.

To take a component out of the order and hold it to a place, `pin(Spot::TopRight, {-20, 20})` holds
it to a corner, an edge or the middle of its parent, and `at({x, y})` puts it exactly there.

## Arrange it by the room there is

A component can look different while the room its parent has for it is in some range. This panel is
a column in a narrow place and a row in a wide one.

```cpp
class Tools : public GameState {
public:
  Tools() {
    auto& panel = root.add<Layout>().panel().spacing(12).width(fill());
    panel.within({.from_width = 600}, {.max_width = 900, .arrangement = Arrangement::Row});
    panel.add<Button>("Cut");
    panel.add<Button>("Copy");
    panel.add<Button>("Paste");
  }
  static Window window() {
    return {.title = "Tools", .width = 800, .height = 300, .scaled = false};
  }
};
```

What a range gives replaces what the component had, and goes back when the range no longer holds.
The window has to give the game its real size for this to change as a person drags it, so the window
asks for `.scaled = false`.

## Give it a look

Every state has a `theme`: the colours, the size of the words, the font and how round the corners
are. Set it once and every component follows. `Theme::dark()` and `Theme::light()` are the two that
come with Zengine, and `with_accent` builds either around a colour of yours.

One part of a screen can have a theme of its own. `retheme` changes the theme for a component and
everything inside it.

```cpp
class Menu : public GameState {
public:
  Menu() {
    theme = Theme::light().with_accent(colors::teal);
    auto& box = root.add<Layout>().panel().spacing(12).pin(Spot::Middle).menu();
    box.add<Text>("A quiet place").text_size(40);
    box.add<Button>("Play").primary().width(fill());
    box.add<Button>("Leave").width(fill()).on_click([this] { exit(); })
        .retheme([](Theme& t) { t.raised = colors::red.lighter(0.6); });
  }
};
```

A state that another state puts in place begins with that one's theme, so the game's first state
chooses for all of them. A later one that wants another sets it in its constructor, as above. Each
looks as it did when a save is loaded, or when the code changes while the game runs.

Settings such as `background`, `border`, `rounded`, `shadow` and `faded` dress a single component.
`pattern(Pattern{"dots", color, 12, 2})` lays lines, dots or checks over its background, and
`shader("r = x; g = 0.5 + 0.5 * sin(t); b = y")` fills it with formulas worked out for each pixel
([patterns and shaders](reference/drawing.md#patterns-and-shaders)).

## Let the keyboard work it

Tab goes from one component to the next, the arrow keys then move among them, and Enter or Space
clicks. You write nothing for it. Three settings add to it.

- `menu()` on a layout gives its first button the keyboard from the start, so the arrows work at
  once.
- `key(Key::Escape)` on a button makes that key do what a click does.
- `name("words")` on a text box lets whoever types in it go on there when your new code has another
  box above it. Without a name the keyboard goes by the box's number, and the words into another.

A component uses up what it is given: a click on a button is not also a click on the game behind it
([input](input.md#let-the-screen-have-its-share)).

## Say more when the mouse asks

- `tooltip("Costs 20 gold")` shows words when the mouse rests on a component, whichever it is. A
  picture or a line of text with a tooltip still lets a click through to what is behind it.
- `hover_card([](Layout& card) { ... })` shows a small panel there instead, built of components.
- `context_menu([](Vector2 at) { return std::vector<MenuItem>{{"Sell", sell}}; })` opens a menu on
  the right mouse button. It closes on a choice, a press outside it, or Escape.

## Show a long list

A `Repeat` makes a row for everything in the list. It is a layout of its own, so set the `spacing`
between the rows, and the `width` they are to fill, on it. A `VirtualList` inside a `ScrollView`
makes only the rows that can be seen, so ten thousand rows cost what a screenful does. Every row is
as tall as you say.

```cpp
class Library : public GameState {
public:
  int books = 10000;
  ZEN_KEEP(books);

  Library() {
    auto& scroll = root.add<ScrollView>().size(fill(), fill()).padding(12);
    scroll.add<VirtualList>(&books, 28, [](Layout& row, int i) {
      row.add<Text>("Book {}", i + 1);
    });
  }
};
```

## Make a component of your own

Derive from `Component`, draw inside `box()`, and use `theme()` for the colours so that it follows
the screen it is on.

```cpp
class Gauge : public Component {
public:
  explicit Gauge(const double* value) : _value(value) { size(80, 80); }

protected:
  void draw(Graphics& g) override {
    const Vector2 middle = box().center();
    const double angle = pi * (0.75 + 1.5 * *_value);
    g.draw_circle(middle, 38, theme().line, 6);
    g.draw_line(middle, middle + Vector2::from_angle(angle) * 28, theme().accent, 4);
  }

private:
  const double* _value;
};
```

`root.add<Gauge>(&speed)` then puts one on a screen, and every setting above works on it. To answer
the mouse and the keys as well, override `covers`, `on_press`, `on_drag` and `on_keys`
([a component of your own](reference/components.md#a-component-of-your-own)).

## See the boxes

When something is not where you expect, open the workbench with F1 while the game runs and press
**Boxes**. Every component is outlined, and the one under the mouse says what it is, how big and
where.

## Closing summary

You can now build a screen, and change its shape and its look. You should be able to do the
following:

- Show a number on the screen that follows a member of the state, with nothing to call when it
  changes.
- Make a button as wide as its column, and pin a panel to a corner.
- Turn a column into a row where there is room for it.
- Give a whole game your own colours, and one button a colour of its own.
- Draw a component that Zengine does not have.

If one of these feels out of reach, its section above is the place to read again.
[examples/settings.cpp](../examples/settings.cpp) is a good file to change next.
