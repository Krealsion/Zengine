# Zengine

A C++ engine for small games, made to be easy to build with. You write a game's state, its `update`
and its `draw`, make the screen out of components, and it runs. Then you go on changing it while it
runs.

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

That is a whole program.

## Play one

You need Windows, Visual Studio's C++ tools, CMake 3.25 and Git. It was made with the 2026 tools; a
late 2022 should do, and has not been tried. The first build fetches [Loom](#loom), which Zengine
stands on; everything else is here.

```powershell
.\play pong
```

Its source is in [games](games). The first build takes a minute or two.

**Now, with it running, change something in [games/pong.cpp](games/pong.cpp) and save.** The ball
stays where it was. About three seconds later it is moving by the new code.

| Key | |
|---|---|
| F1 | the workbench: everything the game keeps, as it changes. Drag a number to change it, or click it and type. |
| F2 | pause, and play again (the workbench has to be open for this one and the next two) |
| F3, F4 | one step back, one step on. The slider goes back as far as a minute. |
| F11, F12 | fill the display; take a picture, kept beside the game's saves |

If the new code does not compile, the error appears over the game, which goes on with the code it
had. If the game throws an exception, it stops and says what was thrown; mend it and save, and it
goes on from there.

## Make one

Copy the [starter](starter) folder anywhere, set the path to Zengine in its `CMakeLists.txt`, and
build it:

```powershell
cmake -S . -B build
```
```powershell
cmake --build build --config Release --target my-game
```
```powershell
.\build\Release\my-game.exe
```

`zen_add_game(my-game game.cpp)` is all that CMake has to be told. It also makes `my-game-ship`, the
game as you would hand it to someone: one program with no tools in it, in `build/ship/my-game`.

[docs/making-a-game.md](docs/making-a-game.md) goes through everything a game can use.

## ZEN_KEEP

`ZEN_KEEP(ball, speed, bounces)` names what matters in a state. That one line is what makes these
work, with nothing more to write:

- new code takes over a running game, and a member you have just added starts at its default
- the workbench shows every value and lets you change it
- the game can be taken back in time, and goes the same way again
- `save_game()` and `load_game()` keep all of it, every state on the stack, as JSON you can read
- `--record` and `--replay` play a whole run again, and it ends in the same place

It takes numbers, text, enums, vectors, maps, optionals, and any struct with a `ZEN_KEEP` of its own.

## Test one

```cpp
ZEN_TEST("the game bounces, and quits") {
  Rehearsal<Game> game;
  game.run(5);
  ZEN_CHECK(game.state<Game>()->bounces > 0);
  ZEN_CHECK(game.sees("Bounces: "));
  game.click("Quit");
  ZEN_CHECK(game.over());
}
```

A `Rehearsal` plays a game without a window, as fast as it will go. `game.click("Quit")` clicks what
says so, and `game.sees("Paused")` reads the screen. Any game can also be run and looked at without
a window:

```powershell
.\play pong --picture rally.png --after 4 --do "0.3:click:Against the machine" --do 1.5:hold:W
```

## What it stands on

[Loom](https://github.com/Krealsion/Loom) is a bus on which separate pieces of code, called weaves,
speak in messages with checked shapes, and can be replaced while the program runs. A game here is one
weave. The window, the sound, the saves and the workbench are others, and none holds a pointer to
another. You need not know any of this to make a game, but it is there when you want it: an
opponent, say, can be a weave in its own library, which shares one small header with the game and
can be changed in the middle of a match
([Other weaves](docs/making-a-game.md#other-weaves)).

### Loom

Loom is built from its source along with Zengine. There are two ways to it:

- **Say nothing, and it is fetched.** CMake takes Loom from GitHub, at the one commit named in
  [cmake/ZengineLoom.cmake](cmake/ZengineLoom.cmake), into the build folder. This is what
  `.\play` and the starter do. It needs Git, and the network the first time.
- **Say where it is.** With a clone of Loom of your own, configure with

  ```powershell
  cmake -S . -B build -DZENGINE_LOOM_DIR=<folder>
  ```

  and that folder is used as it stands, whichever commit it is at. Nothing is fetched.

## Good to know

- It has been built and run on Windows with Visual C++ only. Little in it belongs to Windows, but
  nobody has tried it elsewhere.
- There is no gamepad support yet.
- Sounds are `.wav`, pictures are `.png`, fonts are `.ttf`.
- A thrown exception is caught. A crash, such as writing past the end of an array, still ends the
  program.
- What is not named in `ZEN_KEEP` goes back to how the constructor left it when the code changes or
  the game goes back in time. That is right for what is only for show, and a surprise for anything
  else.

## Licence

Zengine is licensed under the AGPL-3.0 ([LICENSE](LICENSE)), as Loom is, and a game made with
Zengine has both in it. Read that licence before you hand a game to anyone. What others made, in
`third_party`, is under licences of its own: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
