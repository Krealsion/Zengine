# States and the game: reference

## Summary

Everything a state can do and be told, how the stack of states moves, the window, sound and saves,
and `ZEN_GAME`. The guide is [making a game](../making-a-game.md); the headers are
[`game_state.hpp`](../../include/zengine/game_state.hpp),
[`sound.hpp`](../../include/zengine/sound.hpp) and [`stage.hpp`](../../include/zengine/stage.hpp).

## What a state overrides

| Member | When it is called |
|---|---|
| the constructor | whenever the state is made: when it is put on the stack, and when a load, a step back or new code makes the states again. It takes no arguments |
| `start()` | once, when the state is on the stack and the player is there |
| `update(dt)` | for the top state, once a step, after its components have had their share of the input |
| `draw(g)` | for each picture; the state's components are drawn over it |
| `covered()`, `uncovered()` | when another state is put over this one; when it is on top again |
| `leave()` | when the state is taken away, before it goes; and for every state on the stack, from the top, when the game is over |

What `ZEN_KEEP` and `ZEN_REMEMBER` name is put back after the constructor has run, so a constructor
sees the defaults. One that throws while new code, a load or a step back makes the states again
loses nothing: the game stands still and shows what was thrown. After new code or a step back it
goes on from there once the code is mended; after a load it goes on with the game that was being
played.

## What a state has

