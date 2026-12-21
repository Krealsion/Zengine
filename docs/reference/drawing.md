# Drawing: reference

## Summary

Every call of the `Graphics` a state's `draw` is given, and the fonts, pictures, patterns and
shaders it draws with. The guide is [making a game](../making-a-game.md#draw-the-game); the headers
are [`graphics.hpp`](../../include/zengine/graphics.hpp),
[`shade.hpp`](../../include/zengine/shade.hpp), [`font.hpp`](../../include/zengine/font.hpp),
[`assets.hpp`](../../include/zengine/assets.hpp) and
[`bitmap.hpp`](../../include/zengine/bitmap.hpp).

Places and sizes are in the game's pixels, and need not be whole. x grows to the right and y down.
Angles are in radians, clockwise from the right. Edges are smooth. Later things cover earlier ones.

## Shapes

| Call | What it draws |
|---|---|
| `clear(color)` | the whole window |
| `fill_rectangle(box, color, rounded)` | a box; with two colours, from the first at the top to the second at the bottom |
| `fill_oval(box, color)`, `fill_circle(center, radius, color)` | an oval; a circle, or with two colours, from the middle to the edge |
| `fill_shape(corners, color)` | a shape with those corners; it may have dents, and must not cross itself |
| `fill_shadow(box, color, soft, rounded)` | the box, fading out over `soft` pixels |
| `draw_rectangle(box, color, thickness, rounded)` | a box's outline, inside the box |
| `draw_oval`, `draw_circle` | their outlines |
| `draw_line(from, to, color, thickness)`, `draw_path(points, color, thickness)` | a line; lines from point to point |

## Words and pictures

`draw_text(text, at, size, color, align)` draws from the top of the first line: its left end, middle
or right end is at `at`, as `align` says. Given a box in place of a point, it breaks the text into
lines that fit and puts them in the middle of the box's height. `measure_text(text, size, widest)`
is how much room it takes.

`draw_image(name, box, tint)` stretches a `.png` from the assets over the box.
`draw_image(name, source, box, tint)` draws the part `source` of it, in the picture's own pixels, as
for a sheet of frames. `image_size(name)` is how big it is. A picture that cannot be read is drawn
as a pink box, and the workbench and the console say why, once.

## Changing how things are drawn

Each of these returns a `Scope`. What it changes lasts until that goes, which is the end of the
block when you hold it in a variable: `const auto turned = g.turned(angle);`. They add to one
another.

| Call | What it changes |
|---|---|
| `moved(by)`, `scaled(times, about)`, `turned(radians, about)` | where, how large and which way; `about` stays where it is |
| `camera(center, zoom)` | the point `center` comes out in the middle of the window, `zoom` times its size |
| `clipped(box)` | nothing outside the box is drawn; a turned box clips as the upright box around it |
| `faded(amount)` | everything fainter: 0 cannot be seen, 1 changes nothing |
| `glowing()` | shapes and pictures add their colours to what is under them, as light does |
| `layer(number)` | above everything on a lower layer, whatever was drawn first; things begin on 0 |
| `font(name)` | words in another [font](#fonts) |

A state's components are always above what its `draw` draws, whatever the layer.

## Patterns and shaders

`fill_pattern(box, pattern, rounded)`, and `pattern(...)` on a component, fill a box with a
`Pattern`: its `kind`, its `color`, its `size` (pixels from one to the next, 16) and its `thickness`
(a line's thickness or a dot's radius, 2). The kinds are `stripes`, `columns`, `diagonal`, `grid`,
`checks`, `dots` and `waves`, and any other draws nothing.

`fill_shader(box, source, rounded)`, and `shader(...)` on a component, work out a colour for each
pixel from formulas written as text. This is a slow shine:

```text
glow = 0.5 + 0.5 * sin(x * 6 + t)
r = mix(0.1, 0.3, glow); g = 0.2
b = mix(0.3, 0.9, y)
```

- A statement is `name = formula`, on a line of its own or split off by `;`. There are 64 at most.
  One that begins with `#` is passed over.
- What it sets of `r`, `g`, `b` and `a`, from 0 to 1, is the colour. `a` is 1 unless set, the others
  0, and one of `r`, `g` and `b` has to be set.
- A formula uses numbers, names set before it, `+ - * / ^`, brackets, and these names: `x` and `y`
  (0 to 1 across and down the box), `px` and `py` (the same in pixels), `w` and `h` (the box's
  size), `t` (seconds since the program began) and `pi`.
- The functions are `sin cos tan abs floor fract sqrt exp log` of one value,
  `min max mod pow atan2 step length noise` of two, and `mix clamp smoothstep` of three.

A shader is worked out by the processor, at a third of the box's pixels or fewer, and smoothed. `t`
is the program's own time: it goes on while the game is paused. A shader that cannot be read is
drawn as a pink box, and the workbench and the console say why, once. `Shader::compile(source,
&problem)` says it too, in a test or anywhere else.

## Fonts

A font is named by its `.ttf` file in the assets, or by one of the machine's own after `machine:`,
such as `machine:Consolas` or `machine:monospace bold`. No name is the font Zengine carries. A name
that cannot be read gives that font too, and says so in the workbench and on the console.

A character the font lacks is drawn from the next font that has it: those added with
`Font::add_fallback`, then on Windows the machine's own symbol and emoji fonts, emoji in colour.
Text goes from left to right, with no shaping, so an emoji joined of several shows as its parts.

`Font` itself measures and draws glyphs, for a game that needs more than `measure_text` gives:
`width`, `measure`, `lines`, `character_at` and `draw`.

## Files

The assets folder is `assets`, beside the `CMakeLists.txt` with the game, unless
[`zen_add_game`](building.md#zen_add_game) is told another. A name may hold folders:
`"fonts/Title.ttf"`.

`Bitmap` holds a picture as pixels, and `read_png`, `write_png` and `png_size` turn it into a `.png`
file's bytes and back. A `.png` may be of any kind but interlaced. It is clear where its alpha or
its palette says so; one colour marked clear in a picture that has neither is drawn as it is.

## For a test

A `Graphics` draws nothing itself: it writes down what was asked for, and the window draws it. A
test reads that back as `Mark`s, from a rehearsal's [`marks()`](testing.md#what-there-is-to-see) or
with `read_ink`.

## Closing summary

You should now be able to draw any shape, place words exactly, and turn, clip or fade a part of a
picture without disturbing the rest. If something is drawn in the wrong place, look at which
`Scope`s are still held where it is drawn.
