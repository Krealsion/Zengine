# Zengine

Zengine is a low-ceremony C++ engine for small games. You write a game's state, its `update` and its
`draw`, make the screen out of components, and it runs. Then you go on changing it while it runs. It
stands on [Loom](https://github.com/Krealsion/Loom), a bus on which pieces of code speak in messages
and can be replaced while the program goes on.

Zengine is under the AGPL-3.0-only, and so is a game you make with it and hand to somebody:
[what that means for your game](#what-that-means-for-your-game).

![Pong, the game that comes with Zengine, in the middle of a rally](docs/pictures/pong.png)

This is a whole program:

```cpp
#include <zengine.hpp>
using namespace zen;

class Game : public GameState {
public:
  Vector2 ball{400, 300}, speed{240, 180};
  int bounces = 0;
  ZEN_KEEP(ball, speed, bounces);

  Game() {
    root.add<Text>("Bounces: {}", &bounces).text_size(32).pin(Spot::Top, {0, 24});
    root.add<Button>("Quit").pin(Spot::BottomRight, {-20, -20}).on_click([this] { exit(); });
  }

  void update(double dt) override {
    ball += speed * dt;
    if (ball.x < 8 || ball.x > width() - 8) speed.x = -speed.x, ++bounces;
    if (ball.y < 8 || ball.y > height() - 8) speed.y = -speed.y, ++bounces;
  }

  void draw(Graphics& g) override { g.fill_circle(ball, 8, colors::white); }
};

ZEN_GAME(Game)
```

`ZEN_KEEP` names what matters in the game. From that one line come saves, going back in time, a
panel where you can change each value by hand, and new code that takes over the running game.

## Play one

You need Windows, the C++ tools of Visual Studio 2026, CMake 4.2 or newer, and Git. From the top of
a clone, in PowerShell:

```powershell
.\play pong
```

The first build fetches Loom and takes a minute or two.

**With it running, change something in [games/pong.cpp](games/pong.cpp) and save.** Make
`radius = 9` into 30, say. About three seconds later the ball is larger, in the same rally. Press F1
for the workbench, which shows everything the game keeps and lets you change it and go back in time
([changing a running game](docs/changing-a-running-game.md)).

`.\play` also runs the [examples](examples), each of them one small file about one thing:
`settings`, a screen of components; `controls`, the keyboard and the mouse; `garden`, a game that
saves and remembers; and `riddles`, a game that speaks with another piece of code.

## Start your own

Copy the [starter](starter) folder anywhere and open the copy's `CMakeLists.txt`. In the line that
begins `set(ZENGINE`, write where your clone of Zengine is. Then, in the copy:

```powershell
cmake -S . -B build
```
```powershell
cmake --build build --config Release --parallel
```
```powershell
.\build\Release\my-game.exe
```

[Making a game](docs/making-a-game.md) goes on from there.

## Where to read

| You want to | Read |
|---|---|
| make a game, from the starter to a finished one | [Making a game](docs/making-a-game.md) |
| make a menu, a settings screen or a panel | [Making a screen](docs/screens.md) |
| read the keys and the mouse | [Taking input](docs/input.md) |
| have saves and a best score, and lose nothing when the code changes | [Keeping state](docs/keeping-state.md) |
| change a game while it runs, and go back in time | [Changing a running game](docs/changing-a-running-game.md) |
| check a game without playing it | [Testing a game](docs/testing-a-game.md) |
| know exactly what a call does | [Reference](docs/reference/README.md) |
| change Zengine itself | [Contributing](CONTRIBUTING.md) |

## How Loom comes in

A game is one weave, which is Loom's word for a piece of code on its bus. The window, the sound, the
saves and the workbench are others, and none holds a pointer to another. You need to know none of
this to make a game. It is there when you want a game that
[speaks with other weaves](docs/making-a-game.md#speak-with-other-weaves).

Loom is built from its source along with Zengine, and there are two ways to it.

- **Say nothing, and it is fetched.** CMake takes Loom from GitHub into the build folder, at the one
  commit named in [cmake/ZengineLoom.cmake](cmake/ZengineLoom.cmake). This is what `.\play` and the
  starter do. It needs the network the first time.
- **Say where it is.** With a clone of Loom of your own, configure with

  ```powershell
  cmake -S . -B build -DZENGINE_LOOM_DIR=<folder>
  ```

  and Loom is built from that folder as it stands, whichever commit it is at. Nothing is fetched.

## Good to know

- Zengine is built and run on Windows with Visual C++. On Linux it is built with GCC 15, on Ubuntu 26.04, and its
  tests pass there: [how](CONTRIBUTING.md#on-linux). `play` and the hotkey are Windows' alone.
- Input is the keyboard and the mouse.
- Sounds are `.wav`, pictures are `.png` and fonts are `.ttf`.
- When a game throws an exception it stops and says what was thrown, and goes on once the code is
  mended. A crash, such as writing past the end of an array, ends the program.

## Licence

Copyright (c) 2026 Joshua DeMoss.

Zengine is licensed under the GNU Affero General Public License, version 3 only (AGPL-3.0-only),
unless a file or directory states otherwise. [LICENSE](LICENSE) is its whole text. Loom is licensed
the same way. What others made, in [third_party](third_party), stays under licences of its own:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

### What that means for your game

**A game made with Zengine comes under the AGPL's terms.** Zengine and Loom are part of it, so when
you hand it to somebody, the whole game goes under the AGPL-3.0-only, your own code included, and
its source goes with it. Whoever plays it over a network, without being handed it, is offered the
source too. A game that only you play asks nothing of you.

Loom is drafting [a creations
exception](https://github.com/Krealsion/Loom/blob/main/LICENSING.md#what-this-means): an additional
permission meant to keep what you create yours. Until it is published there is none, and the terms
above are the ones that hold.

### When you hand a game to somebody

This is what the licence asks of you then, in short; LICENSE is what counts.

- **Leave the `licences` folder with the game.** The [build puts it
  there](docs/making-a-game.md#hand-the-game-to-somebody), beside the program. It holds Zengine's
  licence, the notices, and the licences of SDL3 and of the font that is in every game.
- **Give its source too**, or say where to get it: your game's, and Zengine's and Loom's as you
  built it with them, with any change you made. Whoever uses a changed copy over a network is
  offered that source as well.
- **Add what else is in the game.** A font, a sound or a library that somebody else made comes with
  terms of its own, and its licence belongs in the same folder.
