# Values: reference

## Summary

The small things a game is made of: points, boxes, colours, time, luck, numbers as words, values
that a component reads again every frame, and tiles. The headers are
[`types.hpp`](../../include/zengine/types.hpp), [`timer.hpp`](../../include/zengine/timer.hpp),
[`random.hpp`](../../include/zengine/random.hpp), [`words.hpp`](../../include/zengine/words.hpp),
[`live.hpp`](../../include/zengine/live.hpp) and [`grid.hpp`](../../include/zengine/grid.hpp).

All of them are plain values: copy them freely, and read and write the members of the first three.

## Points, boxes and colours

`Vector2` is a point, a size or a speed: `x` and `y`. It adds, subtracts, and multiplies by a number
or by another one, member by member.

| Call | What it gives |
|---|---|
| `length()`, `length_squared()`, `distance_to(o)`, `dot(o)` | numbers |
| `normalized()` | the same direction, 1 long; zero stays zero |
| `limited(most)` | no longer than `most` |
| `rotated(radians)`, `angle()`, `Vector2::from_angle(radians)` | turned clockwise; its direction, 0 for right; one long that way |

`Rectangle` is `x`, `y`, `width` and `height`, and `Rectangle::around(center, size)` makes one
around a point.

| Call | What it gives |
|---|---|
| `left()`, `top()`, `right()`, `bottom()`, `position()`, `size()`, `center()` | its edges, corner, size and middle |
| `contains(point)`, `overlaps(box)`, `empty()` | yes or no; the right and bottom edges are outside |
| `moved(by)`, `grown(by)`, `common(box)` | moved; every side moved outward; the part both cover |

`Color` is `red`, `green`, `blue` and `alpha`, each 0 to 255. `Color::hex(0xff8800)` and
`Color::hue(degrees, saturation, brightness)` make one.

| Call | What it gives |
|---|---|
| `faded(amount)` | the same colour, that much as solid |
| `mixed(other, amount)`, `lighter(amount)`, `darker(amount)` | part of the way to another, to white, to black |
| `brightness()` | how bright it looks, 0 to 1 |

`colors` holds `clear`, `white`, `black`, `gray`, `light_gray`, `dark_gray`, `red`, `orange`,
`yellow`, `green`, `teal`, `blue`, `purple`, `pink` and `brown`.

`lerp(a, b, amount)` is part of the way from one value to another. `approach(value, target, step)`
moves a number or a point toward another by at most `step`, and never past it.

## Time

A `Timer` counts the seconds it is given, so it stops when the game is paused and goes back when the
game does. `Timer spawn{2.0};` is two seconds long.

| Call | What it does |
|---|---|
| `tick(dt)` | counts on; true in the one update that reaches the end |
| `every(dt)` | counts on and begins again at each end; gives how many ends that was |
| `done()`, `passed()`, `left()`, `length()`, `progress()` | where it is; `progress()` goes from 0 to 1 |
| `restart()`, `restart(seconds)`, `finish()` | at the beginning; with a new length; at the end |
| `pause()`, `resume()`, `paused()` | whether counting does anything |

A timer of no length is done from the start: `tick` is never true, and `every` gives 0.

`ease` holds shapes for a movement, each taking a number from 0 to 1: `in`, `out`, `in_out`, `back`,
`bounce`, and `pulse`, which goes to 1 and back to 0. Pair one with a timer:
`lerp(from, to, ease::out(timer.progress()))`.

## Luck

Every state shares the game's one `Random`, as `random`, and it is kept with the game: a game taken
back in time rolls the same dice again.

| Call | What it gives |
|---|---|
| `unit()`, `between(low, high)` | a number from 0 up to 1; a number between the two |
| `whole(low, high)` | a whole number, both ends included |
| `chance(of_one)` | true that much of the time: `chance(0.25)` is once in four |
| `direction()`, `inside(box)` | a point 1 long in any direction; a point in the box |
| `pick(vector)`, `shuffle(vector)` | one of its elements, and it must have one; the vector in another order |

The same seed is the same game on every system only when the draws come in the same order. C++ does
not say which part of a call or of a sum is worked out first: in
`Vector2(random.between(0, 9), random.between(0, 9))` Microsoft's compiler draws `y` first, and the
one that builds a game for Loom's box draws `x`. So draw once in a statement, or in curly brackets,
which go from the left: `Vector2{random.between(0, 9), random.between(0, 9)}`. Where a
`std::string` is among what stands in them, Microsoft's compiler does not keep to that. With
`/w14868` it says where, and at some harmless places too.

