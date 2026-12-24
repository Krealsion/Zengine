# Changing a running game

## Summary

This guide leaves you able to work on a game while it runs: change its code and its pictures, change
its numbers by hand, step back to the moment before something went wrong, and have it play itself
while you watch. The commands use [pong](../games/pong.cpp), which comes with Zengine; your own game
does all of it too.

### Glossary

- **Workbench**: the panel beside the game that shows what it keeps. F1 opens it.
- **Step**: one update of the game, as the workbench counts them. There are as many in a second as
  the display shows pictures, from 50 to 240.

## Change the code and save

Start the game from the top of the repository:

```powershell
.\play pong
```

Now find `radius = 9` in `games/pong.cpp`, make it 30, and save. The game says that it is building,
and about three seconds later the ball is larger, in the same rally, at the same score.

The program watches the source files named in `zen_add_game`, and the headers in the same folders. A
file added to `CMakeLists.txt` needs the game to be built and started again.

Three things can happen, and none of them loses the game.

- **It builds.** The new code takes over, and everything named in `ZEN_KEEP` goes across. A kept
  number keeps the value it has, whatever default the code now gives it
  ([keeping state](keeping-state.md#change-what-is-kept-as-the-game-grows)).
- **It does not compile.** The first errors appear over the game, which goes on with the code it
  had.
- **It throws.** When the game throws an exception, in a constructor or anywhere else, it stops and
  shows what was thrown. Mend the code and save, and it goes on from there. A crash, such as writing
  past the end of an array, ends the program.

A picture, a font or a sound saved in the `assets` folder changes in the game at once, with nothing
to build.

## Open the workbench

![Pong with the workbench beside it, showing each thing the game keeps and its
value](pictures/workbench.png)

| Key | What it does |
|---|---|
| F1 | opens the workbench, and closes it |
| F2 | pauses the game, and plays it again |
| F3, F4 | one step back, one step on |
| F11 | fills the display, and goes back to a window |
| F12 | takes a picture, kept beside the game's saves |

F2, F3 and F4 are the game's own keys until the workbench is open. In a game that was built to be
handed out there is no workbench, and F11 and F12 still work.

### Change a number by hand

The middle of the workbench lists what each state keeps. Drag a number sideways to change it, or
click it and type; click a yes or a no to turn it. The game goes on with the new value at once,
which is the quickest way to find a good speed for a ball. Write the number you like into the code
afterwards: the workbench changes the game that is running, and not its source.

### Go back in time

The slider under the buttons goes back through the last minute. Press **Play** at any point in it,
and the game goes on from there, with the code you have now. So when something goes wrong, go back
to just before it, mend the code, save, and watch the same moment again.

**Again** starts the game over. **Boxes** outlines every component on the screen. At the bottom is
what the game has said: `log("hit at {}", ball.y)` writes a line there and on the console.

## Have the game play itself

The program can be told what the player does. Each `--do` is a time in seconds, a deed and what it
is done with.

```powershell
.\play pong --do "0.3:click:Against the machine" --do 1.5:hold:W --do 2:release:W
```

The deeds are `press`, `hold`, `release`, `type`, `click`, `move` and `wheel`. `click` takes words
on the screen, or a place such as `400,300`.

With `--picture` it needs no window. It plays as fast as it can up to `--after`, writes what is on
the screen to a file, and ends.

```powershell
.\play pong --picture rally.png --after 4 --do "0.3:click:Against the machine" --do 1.5:hold:W
```

## Play a run again

`--record` writes down everything the player does, and `--replay` does it again.

```powershell
.\play pong --record rally.run
```
```powershell
.\play pong --replay rally.run
```

What you take back in the workbench is taken out of the run as well.

A game that takes its luck from `random`, its time from `dt` and the day from `wall_clock` goes the
same way both times: it is told the times that the clock said then. Each run says at which step it
ended, and a short fingerprint of everything the game then kept, before its states hear `leave()`.
The same fingerprint twice means that the game ended in the same place, also when the two were
played in different folders.

`.\play pong --help` lists everything the program can be told, and so does
[the command line](reference/building.md#the-command-line).

## Closing summary

You can now change a game without stopping it. You should be able to do the following:

- Change the code of a running game, and say what goes across and what starts again.
- Find a good value for a number by dragging it, and put it in the code.
- Go back to the moment before a mistake, and see it go right with new code.
- Take a picture of a game four seconds in, without a window.
- Record a run and play it again.

If one of these feels out of reach, its section above is the place to read again. To have such a run
checked for you every time, go on to [testing a game](testing-a-game.md).
