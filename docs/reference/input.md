# Input: reference

## Summary

Every question a state can ask its `input`, and the names of the keys and buttons. The guide is
[taking input](../input.md); the header is [`input.hpp`](../../include/zengine/input.hpp).

An answer is for one call of `update`. When several updates are made for one picture, the first sees
what the player did, and the rest only what is still held.

## The keys

| Question | Its answer |
|---|---|
| `held(key)` | it is down |
| `pressed(key)`, `released(key)` | it went down, or was let go, in this update |
| `held_for(key)` | seconds it has been down; once let go, how long it had been, until it goes down again |
| `repeated(key)` | it went down, or the keyboard repeated it |
| `tapped(key, seconds)` | it was let go within `seconds` of going down; 0.25 unless told |
| `double_tapped(key, seconds)` | it went down within `seconds` of last being let go; 0.3 unless told |
| `any_pressed(&which)` | some key went down, and `which` is told which; of several, the lowest numbered |
| `shift()`, `ctrl()`, `alt()` | either of the two is held |
| `axis(less, more)` | -1 while the first is held, 1 while the second is, 0 for neither or both |
| `direction()` | where the arrows or WASD point, never longer than 1 |

A `Key` is numbered as USB keyboards number their keys, by its place. They are: `A` to `Z`, `Num1`
to `Num0`, `F1` to `F12`, `Enter`, `Escape`, `Backspace`, `Tab`, `Space`, `Minus`, `Equals`,
`LeftBracket`, `RightBracket`, `Backslash`, `Semicolon`, `Quote`, `Grave`, `Comma`, `Period`,
`Slash`, `CapsLock`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown`, `Left`, `Right`, `Up`,
`Down`, the number pad's `Pad0` to `Pad9`, `PadDivide`, `PadMultiply`, `PadMinus`, `PadPlus`,
`PadEnter` and `PadPeriod`, and `LeftShift`, `LeftCtrl`, `LeftAlt`, `LeftSystem` with their `Right`
twins.

`name_of(key)` gives its name as words, such as `"Left Shift"`, and `key_named(words)` the key with
that name, whatever its case, or `Key::None`. The command line's `--do` takes the same names.

## The mouse

| Question | Its answer |
|---|---|
| `mouse()`, `mouse_moved()` | where it is, in the game's own pixels, and how far it moved in this update |
| `mouse_over()` | it is over the window, and not on a component that covers the game there |
| `held`, `pressed`, `released`, `held_for` | for a button: `Mouse::Left`, `Middle`, `Right`, `Back`, `Forward` |
| `clicked()` | the left button went down |
| `double_clicked(seconds)` | it went down within `seconds` of last being let go; 0.35 unless told |
| `wheel()` | how far the wheel turned, in notches, up and left more than 0 |

## Words

`typed()` and `pasted()` are the words of this update: those the keyboard made, and those pasted
with Ctrl+V. A component that takes words uses them up while it has the keyboard, and otherwise they
reach `update`.

The window takes typed words from the system only while somebody wants them: a component that takes
words has the keyboard, or the state's last `update` asked `typed()`. So ask in every update in
which the player may be typing. The first ask finds nothing, and turns it on.

## Using something up

`take(key)`, `take(button)`, `take_mouse()`, `take_wheel()` and `take_keys()` use something up, so
that nothing that looks later sees it. A key or a button taken while it is down counts as up until
it is pressed again. Components do this with everything they answer to, before `update` is called.

F1, F11 and F12 are kept by the program and never reach a game, and F2, F3 and F4 while the
workbench is open.

When another window takes the keyboard, every key and button counts as let go.

## Closing summary

You should now be able to choose the question that fits an action, and say what a component leaves
for the game. If a key seems never to arrive, look first at whether a component is using it.
