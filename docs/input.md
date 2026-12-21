# Taking input

## Summary

This guide leaves you able to read the keyboard and the mouse, tell a tap from a hold, and let the
player choose their own keys. It assumes you know what a state is, from
[making a game](making-a-game.md). Every C++ example is compiled and played by the test suite.

A whole game to read beside it is [examples/controls.cpp](../examples/controls.cpp). From the top of
the repository, `.\play controls` runs it.

## Ask what the player is doing

Every state has an `input`, and `update` asks it. There are two kinds of question. `pressed`,
`released` and `clicked` are true in one update, as it happens. `held` is true for as long as the
key or button is down.

```cpp
class Runner : public GameState {
public:
  Vector2 at{100, 300};
  double height = 0, rise = 0;  // above the ground, and how fast it goes up
  int shots = 0;
  ZEN_KEEP(at, height, rise, shots);

  void update(double dt) override {
    at += input.direction() * 200 * dt;  // the arrows or WASD, for as long as they are held
    if (height > 0) rise -= 900 * dt;
    else rise = input.pressed(Key::Space) ? 400 : 0;  // a jump, once for each press
    height = std::max(0.0, height + rise * dt);
    if (input.clicked()) ++shots;  // the left button went down
  }
};
```

`direction()` is never longer than 1, so a diagonal is no faster than a straight line. For two keys
of your own, `input.axis(Key::Q, Key::E)` is -1, 0 or 1.

A `Key` is a place on the keyboard, whatever letter is printed there. `Key::W` is the key above
`Key::S` on every keyboard, so a player whose keyboard has other letters still moves with the same
fingers.

## Tell a tap from a hold

| Question | True when |
|---|---|
| `tapped(key)` | it was let go within a quarter of a second of going down |
| `double_tapped(key)` | it went down within 0.3 seconds of last being let go |
| `repeated(key)` | it went down, and again and again while held, as a keyboard repeats a letter |

`held_for(key)` is how many seconds the key has been down. It keeps that number after the key is let
go, so a charged shot can read it in the update where `released` is true:

```cpp
class Archer : public GameState {
public:
  double strength = 0;
  ZEN_KEEP(strength);

  void update(double) override {
    if (input.released(Key::Space)) strength = std::min(1.0, input.held_for(Key::Space));
  }
};
```

Ask `held` or `released` beside it, or a shot let go long ago still counts.

## Read the mouse

- `mouse()` is where it is, in the game's own pixels. The same place on a window drawn twice as
  large is the same point.
- `mouse_moved()` is how far it moved in this update, and `wheel()` how far the wheel turned, with y
  more than 0 for up.
- `held`, `pressed`, `released` and `held_for` take a `Mouse` button too: `Mouse::Left`, `Middle`,
  `Right`, `Back` or `Forward`.
- `mouse_over()` says whether the mouse is over the game: over the window, and not on a component.

## Let the screen have its share

Components look at the input before `update` does, and use up what is theirs. A click on a button is
not also a shot fired, and letters typed into a text box do not also move the player. You write
nothing for this.

It decides where typed words go, too. To read a name, a password or a command, put a `TextBox` on
the screen and read the string you gave it: while it has the keyboard, it uses the words.

For a game that is itself about typing, `input.typed()` is what was typed in this update, with every
accent and capital as the keyboard makes them. Ask it in each update in which the player may be
typing. The window takes typed words from the system only while a state asks, or a component wants
them, so that in any other game a keyboard that composes its letters does not get between the player
and the keys. A [rehearsal](testing-a-game.md) goes by the same rule.

Three keys are kept by the program the game runs in, and never reach the game: F1, F11 and F12.
While the workbench is open, F2, F3 and F4 are kept as well ([the workbench's
keys](changing-a-running-game.md#open-the-workbench)).

## Let the player choose the keys

Hold each action's key in a member, and ask for that member. A `Key` is an enum, so `ZEN_REMEMBER`
can keep it for the next time the game is started. `name_of` gives the words to show.

```cpp
class Rebind : public GameState {
public:
  Key jump = Key::Space;
  bool choosing = false;
  int jumps = 0;
  ZEN_KEEP(choosing, jumps);
  ZEN_REMEMBER(jump);

  Rebind() {
    root.add<Button>([this] { return choosing ? "Press a key" : "Jump: " + name_of(jump); })
        .on_click([this] { choosing = true; });
  }

  void update(double) override {
    if (choosing) {
      if (input.any_pressed(&jump)) choosing = false;
      return; // the key that was chosen does nothing else this time
    }
    if (input.pressed(jump)) ++jumps;
  }
};
```

## Closing summary

You can now read everything a player does with a keyboard and a mouse. You should be able to do the
following:

- Say why a jump asks `pressed` and a walk asks `held`.
- Make a shot stronger the longer its key was held.
- Tell where the mouse is in the game, and whether a component has it.
- Take a player's name, and say who uses its letters.
- Let the player choose another key, and have the game still know it tomorrow.

If one of these feels out of reach, its section above is the place to read again.
[Input](reference/input.md) lists every question and every key.
