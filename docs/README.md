# Zengine's documentation

## Summary

This is the first page for every question about Zengine. The guides show how to do one thing from
start to finish, the examples are whole programs to copy from, and the reference says exactly what
each call does. To see Zengine run before reading anything, begin at the
[front page](../README.md#play-one).

## Guides

Read the first one first. The others stand by themselves, in any order.

| Guide | It leaves you able to |
|---|---|
| [Making a game](making-a-game.md) | go from the starter to a finished game with several screens |
| [Making a screen](screens.md) | build a menu or a settings screen, arrange it and give it a look |
| [Taking input](input.md) | read the keys and the mouse, and let the player choose the keys |
| [Keeping state](keeping-state.md) | say what outlasts new code, a save and a restart |
| [Changing a running game](changing-a-running-game.md) | change the code and the numbers of a game while it runs, and go back in time |
| [Testing a game](testing-a-game.md) | have a test play the game and check what is on the screen |

## Examples

Each is one small game in one file, with a test that plays it. `.\play <name>`, from the top of the
repository, runs it.

| Example | What it shows | Its guide |
|---|---|---|
| [starter](../starter/game.cpp) | the smallest whole game, as a project to copy | [Making a game](making-a-game.md) |
| [settings](../examples/settings.cpp) | a screen of components that is arranged by the window's width | [Making a screen](screens.md) |
| [controls](../examples/controls.cpp) | keys held, tapped and chosen anew, and the mouse | [Taking input](input.md) |
| [garden](../examples/garden.cpp) | what is kept, saved and remembered | [Keeping state](keeping-state.md) |
| [riddles](../examples/riddles.cpp) | a game that speaks with a weave in another library | [Making a game](making-a-game.md#speak-with-other-weaves) |
| [pong](../games/pong.cpp) | a whole game: a menu, the game, a pause screen and an ending | [Changing a running game](changing-a-running-game.md) |

The starter is a project of its own, and the [front page](../README.md#start-your-own) says how to
build it.

## Reference

[The reference](reference/README.md) has a page for each part of Zengine, and a table of every
header.

## Changing Zengine

[Contributing](../CONTRIBUTING.md) says how to build it, test it and send a change.

## Closing summary

You should now know which page to open. If none of them has your question, the page is missing, and
an issue that asks it is welcome.