| Member | What it is |
|---|---|
| `root` | the [layout](components.md#layouts) that fills the window |
| `theme` | how the state's components look ([themes](components.md#themes)) |
| `input` | what the player is doing ([input](input.md)) |
| `random` | the game's luck ([values](values.md#luck)) |
| `wall_clock` | the day and the time where the player is ([below](#the-clock-on-the-wall)) |
| `width()`, `height()`, `screen()` | the window's inside, as the game sees it |
| `time()` | seconds this state has been played |
| `see_through` | the state below is drawn behind this one |
| `runs_below` | the state below is updated too, and sees no input |
| `rests` | nothing here moves by itself |
| `waker()` | for a thread of the game's own, to ask for an update ([below](#a-thread-of-its-own)) |
| `log(text, values...)` | writes a line to the workbench and the console, formatted as `std::format` does |

Half a second after the player last did something, a state that `rests` is no longer updated or
drawn, until the player does something more or a message comes that it hears, but for one update when
the clock on the wall says another minute. A state in which words are being typed does not rest.

## The clock on the wall

`wall_clock` says what day and what time it is, to the minute:

```cpp
class Advent : public GameState {
public:
  Advent() {
    root.add<Text>([this] { return std::format("{:%A %H:%M}", wall_clock.here()); });
    root.add<Text>([this] {
      using namespace std::chrono;
      const year_month_day today{floor<days>(wall_clock.here())};
      const int left = 24 - int(unsigned(today.day()));
      return today.month() == December && left > 0 ? std::format("{} days to go", left) : "";
    });
  }
};
```

| Member | What it gives |
|---|---|
| `here()` | the time where the player is, as a `std::chrono::local_time` in minutes: `std::chrono::year_month_day` and `weekday` take its days, and `std::format` writes it |
| `utc()` | the same minute in UTC, as a `std::chrono::sys_time` |
| `ahead()` | how far `here` is ahead of UTC now, summer time included |
| `known()` | false in a game that nobody told the time, whose clock then says the first minute of 1970 |

A game is told it, and does not ask: `std::chrono::system_clock::now()` is the clock of whichever
machine the code runs on, which a run that is done again does not see twice, and in Loom's box there
is none. `wall_clock` is there in the constructor and in `start()`, and stays the same during an
update. It can also go back: summer time ends, and people set their clocks. So keep the day that you
last saw and compare with it, where something is to happen as a day begins; and for time that goes
by, count `dt`. In a constructor that runs because of new code or a step back, it is what the game
was last told, and right again from the first update.

It has no seconds and does not say where on Earth it is. That is by intent: a game may be somebody
else's.

## A thread of its own

What comes from outside, an answer over a network or what another program writes, is waited for on a
thread the state owns, and that thread touches nothing of the game. It puts what came where the game
looks, under a lock, and calls `wake()` on a `Waker`, which `waker()` gives and which may be copied.
The game then takes an update soon, also while it rests, and goes on for the half second a list needs
to come to rest.

Many calls before that update are one update: look there for all that has come. A window that is put
away or paused is not updated; the update comes when it goes on, so put a limit on what is gathered
until then. In a `Rehearsal` nothing waits, and `wake()` does nothing.

## The stack

`push<T>()`, `replace<T>()` and `go_to<T>()` make the new state at once and hand it back, and put it
on the stack when the update they are called in is over. The order is: the new state's constructor,
then the members you set on it, then `leave()` of each state taken away, then `start()`.

`pop()` and `replace<T>()` take away the state they are called on, and any over it. Popping the last
state ends the game. `exit()` ends it wherever it is called. `below<T>()` looks from this state
down, and gives null when there is no such state.

A state that pushes another as it starts, more than a hundred deep in one update, stops the game
with the words `States keep pushing states as they start.`

## The window

`static zen::Window window()` in the state named in `ZEN_GAME` gives a `Window`:

| Member | Default | What it says |
|---|---|---|
| `title` | `"Zengine"` | the words in the title bar |
| `width`, `height` | 960, 600 | how big the game's inside is |
| `scaled` | true | the game always sees that size, and is drawn larger or smaller to fit. False: `width()` and `height()` are the real window's |
| `resizable` | true | a person can change the window's size |
| `pixelated` | false | pictures keep hard pixels when drawn large, and a scaled game grows by whole times |

It is asked again when the code changes, so a new title or size shows at once.

`window_ways` is how the window stands among the others, set as the game runs: `on_top`,
`frameless`, `place`, `hotkey` and `hide`. [`messages.hpp`](../../include/zengine/messages.hpp) says
what each may be, under `WindowWays`.

## Sound

`play(file, how)` plays a `.wav` from the game's assets, `play(tone)` a sound made from numbers, and
`stop_sound(channel)` stops what plays on a channel, or everything when no channel is named.

| `Playing` | Default | What it says |
|---|---|---|
| `volume` | 1 | how loud |
| `pitch` | 1 | 2 is an octave up, and twice as fast |
| `side` | 0 | -1 is all left, 1 all right |
| `loops` | false | it begins again at its end |
| `channel` | none | with a name, it takes the place of what plays there |

| `Tone` | Default | What it says |
|---|---|---|
| `from`, `to` | 440, 0 | the pitch at the start and at the end, in hertz; a `to` of 0 stays at `from` |
| `seconds` | 0.1 | how long |
| `wave` | `Tone::Wave::Square` | or `Sine`, `Triangle`, `Saw`, `Noise` of `Tone::Wave` |
| `volume` | 1 | how loud |

Sound stops while the game is paused or its window is hidden. A sound that is told a number that is
none, such as the quotient of zero by zero, is not played, and the console says which.

## Saves

| Call | What it does |
|---|---|
| `save_game(slot)` | keeps every state on the stack under a name; `"save"` when none is given |
| `load_game(slot)` | goes back to it when this update is over; false when there is no such save |
| `has_save(slot)` | whether there is one |
| `delete_save(slot)` | takes it away |
| `saves()` | every name, in order |

Any words make a name. With none, `save_game` and `delete_save` do nothing, and the console says so.
On Windows two names that differ only in their capitals are one file, so the later save takes the
earlier one's place.

A load brings back the states, their kept members, their [themes](components.md#themes) and the
luck, and leaves the player's input and what is remembered as they are. A state whose class no
longer exists is left out, and the console says so.

## Other weaves

`tell(role, message)` sends a message to whoever holds the role, and `tell_all(message)` to every
weave that accepts the shape. A message to a role that nobody holds reaches no one, and nothing is
said of it.

`hear<T>(what)` calls `what` for each message of that shape. Every state on the stack that listens
hears it, from the top. `answer(message)`, called in `what` while it runs, goes to whoever sent the
message that is heard, who needs no role for it and has Loom's word that this is the answer. A
message is answered once.

`ZEN_GAME(First, Hears<...>, Says<...>)` names every shape heard and said. These lists hold only the
shapes of the game's own; Zengine's are there already. A shape missing from `Hears` never arrives.
One missing from `Says` is not sent, and the workbench and the console say so, once for each shape:
while the game is being made, in the game as it is handed out and in a rehearsal alike.

## ZEN_GAME

`ZEN_GAME(First)` says that this is a game and begins with that state. It stands once, in one `.cpp`
file, outside any namespace. In the library a running game loads, it exports the game as a Loom
weave; in the program that is handed out, it builds the game in; and in a test it makes nothing, so
that a test can include the game's source.

## Closing summary

You should now be able to say when each member of a state is called, in what order a push happens,
and what a load brings back. If one of those is unclear, its section above is the place to read
again.
