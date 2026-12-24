# Testing: reference

## Summary

Every call of a `Rehearsal`, which plays a game without a window, and the checks a test makes. The
guide is [testing a game](../testing-a-game.md); the header is
[`rehearsal.hpp`](../../include/zengine/rehearsal.hpp).

## A test

`ZEN_TEST("what it shows") { ... }` is a test. [`zen_add_test`](building.md#zen_add_test) builds a
program of them, which runs them all, or those whose names hold one of the words it is given. It
exits with 0 when every one passed and at least one ran.

| Check | It fails when |
|---|---|
| `ZEN_CHECK(yes)` | that is false |
| `ZEN_CHECK_SAME(a, b)` | the two differ; it says what each was, so both have to be something `std::format` can write |
| `ZEN_CHECK_NEAR(a, b, within)` | two numbers are further apart than that |

A test goes on after a check fails. An exception that leaves a test fails it.

## A rehearsal

`Rehearsal<First> game;` starts a game with that state, in a window of the size it asks for. A game
that speaks with weaves is `Rehearsal<First, Hears<...>, Says<...>>`, as in its `ZEN_GAME`. Its luck
begins at seed 1, and its clock on the wall says noon on the first of January 2026, a Thursday, in
UTC. It has no saves, nothing remembered, and no assets folder.

### Time

| Call | What it does |
|---|---|
| `run(seconds)` | lets that much time go by, sixty updates to a second |
| `step(updates)` | lets that many updates go by; one unless told |
| `set_clock(here, ahead)` | what [`wall_clock`](game-state.md#the-clock-on-the-wall) says from the next update on, and how far that is ahead of UTC. It stands until it is set again |
| `display(144)`, `display(60, 3)` | goes on as on a display of 144 pictures a second; as on a machine so slow that it makes three updates for each picture |

### The player

Each of these takes an update or more, so the game has seen it when the call returns.

| Call | What it does |
|---|---|
| `press(key)` | down in one update, up in the next |
| `hold(key)`, `release(key)` | down, until it is let go |
| `repeat(key, times)` | the keyboard repeats a held key, once in each of so many updates |
| `type(words)` | typed words, which go where a [window's](input.md#words) would |
| `move_mouse(to)`, `click(at)`, `drag(from, to)` | the mouse, in the game's pixels |
| `click(words)` | clicks the component of the top state that says exactly this, or else the first that holds it; of several, one in view. The test fails when there is none, and when it is scrolled out of view |
| `turn_wheel(notches)` | more than 0 for up, where the mouse is |

### What there is to see

| Call | What it gives |
|---|---|
| `sees(words)` | whether they are on the screen, also when broken over two lines |
| `words()` | all the words on the screen |
| `marks()` | everything drawn in the last picture |
| `sounds()`, `notes()`, `clipboard()` | what was played, what was logged, what was copied |
| `window_ways()`, `window_ways_said()` | how the window was last asked to stand, and how many times |
| `trouble()` | what the game threw, or nothing |
| `over()`, `states()` | whether it ended itself; how many states are on the stack |
| `at_rest()` | whether the top state `rests`, and has settled |

### What the game keeps

| Call | What it does |
|---|---|
| `state<T>()` | the top state when it is a `T`, or null; ask again after `reload`, `recall` or a load |
| `kept(path)` | a kept value of the top state, such as `"ball/x"`, or all of them |
| `change(path, value)` | changes one, as the workbench does |
| `snapshot()`, `recall(snapshot)` | the whole game as bytes, and back to it |
| `reload()` | puts the game into its code afresh, as a rebuild does |

### Other weaves

`hears(message)` hands the game a message as another weave would, and lets one update go by. `bus()`
is the Loom bus it runs on, for mounting stand-ins for the weaves it speaks with.

## Closing summary

You should now be able to choose the call for anything a player does or sees. If a test cannot find
what it wants to click, print `game.words()`: that is what the screen says. What is out of view has
to be scrolled to first, as a player would.
