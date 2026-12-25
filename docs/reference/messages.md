# Messages: reference

## Summary

What a game and the things around it say to each other on Loom's bus. A game does not need this
page: `GameState` says all of it in its own words. It is for a person writing a weave that watches
or drives a game, or a different window, sound or shelf for one. The header is
[`messages.hpp`](../../include/zengine/messages.hpp), which gives every field; Loom's [mental
model](https://github.com/Krealsion/Loom/blob/main/docs/guides/mental-model.md) explains weaves,
roles and shapes.

## Who is on the bus

| Role | Who holds it |
|---|---|
| `zengine.game` | the game: a stage, which holds the states |
| `zengine.conductor` | keeps time, and tells the game when to move on |
| `zengine.screen` | the window |
| `zengine.sound` | plays sounds |
| `zengine.shelf` | keeps saves in files |
| `zengine.workbench` | the panel beside a game that is being made; a stage itself, made of the same components |

`zen::role` has each as a constant. None holds a pointer to another.

## What the game is told

| Shape | What it says |
|---|---|
| `Begin` | the assets folder, the seed, the saves, what is remembered; the first starts the game, and later ones tell it again |
| `Step` | move on by `times` updates of `dt`, with what the player did since the last, and draw. Among what the player did is what [the clock on the wall](game-state.md#the-clock-on-the-wall) says, each time the minute is another; a step of no updates before `Begin` says only that |
| `Recall` | be as you were when this was kept |
| `Change` | change one kept value, by its path from the top: `states/0/kept/ball/x` |
| `ShowBoxes` | draw the edges of every component, or stop |
| `AssetsChanged` | files in the assets folder changed |
| `Files` | the files themselves, for a game that can read none, as one in Loom's box; before `Begin`, and again when they changed |
| `Closing` | the program is about to end |

The same `Step`s given to the same game always end in the same place. Replaying a run is nothing
more than that.

## What the game says

| Shape | To | What it says |
|---|---|---|
| `Picture` | screen | what the window should look like, as ink that `read_ink` reads |
| `WindowWish`, `WindowWays` | screen | the window the game would like, and how it stands among the others |
| `Copy` | screen | words for the clipboard |
| `PlaySound`, `StopSound` | sound | what a state's `play` and `stop_sound` ask |
| `Save`, `DropSave` | shelf | keep a save under its name; forget one |
| `Remember` | shelf | what is remembered between runs, which is no save and has no name |
| `Note` | conductor | a line that was logged, or what went wrong |
| `WakeOn` | conductor | the event by which a thread of the game's asks for an update |
| `Quit` | conductor | the game is over |

`Watched` is what the conductor tells the workbench each time the window is drawn, and `Drive` what
the workbench tells the conductor: `pause`, `play`, `step`, `back`, `goto`, `again` or `boxes`.

Each shape's name on the bus is `zengine.` and its name here, such as `zengine.Step`.

A shape that has been sent stays as it is; what it says differently from then on is its next
version. `Begin` is at version 2, which added what is remembered, and the rest are at 1. The player
refuses a game that was built with another version of `Begin`, in words, since it would never begin.
[`tests/test_messages.cpp`](../../tests/test_messages.cpp) lists what every version has held.

## The stage

A game's weave keeps one shape, `Held`, with all the game's states and what it remembers in one
field of bytes, which [`Kept::from_bytes`](keeping.md#kept-the-tree) reads. `held_by(bus, id)` gives
it for a stage that is between two messages. Because the shape is the same whatever the game keeps,
Loom can put new code behind a running game. When the new code hears other shapes than the old, the
player mounts it as a new weave and hands the state over.

`mount_stage<Stage<First>>(bus, role)` puts a game written into your own program on a bus.

## Closing summary

You should now be able to write a weave that listens to a game or steps it, and to say which role to
speak to. If a message does not arrive, Loom's
[diagnostics](https://github.com/Krealsion/Loom/blob/main/docs/guides/diagnostics.md) say how to see
why the bus refused it.
