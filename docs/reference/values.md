# Values: reference

## Summary

The small things a game is made of: points, boxes, colours, time, luck, numbers as words, and values
that a component reads again every frame. The headers are
[`types.hpp`](../../include/zengine/types.hpp), [`timer.hpp`](../../include/zengine/timer.hpp),
[`random.hpp`](../../include/zengine/random.hpp), [`words.hpp`](../../include/zengine/words.hpp) and
[`live.hpp`](../../include/zengine/live.hpp).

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

## Closing summary

You should now be able to do a game's small arithmetic without writing it yourself, and to choose
what to hand a component so that it follows a value. If a number on the screen stands still, look at
whether the component was given the value or a pointer to it.
