# Keeping state

## Summary

This guide leaves you able to say which parts of a game outlast a change of its code, a step back in
time, a save and a restart, and to give a game saves and a best score. It assumes you know what a
state is, from [making a game](making-a-game.md). Every C++ example is compiled and played by the
test suite.

A whole game to read beside it is [examples/garden.cpp](../examples/garden.cpp). From the top of the
repository, `.\play garden` runs it.

## Name what matters

`ZEN_KEEP` names the members of a state that are the game. Everything else is worked out again.

```cpp
struct Foe {
  Vector2 at;
  int health = 3;
  double flash = 0; // only for show, so it is left out
  ZEN_KEEP(at, health);
};

class Cave : public GameState {
public:
  int depth = 1;
  std::vector<Foe> foes;
  std::map<std::string, int> bag;
  Timer torch{60};
  ZEN_KEEP(depth, foes, bag, torch);

  void start() override {
    for (int i = 0; i < 3; ++i) foes.push_back({random.inside(screen())});
    bag["rope"] = 1;
  }
  void update(double dt) override { torch.tick(dt); }
};
```

That one line is what makes these work, with nothing more to write:

- new code takes over the running game
- the workbench shows each value and lets you change it
- the game can be taken back in time
- `save_game()` and `load_game()` keep all of it
- a recorded run ends in the same place when it is replayed

A member you leave out is, each time, as the constructor leaves it. That is right for what is only
for show, and a surprise for anything else: when something in a game jumps back to its beginning
after a change of code, look for it in `ZEN_KEEP`.

### Keep what can be written down

These can be kept: `bool`, numbers, enums, `std::string`, Zengine's `Vector2`, `Rectangle`, `Color`,
`Timer` and `Random`, and a `std::vector`, `std::array`, `std::optional`, `std::pair`, `std::map` or
`std::unordered_map` of what can be kept. A struct of your own can be kept once it has a `ZEN_KEEP`
of its own, as `Foe` has.

A pointer cannot, since what it points at is somewhere else the next time. Keep an index or a name.
The compiler says so when a member cannot be kept.

### Point at what is kept

A component is often given a pointer: `add<Text>("Rope: {}", &bag["rope"])`. What is kept is put
back where it stands, so that pointer stays good through new code, a load, a step back and a change
in the workbench. It may point at a kept member, or at an element of a kept vector or map.

Two things end it, as they do in any C++ program, and then it must not be used.

- **The element is gone.** The save has two foes and the constructor pointed at a third.
- **The vector had to move.** One that comes back with more elements than it has room for takes a
  larger place in memory, as it does when you add to it. Call `reserve` in the constructor, with the
  most it will hold, before anything points into it.

For a list whose length changes, a [`Repeat`](reference/components.md#the-components-there-are) that
looks each thing up by its place has neither to think of.

### Change what is kept as the game grows

Each value is found again by its member's name. A member you add starts at its default. One you
remove is forgotten, and you can put them in any order. A member you rename is a new one, and starts
at its default.

A kept member keeps its value when you change its default in the code. To see the new default, press
**Again** in the workbench, which starts the game over, or change the value there.

## Save and load

`save_game()` keeps the whole game, every state on the stack. `load_game()` goes back to it when the
update is over: every state is made again, by its constructor, and told what it was. `start` is not
called.

```cpp
class Camp : public GameState {
public:
  int days = 0;
  ZEN_KEEP(days);

  Camp() {
    root.add<Text>("Day {}", &days);
    root.add<Button>("Sleep").on_click([this] { ++days; });
    root.add<Button>("Save").on_click([this] { save_game(); });
    root.add<Button>("Load").enabled_when([this] { return has_save(); })
        .on_click([this] { load_game(); });
  }
};
```

Give a name to have more than one: `save_game("before the dragon")`. Any words make a name; with
none at all, nothing is saved, and the console says so. `saves()` lists them and `delete_save` takes
one away.

The saves are files, as text you can open and read: on Windows in `%APPDATA%\Zengine\<the game's name>`, on Linux in
`~/.local/share/Zengine/<the game's name>`. `--saves <folder>` keeps them somewhere else, and a run without a window keeps none unless it
is given that folder.

## Remember across games

A best score, the volume and the player's keys belong to no one game. `ZEN_REMEMBER` names members
that are there again the next time the program starts, with nothing to call.

```cpp
class Run : public GameState {
public:
  int score = 0, best = 0;
  ZEN_KEEP(score);
  ZEN_REMEMBER(best);

  void update(double) override {
    if (input.pressed(Key::Space)) ++score;
    if (input.pressed(Key::N)) go_to<Run>();
    best = std::max(best, score);
  }
};
```

What is remembered belongs to the type of the state: every new `Run` starts with the last one's
`best`. Loading a save leaves it alone, so a best score does not go down when an old game is taken
up again. It is written down about every two seconds, when a state is made or taken away, before a
save is loaded, and when the game is closed. A best score may also be worked out in `leave()`.

## Closing summary

You can now decide what of a game lasts, and how long. You should be able to do the following:

- Choose what goes in `ZEN_KEEP`, and say what happens to a member that does not.
- Keep a vector of your own structs.
- Add a member to a game that is running, and say what it starts as.
- Give a game a save and a load, and say why `start` does not run when one is loaded.
- Remember a best score, and say how it differs from a save.

If one of these feels out of reach, its section above is the place to read again.
[Keeping](reference/keeping.md) has the exact rules, and how to read a save file from code.
