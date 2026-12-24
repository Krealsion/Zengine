# Building and running: reference

## Summary

The CMake functions that make a game, a weave and a test, the one that has memory checked, the
options Zengine's own build takes, and everything a game's program can be told on the command line.
The functions are in [`cmake/ZengineGame.cmake`](../../cmake/ZengineGame.cmake) and
[`cmake/ZengineMemory.cmake`](../../cmake/ZengineMemory.cmake).

## In a project of your own

`add_subdirectory` of a clone of Zengine brings the functions below, and Loom with them. The
[starter's `CMakeLists.txt`](../../starter/CMakeLists.txt) is the whole of what a project needs. It
asks for C++23 and CMake 4.2, the first that knows Visual Studio 2026.

### zen_add_game

```cmake
zen_add_game(<name> <sources...> [ASSETS <folder>] [WEAVES <target>=<role> ...])
```

| It makes | What it is |
|---|---|
| `<name>` | the program to run while the game is being made; it loads the game's code, and takes in new code as it is built |
| `<name>-code` | that code, as a Loom weave; build it from an IDE and a running game takes it in just the same |
| `<name>-ship` | the game as it is handed out, in `<build folder>/ship/<name>`: one program with its code, its assets and a `licences` folder, and nothing that watches or builds. It is built only when asked for |

`ASSETS` is the folder the game's files are in. Without it, that is `assets` beside the
`CMakeLists.txt`, which may be made at any time, also while the game runs. `WEAVES` names other
weaves the game speaks with, each with the role it holds; their libraries are loaded beside the
game, rebuilt with it, and shipped with it.

### zen_add_weave

```cmake
zen_add_weave(<name> <sources...>)
```

makes a library with a Loom weave in it, for `WEAVES`. Its source ends in `ZEN_EXPORT_WEAVE(Class)`.

### zen_add_test

```cmake
zen_add_test(<name> <sources...>)
```

makes a program of [tests](testing.md), and adds it to CTest under the same name. Call
`enable_testing()` once before it, at the top of the project.

### zen_check_memory

```cmake
zen_check_memory()
```

has everything that is added after it, in this folder and those below, built with AddressSanitizer:
a program ends at its first wrong use of memory, and says where. `ZENGINE_ASAN` does it for Zengine
and its Loom. The rest of a program has to go along, as the linker refuses a mixture (`LNK2038`), so
say this after Zengine and before your first game:

```cmake
if(ZENGINE_ASAN)
  zen_check_memory()
endif()
```

## Zengine's own options

| Option | What it does |
|---|---|
| `ZENGINE_LOOM_DIR` | the folder with Loom's source, used as it stands. Empty, Loom is fetched from GitHub at the commit [`cmake/ZengineLoom.cmake`](../../cmake/ZengineLoom.cmake) names |
| `ZENGINE_ANY_COMPILER` | `ON` tries a compiler Zengine has not been built with, such as Visual Studio 2022's, which is refused otherwise |
| `ZENGINE_ASAN` | `ON` has memory checked in Zengine, its Loom and its tests, by AddressSanitizer. Use [a build folder of its own](../../CONTRIBUTING.md#build-and-test); in your own project, see [`zen_check_memory`](#zen_check_memory) |
| `ZENGINE_TESTS` | adds Zengine's own tests to a project that has Zengine inside it. Off unless asked; a clone built by itself always has them |

Zengine carries SDL3 for Windows. On another system it looks for an installed SDL3 with
`find_package`.

## The command line

A game's program takes these. `--help` lists them.

| Option | What it does |
|---|---|
| `--workbench` | begins with the workbench open |
| `--saves <folder>` | keeps saves there |
| `--seed <number>` | begins the luck at that number, the same every time. Without it, the clock chooses; without a window, it is 1 |
| `--clock <time>` | what [`wall_clock`](game-state.md#the-clock-on-the-wall) says as the game begins: `"2026-12-31 23:58"`, or with its second and how far it is ahead of UTC, `"2026-12-31 23:58:30+01:00"`. It goes on from there. Without it, the machine's own |
| `--size <width>x<height>` | the window's size |
| `--silent` | no sound |
| `--record <file>`, `--replay <file>` | writes down everything the player does, and does it again |
| `--headless` | no window, and no waiting |
| `--picture <file.png>` | without a window, plays up to `--after` and writes what is on the screen |
| `--after <seconds>` | ends the game then; with `--picture`, 1 unless told otherwise |
| `--window` | with `--picture`, in a window after all, and no faster than life |
| `--do <seconds>:<deed>:<with>` | something the player does then; give as many as you like |

| Deed | With |
|---|---|
| `press`, `hold`, `release` | a [key's name](input.md#the-keys): `Space`, `Left Shift`, `W` |
| `type` | words |
| `click` | words on the screen, or a place: `400,300` |
| `move` | a place |
| `wheel` | notches, more than 0 for up |

The program exits with 0 when the game is over, and with 1 when it ended standing still because the
game had thrown something, could not begin, or was told something it does not know. To check a game,
use a
[test](../testing-a-game.md).

`.\play <name>` at the top of Zengine's repository builds one of the games or examples there and
runs it with whatever follows the name.

## Closing summary

You should now be able to put a game, its weaves and its tests in a project of your own, and to
start a game in the state and at the moment you want to look at. If a build does not find Zengine or
Loom, the two paths to look at are the one in the starter's `set(ZENGINE` line and
`ZENGINE_LOOM_DIR`.