A few more things of the standard library go another way on another system, and a game that leans on
one goes with them:

- `std::unordered_map` and `std::unordered_set` give what is in them in another order. Go through a
  `std::map`, or look things up and do not go through them.
- `std::sort` puts what is equal in another order; `std::stable_sort` leaves it as it was.
- `std::uniform_int_distribution` and its like make other numbers of the same luck, and `std::hash`
  is another. `random` has what they are for.
- `std::sin` and its like, and with them `from_angle`, `rotated` and `angle`, may differ in the last
  digit. Where two machines have to agree to the end, as in a game that both of them work out, round
  what comes of these, or count in whole numbers.

## Numbers as words

| Call | What it gives |
|---|---|
| `with_commas(1234567)` | `"1,234,567"` |
| `in_short(1234567)` | `"1.23 million"`; `"12,345"` below a million, `"12.3"` below a thousand; always rounded down |
| `as_clock(75)` | `"1:15"`, and `"1:01:15"` for 3675 |

`next_character`, `character_before` and `character_after` step through UTF-8 text.

## Live values

A `Live<T>` is a value that is read again each time it is wanted. A component's setting that takes
one can be given any of these:

| Given | It reads |
|---|---|
| a value, `"Paused"` | that, for good |
| a pointer, `&score` | what the pointer points at now |
| a function, `[this] { return best(); }` | what the function returns now |

`Words` is a `Live<std::string>`, and takes a pointer to or a function giving any value
`std::format` can write; a `bool` reads as `yes` or `no`. `Text` and `Button` also take a sentence
with values in it: `Text("{} of {}", &found, &total)`.

A pointer has to point at something that stays where it is as long as the component does, such as a
member of the state.

## Tiles

A board of square tiles is a `Grid`, and one of its tiles is a `Cell`: a column and a row, both from
0. They are in a header of their own, since a game may well have a `Cell` of its own:
`#include <zengine/grid.hpp>`.

```cpp
class Maze : public GameState {
public:
  Grid board{.cols = 12, .rows = 8, .at = {20, 20}, .tile = 40};
  Cell mouse, cheese{11, 7};
  std::vector<bool> walls = std::vector<bool>(std::size_t(board.count()));
  Timer step{0.2};
  ZEN_KEEP(mouse, walls, step);

  void start() override { look(); }
  void update(double dt) override {
    if (const auto under = board.cell_at(input.mouse()); under && input.clicked()) {
      walls[board.index(*under)] = !walls[board.index(*under)];
      look();
    }
    if (step.every(dt))
      if (const auto next = board.downhill(way, mouse)) mouse = *next;
  }
  void draw(Graphics& g) override {
    for (int i = 0; i < board.count(); ++i)
      g.fill_rectangle(board.box(board.cell(i)).grown(-1),
                       walls[i] ? colors::brown : colors::dark_gray);
    g.fill_circle(board.center(cheese), 14, colors::yellow);
    g.fill_circle(board.center(mouse), 10, colors::white);
  }

private:
  std::vector<int> way; // how far each tile is from the cheese: looked up again when a wall changes
  void look() {
    way = board.distances_to(cheese, [this](Cell c) { return walls[board.index(c)]; });
  }
};
```

| Call | What it gives |
|---|---|
| `cell_at(point)`, `inside(cell)` | the tile under a point, or nothing beside the grid; whether it has that tile |
| `box(cell)`, `center(cell)` | where a tile is |
| `count()`, `index(cell)`, `cell(index)` | how many there are; a tile's number, counted row by row, and back, for a list with an entry for each |
| `distances_to(goal, blocked)` | how many steps each tile is from the goal, by its number; -1 where there is no way |
| `costs_to(goal, cost)` | the same where one tile is harder to cross than another: 1 is open ground, and less than 1 cannot be walked on |
| `downhill(distances, from, facing)` | the next step from there to the goal; nothing at the goal, or without a way to it |

One look at the board serves everybody who walks to the same goal, however many they are, so a
hundred of them cost hardly more than one. Look again when a wall or the goal changes, and not in
every update: a hundred by a hundred tiles are ten thousand to go through.

Tiles have four neighbours, and nobody walks from corner to corner. Of two steps as good, the one
that `facing` leads to is taken, so that whoever walks goes straight on where they can; otherwise
the first of right, down, left and up. It is the same on every system.

## Closing summary

You should now be able to do a game's small arithmetic without writing it yourself, and to choose
what to hand a component so that it follows a value. If a number on the screen stands still, look at
whether the component was given the value or a pointer to it.
