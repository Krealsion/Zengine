# Reference

## Summary

These pages say exactly what each call does, for a person who knows what they want. Someone doing a
thing for the first time will find the [guides](../README.md) quicker. The headers themselves are
documentation too: each begins by saying what it is for, and its comments are the last word on a
call.

## The pages

| Page | What it holds |
|---|---|
| [States and the game](game-state.md) | `GameState`, the window, the stack, sound, saves, `ZEN_GAME` |
| [Components](components.md) | what every component can be told, each component, layouts, themes, and one of your own |
| [Input](input.md) | every question about the keys and the mouse, and the keys there are |
| [Drawing](drawing.md) | `Graphics`, fonts, pictures, patterns and shaders |
| [Values](values.md) | points, boxes, colours, timers, easing, luck, words, live values, tiles and the way across them |
| [Keeping](keeping.md) | `ZEN_KEEP`, `ZEN_REMEMBER`, and what is kept as a tree |
| [Testing](testing.md) | `Rehearsal` and the checks |
| [Messages](messages.md) | what a game and the things around it say to each other on Loom's bus |
| [Building and running](building.md) | the CMake functions, the options, and the command line |

## The headers

A game includes `<zengine.hpp>`, which brings all of these but the last five.

| Header | What it holds | Its page |
|---|---|---|
| `zengine/game_state.hpp` | `GameState`, `Window` | [States and the game](game-state.md) |
| `zengine/stage.hpp` | `ZEN_GAME`, `Hears`, `Says`, and the weave a game runs in | [States and the game](game-state.md), [Messages](messages.md) |
| `zengine/ui/component.hpp` | `Component`, sizes, spots, ranges, menu items | [Components](components.md) |
| `zengine/ui/components.hpp` | `Text`, `Button` and the rest | [Components](components.md) |
| `zengine/ui/layout.hpp` | `Layout`, `ScrollView`, `VirtualList` | [Components](components.md) |
| `zengine/ui/theme.hpp` | `Theme` | [Components](components.md#themes) |
| `zengine/ui/interface.hpp` | what gives a state's components the mouse and the keyboard | [Components](components.md#a-component-of-your-own) |
| `zengine/input.hpp` | `Input`, `Key`, `Mouse` | [Input](input.md) |
| `zengine/graphics.hpp` | `Graphics`, `Align`, and the marks a drawing is made of | [Drawing](drawing.md) |
| `zengine/shade.hpp` | `Pattern`, `Shader` | [Drawing](drawing.md#patterns-and-shaders) |
| `zengine/font.hpp` | `Font` | [Drawing](drawing.md#fonts) |
| `zengine/assets.hpp` | how the files a game brings are found | [Drawing](drawing.md#files) |
| `zengine/types.hpp` | `Vector2`, `Rectangle`, `Color`, `lerp`, `approach` | [Values](values.md) |
| `zengine/timer.hpp` | `Timer`, `ease` | [Values](values.md#time) |
| `zengine/random.hpp` | `Random` | [Values](values.md#luck) |
| `zengine/waker.hpp` | `Waker` | [States and the game](game-state.md#a-thread-of-its-own) |
| `zengine/wall_clock.hpp` | `WallClock` | [States and the game](game-state.md#the-clock-on-the-wall) |
| `zengine/words.hpp` | numbers as words, and steps through UTF-8 | [Values](values.md#numbers-as-words) |
| `zengine/live.hpp` | `Live`, `Words` | [Values](values.md#live-values) |
| `zengine/sound.hpp` | `Tone`, `Playing` | [States and the game](game-state.md#sound) |
| `zengine/keep.hpp` | `ZEN_KEEP`, `ZEN_REMEMBER`, `Keeper` | [Keeping](keeping.md) |
| `zengine/kept.hpp` | `Kept` | [Keeping](keeping.md#kept-the-tree) |
| `zengine/messages.hpp` | the shapes of Zengine's messages, and the roles | [Messages](messages.md) |
| `zengine/rehearsal.hpp` | `Rehearsal`, `ZEN_TEST` and the checks; for a test | [Testing](testing.md) |
| `zengine/grid.hpp` | `Grid`, `Cell`, and the way across | [Values](values.md#tiles) |
| `zengine/bitmap.hpp` | a picture as pixels, read from and written to a `.png` | [Drawing](drawing.md#files) |

## Closing summary

You should now be able to find the page and the header for any name in Zengine. If a name you met is
in neither table, searching the [headers](../../include/zengine) for it finds it, and a table with a
gap is worth an issue.
