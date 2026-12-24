# Contributing

## Summary

This page is for everyone who changes Zengine, a person or an agent. It says how to build and test
it, what a change has to show, how text is written here, and how a change is sent. To make a game
with Zengine you need none of it: [making a game](docs/making-a-game.md) is the page for that.

**Code from outside waits for now.** The terms on which Zengine takes somebody else's code are not
set yet, and until they are, no pull request from outside is merged. An issue is welcome today: what
broke, what was hard to find, what you would want. When the terms are set, this page says them, and
everything below holds for your pull request as well.

Zengine works by the same rules as [Loom](https://github.com/Krealsion/Loom), which it stands on,
and [Loom's guide](https://github.com/Krealsion/Loom/blob/main/CONTRIBUTING.md) gives the reasons
for them at length. This page holds what is true for Zengine.

## Where things live

| Folder | What is in it |
|---|---|
| `include/zengine` | everything a game includes; its comments are documentation for a stranger |
| `src` | the engine: states, components, drawing, fonts, what is kept. It opens no window |
| `player` | the program around a game: the window, the sound, the saves, the workbench, the rebuilding |
| `cmake` | the functions a project uses, and the commit of Loom that Zengine is built with |
| `docs` | the guides and the [reference](docs/reference/README.md) |
| `examples` | one small game for each thing a guide shows |
| `games` | pong, which the tests of the player also use |
| `starter` | the project a person copies to begin |
| `tests` | the engine's own tests, and the checks on the pages and the starter |
| `third_party` | what others made, under licences of its own; it stays as it came |

## Build and test

You need Windows, the C++ tools of Visual Studio 2026, CMake 4.2 or newer, and Git. From the top of
a clone:

```powershell
cmake -S . -B build
```
```powershell
cmake --build build --config Release --parallel
```
```powershell
ctest --test-dir build -C Release --output-on-failure
```

The first configure fetches Loom at the commit in
[cmake/ZengineLoom.cmake](cmake/ZengineLoom.cmake). To build with a Loom of your own, add
`-DZENGINE_LOOM_DIR=<folder>` to the first command.

One test program takes words, and runs the tests whose names hold one of them:
`.\build\tests\Release\test-stage.exe save`.

Some mistakes with memory, such as reading what was just deleted, may well pass every test. When
your change is about what lives how long, or takes something out while it is in use, run the tests
once more with memory checked, in a build of its own. A test then ends at the first such mistake,
and says where:

```powershell
cmake -S . -B build-asan -DZENGINE_ASAN=ON
```
```powershell
cmake --build build-asan --config Release --parallel
```
```powershell
ctest --test-dir build-asan -C Release --output-on-failure
```

It needs AddressSanitizer, which Visual Studio's installer has under Individual components. The
cases of `test-player` are tests of their own there.

### On Linux

GCC 14 or newer, CMake 4.2, Ninja, and SDL3 installed where CMake finds it: on Ubuntu 26.04 that is `g++ cmake
ninja-build libsdl3-dev`. GCC 15.2 with SDL 3.4 is what was tried. The tests need no display.

```bash
cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure
```

GitHub types the same lines for every pull request, on Windows and on Linux:
[test.yml](.github/workflows/test.yml). Run them on your own machine first, and say in the pull request
what you ran, at which commit, and with which compiler. A green says that nothing complained: look too
at whether the test that matters was among those that ran.

## Make a change

- **Start from the current `main`**, on a branch for one thing. Open an issue before a large change,
  so that its direction is agreed first.
- **Show it red, then green.** Write the test first and watch it fail on the unchanged code, for the
  reason you are there. Then mend the code. A test that has never failed has not shown that it
  catches anything. What a player does is tested with a [rehearsal](docs/testing-a-game.md); a
  change to the window, the sound or the rebuilding, in `tests/test_player.cpp`.
- **A game may be a stranger's.** What the window, the sound and the shelf do for a game they also do for one in
  Loom's box: whatever that says, they go on, and give it nothing but its own. `tests/test_stranger.cpp` says things
  to them that no game would, and `ZENGINE_HOSTILE=300` in a build that checks memory lets it go on for five minutes.
- **Try it by hand** when it can be seen or felt, with `.\play pong` or an example, and change the
  game's code while it runs: a game's state has to come through.
- **A message that is changed is a new version.** Code built with one form of a message hears
  nothing of another by the same name and version, and nobody is told. `tests/test_messages.cpp`
  has what each version has held: the changed one takes the next number, and a line of its own
  there.
- **Keep the documentation true.** A change that makes a sentence false corrects it, in the same
  pull request, wherever it stands: a header, a guide, the reference, an example.
- **Read the whole difference before you send it**, every file, as a reviewer will.

[What a change is judged
against](https://github.com/Krealsion/Loom/blob/main/CONTRIBUTING.md#what-a-change-is-judged-against)
and [attacking the
result](https://github.com/Krealsion/Loom/blob/main/CONTRIBUTING.md#attacking-the-result) in Loom's
guide say what a reviewer asks of it. They hold here as they stand.

## Write for a stranger

Every page and comment is written to [Loom's documentation
design](https://github.com/Krealsion/Loom/blob/main/docs/contributing/documentation-design.md), for
a reader who can program and has this repository, and nothing else. In short:

- A page begins with a summary and ends with one, in
  [the page format](https://github.com/Krealsion/Loom/blob/main/docs/contributing/page-format.md).
- Text says what is true now. What was there before, who decided and when are kept by Git.
- A comment says what the names cannot: why, what the code has to stay, or what cannot be seen from
  its line.
- Nothing private: no name for a phase of somebody's work, and no path outside the repository.
- Text and code are 100 columns wide. A table row, a link or a command that cannot break may be
  longer.

Three things about the pages are held by the test suite.

- **Every C++ example is compiled.** Those in a guide, in the reference and on the front page are
  cut out by CMake, and `tests/test_docs.cpp` includes each and plays it. To add an example, write
  it on the page between ` ```cpp ` fences and add its line there. The examples on one page are
  numbered from 0.
- **Every link leads somewhere**, to a file and to a heading in it, and every header is on
  [the reference's list](docs/reference/README.md#the-headers): `tests/check_pages.cmake`.
- **Every example program is played**, by a test of its own and by running it.

## Send it

- **A commit is one step**, and its message says what changed and why, in the present, beginning
  with what it is about: `Text boxes: a paste keeps its accents`.
- **A pull request says** what was wrong or missing, what holds now, what you ran and what it said.
  Where the change can be seen, it shows a picture: `.\play <name> --picture <file.png>` makes one.
- **You are the author.** A commit is authored and committed under the account of the person who
  makes it, never an AI agent, and no commit or pull request carries a co-author line or a credit to
  an AI. You are the one who answers for the code you send, whatever helped you write it, so take
  care in it.
- **A maintainer merges**, and one from outside only once [the terms are set](#summary). Leave the
  pull request open once it is ready.

## Closing summary

You can now change Zengine and show that the change is right. You should be able to do the
following:

- Build it and run every test, or one.
- Write a test that fails for the reason you are there, and make it pass.
- Say which pages a change makes false, and correct them.
- Send a pull request that a reviewer can check without asking you anything.

If one of these feels out of reach, its section above is the place to read again. If it still does,
an issue saying where is welcome.
