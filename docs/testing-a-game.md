# Testing a game

## Summary

This guide leaves you able to write a test that plays your game, checks what is on the screen, and
runs in a fraction of a second. It assumes you know what a state is, from
[making a game](making-a-game.md). Every C++ example is compiled and run by the test suite.

### Glossary

- **Rehearsal**: a game played by a test, without a window and without waiting.

## Write a test

A test includes the game's source file and rehearses the game's first state. This one plays the
`Camp` from [keeping state](keeping-state.md#save-and-load).

```cpp
ZEN_TEST("a night at the camp takes a day") {
  Rehearsal<Camp> game;
  ZEN_CHECK(game.sees("Day 0"));
  game.click("Sleep");
  ZEN_CHECK(game.sees("Day 1"));
  ZEN_CHECK_SAME(game.state<Camp>()->days, 1);
}
```

`game.click("Sleep")` clicks the component that says so, `game.sees` reads the words on the screen,
and `game.state<Camp>()` hands you the state itself, to look at its public members. `ZEN_CHECK` goes
on after a failure and says which line it was; `ZEN_CHECK_SAME` also says what the two values were.

In `CMakeLists.txt`, one line makes the program that runs it:

```cmake
zen_add_test(test-my-game test.cpp)
```

The [starter](../starter) has both already. Build and run the tests with:

```powershell
cmake --build build --config Release --parallel
```
```powershell
ctest --test-dir build -C Release --output-on-failure
```

A test program run by itself takes words, and runs the tests whose names hold one of them:
`.\build\Release\test-my-game.exe night`.

## Play as the player does

| Call | What it does |
|---|---|
| `run(3)` | lets three seconds of the game go by |
| `step(10)` | lets ten updates go by, sixty to a second |
| `display(144)` | goes on as on a display that shows 144 pictures a second, with updates as short |
| `press`, `hold`, `release` | one key: down and up, down, up |
| `click`, `move_mouse`, `drag`, `turn_wheel` | the mouse |
| `type("Ada")` | words, for the text box that has the keyboard, or a state that asks `input.typed()` |

Then look at what came of it. `sounds()` are those it played, `notes()` is what it logged,
`states()` how many states are on the stack, `over()` whether it ended, and `trouble()` what it said
if it threw something. A game that throws stands still, so a last line of
`ZEN_CHECK_SAME(game.trouble(), "");` is worth having in every test.

To begin a test in the middle of a game, set the state's members, or change a kept value by its path
as the workbench does: `game.change("ball/x", 300)`.

A state that asks [what day it is](reference/game-state.md#the-clock-on-the-wall) is told by the
test: `set_clock(local_days(2026y / December / 31) + 23h + 59min)`, and once more for the minute after.
Until then it is noon on the first of January 2026, wherever and whenever the test runs.

## Check that nothing is lost

Two mistakes are easy to make and hard to see while playing: a member left out of `ZEN_KEEP`, and
luck that does not come from `random`. Take the game back and play the same seconds twice, and both
show: a game that leaned on either ends somewhere else the second time.

```cpp
ZEN_TEST("the cave outlasts new code, and goes the same way twice") {
  Rehearsal<Cave> game;
  game.run(1);
  const Kept before = game.kept();
  game.reload(); // as when the code is changed while the game runs
  ZEN_CHECK(game.kept() == before);

  const std::string then = game.snapshot();
  game.run(2);
  const std::string once = game.snapshot();
  game.recall(then); // back in time
  game.run(2);
  ZEN_CHECK(game.snapshot() == once);
}
```

The first half shows that what the game keeps comes through new code as it was: that no constructor
puts something else in its place. `reload` and `recall` make the states again, so ask for
`game.state<Cave>()` anew after either.

## Know what a rehearsal leaves out

A rehearsal runs the game's real code, with stand-ins for the window, the sound and the saves.

- It has no assets folder, so a picture from there has no size, and words in a font from there are
  in Zengine's own.
- It begins with nothing saved and nothing remembered. A save made in a test can be loaded in the
  same test.
- Its luck begins at the same place each time, and its clock stands.
- When the game ends itself, `over()` is true, and the states' `leave` is not called.

To try the whole program instead, with its window's drawing and its files, run it with `--picture`
([have the game play itself](changing-a-running-game.md#have-the-game-play-itself)).

## Rehearse a game that speaks with weaves

Name what the game hears and says, as `ZEN_GAME` does, and hand it a message as the other weave
would: `game.hears(Answer{"a river"})`. [examples/test_riddles.cpp](../examples/test_riddles.cpp)
does that, and also puts a stand-in for the other weave on the game's bus, to see what it is asked.

## Closing summary

You can now test a game by playing it. You should be able to do the following:

- Write a test that clicks through a menu and checks what the screen says.
- Hold a key for half a second of the game's time, in no time at all.
- Show that a game comes through new code, and goes the same way twice.
- Say what a rehearsal does not cover, and how to look at that.

If one of these feels out of reach, its section above is the place to read again. Pong's own tests
are in [games/test_pong.cpp](../games/test_pong.cpp).
