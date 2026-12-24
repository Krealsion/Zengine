# Keeping: reference

## Summary

What `ZEN_KEEP` and `ZEN_REMEMBER` keep, how a value finds its way back, and the tree it is kept in.
The guide is [keeping state](../keeping-state.md); the headers are
[`keep.hpp`](../../include/zengine/keep.hpp) and [`kept.hpp`](../../include/zengine/kept.hpp).

## The two lines

`ZEN_KEEP(a, b, c)` stands in a state or a struct, and names up to 256 of its members.
`ZEN_REMEMBER(a, b)` stands in a state. A state may have either, or both, naming different members.

| | `ZEN_KEEP` | `ZEN_REMEMBER` |
|---|---|---|
| new code while the game runs | goes across | goes across |
| a step back in time | goes back | goes back |
| the workbench | shown, and can be changed | shown, and can be changed |
| `load_game()` | comes back from the save | stays as it is |
| another state of the same type | starts at its default | starts with what was last noted |
| the program started again | gone, unless a save is loaded | there |

What is remembered is noted every 120 pictures, whenever a state is made, once a state that is taken
away has had its `leave()`, before a save is loaded, and when the game is closed. New code and a
step back take it along whole: also what belongs to a state that is not on the stack then.

A state that `replace` or `go_to` puts in the place of one of its own type is made before that one
leaves, and has the last word. What was set on the new one stays, as in `replace<Run>().best = 0`;
the rest is what the old one had in the end, with what it changed in its `leave()`. Then comes the
new one's `start()`, which may change any of it.

## What can be kept

| Type | How it is kept |
|---|---|
| `bool`, whole numbers, `float`, `double`, `std::string` | as itself |
| an enum | as its number, so put new values at the end |
| `std::vector`, `std::array`, `std::optional`, `std::pair`, `std::map`, `std::unordered_map` | as a list |
| `Vector2`, `Rectangle`, `Color`, `Timer`, `Random`, a struct with a `ZEN_KEEP` | as named values |
| `Kept` | as it is |

A member of any other type does not compile, and the message names the line.

## How a value comes back

- Each value is found by its member's name. A name that is not there leaves the member as the
  constructor made it, and a name nobody asks for is passed over.
- A value that does not fit is passed over too: words for a number, or a number too large for the
  member's type.
- A state is found by its class's name. One that no longer exists is left out, and the console says
  `There is no state called ... any more.`
- Values are loaded where they stand. An element of a vector, by its place, or of a map, by its key,
  that was there before keeps its place in memory and what its struct leaves out of `ZEN_KEEP`. So a
  pointer to it stays good. A pointer to an element that is gone does not, nor one into a vector
  that comes back with more than it has room for ([point at what is
  kept](../keeping-state.md#point-at-what-is-kept)).

## Kept, the tree

A `Kept` is nothing, a `bool`, a whole number, a number, words, a list of `Kept`, or a map from
names to `Kept`. It has two spellings: `to_bytes`, small and quick, and `to_text`, JSON that a
person can read. `from_bytes` and `from_text` give nothing when what they are given is not a whole
tree.

| Call | What it gives |
|---|---|
| `as_bool()`, `as_whole()`, `as_number()`, `as_text()` | the value as that kind, or nothing when it is another |
| `list()`, `map()` | the list or the map in it, or null |
| `find(name)`, `at("foes/2/health")` | what is there, or null |
| `k[name]`, `push(value)` | a value in a map, made when there is none; one more in a list |
| `in_words()` | a value as a person would read it |

A saved game is a tree with `states` in it, a list from the bottom of the stack up. In each, `is` is
the state's class, `kept` holds its members by name, `time` is how long it has been played, and `ui`
is where its lists are scrolled to and which component has the keyboard. Each component is found
again by the way to it from `root`: by its [`name`](components.md#what-every-component-can-be-told)
where it has one, by its row in a `VirtualList`, and else by its number among those beside it. So a
name keeps the keyboard and the scroll with a component when new code puts another before it.
`begins` is the theme it
began with, there when that is not the theme of the state below, and `theme` the one it has, there
when it changed after the constructor. So a tool can read a save without the game:

```cpp
int gold_in(std::string_view save_file) {
  const std::optional<Kept> save = Kept::from_text(save_file);
  const Kept* gold = save ? save->at("states/0/kept/gold") : nullptr;
  return gold ? int(gold->as_whole().value_or(0)) : 0;
}
```

The same paths, without `states/0/kept`, are what [`kept` and
`change`](testing.md#what-the-game-keeps) take in a test.

## Files

A save called `cave` is `cave.save.json` in the saves folder, and what is remembered is
`remembered.json`. A character that a file name may not hold is written as its number between
percent signs. Each file is written beside the old one and then put in its place, so a power cut
loses the new save at worst. A file that cannot be read is passed over.

## Closing summary

You should now be able to say what becomes of any member when the code changes, a save is loaded or
the program is started again, and to read a save from another program. If a value does not come
back, look at whether its name or its type has changed.
