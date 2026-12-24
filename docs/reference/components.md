# Components: reference

## Summary

What every component can be told, what each kind adds, how layouts put them in order, themes, and
what to override in a component of your own. The guide is [making a screen](../screens.md); the
headers are in [`zengine/ui`](../../include/zengine/ui).

Every setting hands the component back, so settings follow one another in a sentence. **Live** in a
table marks what may also be a pointer or a function, read again every frame
([live values](values.md#live-values)).

## What every component can be told

### Its size and place

| Setting | What it does |
|---|---|
| `width(s)`, `height(s)`, `size(w, h)` | pixels, `percent(50)`, `fill()`, `fill(2)` or `fit()`; `percent(50) - 20` adds or takes pixels |
| `min_width`, `max_width`, `min_height`, `max_height` | limits in pixels |
| `margin(sides)`, `padding(sides)` | room kept clear around it, and inside it: `8`, `{across, down}` or `{left, top, right, bottom}` |
| `pin(spot, offset)` | out of its parent's order, held to a `Spot` of the parent's whole box |
| `at(corner)` | the same, with its top left corner exactly there |
| `align_self(a)` | where it sits across its parent's row or column, whatever the parent says |
| `nudge(by)` | live: drawn and clicked that far from its place, moving nothing else |

The spots are `TopLeft`, `Top`, `TopRight`, `Left`, `Middle`, `Right`, `BottomLeft`, `Bottom` and
`BottomRight`.

### Its look

| Setting | What it does |
|---|---|
| `background(c)`, `border(c, thickness)` | live colours |
| `rounded(radius)`, `shadow(soft, solid)` | round corners; a shadow under it |
| `pattern(p)`, `shader(source)` | over the background ([patterns and shaders](drawing.md#patterns-and-shaders)) |
| `faded(solid)` | live: 0 cannot be seen, 1 is as usual, for it and all inside it |
| `retheme(change)` | a [theme](#themes) of its own, for it and all inside it |

### When it is there, and what it does

| Setting | What it does |
|---|---|
| `shown_when(when)` | live: while it is false, the component takes no room |
| `enabled_when(when)` | live: while it is false, it and all inside it are faint and cannot be used |
| `on_click(what)` | the left button went down and up on it, or its key was pressed |
| `on_double_click(what)` | two clicks within 0.4 seconds, on it or on something in it; each click still does what it does |
| `key(k)` | that key does what a click does, unless what has the keyboard uses it first, as Enter and Space |
| `tooltip(words)` | live words, once the mouse has rested on it for 0.45 seconds |
| `hover_card(build)` | the same with a `Layout` that you fill |
| `context_menu(items)` | the right button opens a menu of the `MenuItem`s that `items(at)` returns |
| `on_context(what)` | the right button, told to you instead |
| `offer_inside(items)` | items added to the menu of any part inside it |
| `name(n)` | a name for `Layout::find`, and by which it has its scroll and the keyboard again in new code |

The mouse can be on a component that covers what is behind it: one that is clicked, one with a
background, a pattern, a shader, a hover card or a context menu, and every one a player works.
Words, a bar and a picture by themselves cover nothing. A tooltip shows on any of them, and takes no
click from what is behind.

A `MenuItem` is its `words`, what it does (`act`), `enabled`, and `line_before`, which draws a line
above it.

### At each size

`within(range, look)` gives the component a `RangeLook` while the room its parent has for it is in a
`Range`. The room is the parent's box inside its padding; for `root` it is the window.

- A `Range` has `from_width`, `to_width`, `from_height` and `to_height`, each `from` included and
  each `to` not. What is left out has no limit.
- A `RangeLook` may give sizes and their limits, `margin`, `padding`, `pin`, `offset`, `in_flow`,
  `align_self`, `shown`, and for a layout its `arrangement`, `columns`, `spacing`, `align` and
  `gather`.
- Ranges are checked whenever that room changes, in the order they were given. Every one that holds
  applies, a later one over an earlier. When none holds, the component is as it was when it was
  first laid out. A component uses its first 64.

### Asking it

`box()` is where it is in the window, as last laid out. `shown()`, `enabled()`, `hovered()`,
`held()`, `focused()`, `parent()` and `words()` answer as their names say. `focus()` gives it the
keyboard, and `remove()` takes it out of its parent, which is safe from its own `on_click`.

## Layouts

A `Layout` puts what is in it in order. `add<T>(...)` makes a component at the end and hands it
back.

| Setting | What it does |
|---|---|
| `vertical()`, `horizontal()` | one below the other, which is how a layout begins; one to the right of the other |
| `grid(columns)` | rows of that many, every column as wide as the others |
| `stacked()` | all in one place, later ones on top |
| `wrap()`, `wrap_down()` | a row that goes on below when it is full; a column that goes on to the right |
| `spacing(p)`, `line_spacing(p)` | the room between one and the next, and between lines that wrap |
| `align(a)` | where each sits across the way they go: `Align::Start`, `Center` or `End` |
| `gather(a)`, `spread()` | where they gather along the way, when there is room left; the first and last at the ends |
| `center()` | in the middle both ways |
| `panel()` | filled, bordered, rounded and padded as the theme says |
| `menu()` | its first button has the keyboard from the start |

`count()`, `child(i)`, `find(name)` and `clear()` go through what is in it.

A `ScrollView` is a layout whose contents may be larger than it is. The wheel and its bar move them.
Give it a size: one that fits its contents has nothing to scroll. `sideways()` lets it scroll across
as well, `scroll_to`, `scroll_to_end` and `reveal` move it, and `at_end()` says whether it is at its
end.

## The components there are

| Component | What it shows | Its own settings |
|---|---|---|
| `Text(words)`, `Text("{} of {}", &a, &b)` | live words, broken into lines that fit | `text_size`, `color`, `faint`, `text_align`, `font`, `selectable(true)` for words that can be chosen and copied |
| `Button(words)` | live words to click | `primary`, `quiet`, `color`, `chosen_when`, `text_size`, `text_align` |
| `CheckBox(words, &yes)` | a `bool`, turned by a click | `on_change` |
| `Slider(&number, low, high)` | a number, moved by dragging or by the left and right arrows | `step`, `on_change`; a whole number moves by ones |
| `DropDown(choices, &chosen)` | one of several, chosen by its place (`int`) or its words (`std::string`) | `on_change` |
| `TextBox(&text)` | one line a person can change | `hint`, `at_most`, `only("0123456789")`, `text_size`, `on_change`, `on_enter`, `select_all` |
| `Bar(amount)` | how full something is, from 0 to 1; live | `color`, `upright` |
| `Image(file)` | a `.png` from the assets, its name live | `tint` |
| `Canvas(draw)` | what `draw(Graphics&, Rectangle)` draws in its box | |
| `Space`, `Divider` | empty room; a thin line | |
| `Repeat(how_many, build)` | a row for each, made by `build(row, i)` as the live number grows | those of a [`Layout`](#layouts), such as `spacing` |
| `Fold(title, &open)` | a heading that shows and hides what is added to its `inside()` | |
| `VirtualList(how_many, row_height, build)` | the same as `Repeat`, with only the rows in view | `overscan`, `on_dropped` |

`on_change` hands your function the new value: a `CheckBox` a `bool`, a `Slider` a `double`, also
for a whole number, and a `DropDown` the place chosen. A `TextBox` hands nothing to it or to
`on_enter`.

`Slider` and `DropDown` also take two functions, to get and to set, for a value that is not a
variable. `CheckBox` and `TextBox` take a pointer alone.

An `Image` with neither size given is as large as the picture. Given only a width or only a height
in pixels, the other follows. It keeps the picture's shape, inside its box when that is another,
unless it is given both sizes: then the picture is stretched over them. When the picture is not
found, an `Image` without both sizes is not seen at all, and the console says why.

A `VirtualList` belongs in a `ScrollView`, and every row is `row_height` tall. A row is told its
place in the list, as in a `Repeat`, so look the thing up by its place each time.

## Themes

| Member of `Theme` | What it colours or sets |
|---|---|
| `ground`, `panel`, `raised` | behind everything; a box that holds others; a button or a field |
| `line`, `text`, `faint` | borders; words; words that matter less |
| `accent`, `on_accent`, `danger` | what is chosen, filled or focused; words on that; free for the game to use |
| `text_size`, `rounded`, `font` | 18 and 8 pixels, and Zengine's own font, until changed |

`Theme::dark()` is the one a game begins with, `Theme::light()` the other, and `with_accent(c)` the
same theme around another colour.

A state that another state puts in place begins with that one's theme, may set its own in its
constructor, and may change it as the game runs.

A state looks the same after new code, a load and a step back, with nothing to name in `ZEN_KEEP`.
It begins again with the theme it had begun with, also when the state it came from is gone, and a
theme changed since the constructor is put back whole. What the constructor sets is as the code says
now, so a colour changed there shows as soon as the code is saved.

## A component of your own

Derive from `Component`. Everything above then works on it.

```cpp
class Switch : public Component {
public:
  explicit Switch(bool* on) : _on(on) { size(56, 30); }

protected:
  void draw(Graphics& g) override {
    g.fill_rectangle(box(), *_on ? theme().accent : theme().raised, 15);
    g.fill_circle({box().x + (*_on ? 41 : 15), box().center().y}, 11, theme().on_accent);
  }
  bool covers() const override { return true; }       // the mouse can be on it
  bool takes_focus() const override { return true; }  // Tab stops at it
  Cursor cursor(Vector2) const override { return Cursor::Hand; }
  void on_clicked() override { *_on = !*_on; }        // by the mouse, or by Enter

private:
  bool* _on;
};
```

| Override | What for |
|---|---|
| `draw(g)` | what it looks like, inside `box()`, or `inside()` for the box without its padding |
| `update(dt)` | what moves by itself, each frame it is shown |
| `fit_width(widest)`, `fit_height(width)` | how big it wants to be, when it is told no size |
| `refresh()` | read live values again; call `Component::refresh()` first |
| `covers()` | true, and a click on it is its own and not the game's |
| `on_press`, `on_drag`, `on_release`, `on_wheel` | the mouse, with where it is; one hidden, made unusable or covered by another state while `held()` hears no more of that press, `on_release` included |
| `on_clicked()` | a click, by the mouse or a key |
| `takes_focus()`, `focus_on_click()`, `on_keys(input)` | the keyboard; return true from `on_keys` to keep the keys from everything else |
| `takes_words()` | true, and the window hands over typed words while it has the keyboard; read them in `on_keys` from `input.typed()` |
| `popup()`, `draw_popup(g)` | something drawn over all else, such as an open list |
| `keep(k)` | what of it should outlast new code: `k("scrolled", _scrolled)` |
| `words()` | what it says, so that a test can find it |

`theme()`, `font()` and `ui()` are the theme it is under, the font of that theme, and the state's
`Interface`, which knows the mouse and which component has the keyboard.

## Closing summary

You should now be able to look up any setting, say how it behaves when it is live, and know which
member to override for something Zengine does not have. If a component does not do what its row
says, turn on **Boxes** in the [workbench](../changing-a-running-game.md#open-the-workbench) and see
where it is.
