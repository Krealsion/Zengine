#pragma once

// Backgrounds drawn a pixel at a time: patterns, and shaders written as small formulas. Both are
// worked out into pixels without a window, and the window draws those pixels as a picture over the
// box. A shader runs on the processor, at a fraction of the box's pixels and smoothed when drawn;
// it is not a program for the graphics card.
//
// A shader is statements, 64 at most, one a line or split by `;`, each `name = formula`. A
// statement that begins with `#` is passed over. What it sets of `r`, `g`, `b` and `a` (0 to 1) is
// the pixel's colour: `a` is 1 unless set and the others 0, and one of `r`, `g` and `b` has to be
// set. A formula uses:
//
//   names set before it, and x, y (0 to 1 across and down the box), px, py (pixels), w, h (the
//   box's size in pixels), t (seconds; in the window, since the program began) and pi
//   + - * / ^ and brackets
//   sin cos tan abs floor fract sqrt exp log, of one value
//   min max mod pow atan2 step length noise, of two
//   mix clamp smoothstep, of three
//
//     r = 0.5 + 0.5 * sin(x * 6 + t)
//     g = 0.2
//     b = mix(0.3, 0.9, y)

#include <zengine/types.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace zen {

/// A pattern a background is filled with: lines, dots, checks and the like, in one colour, over
/// whatever is under it.
struct Pattern {
  /// stripes, columns, diagonal, grid, checks, dots or waves. Any other draws nothing.
  std::string kind = "stripes";
  Color color = colors::white;
  double size = 16;      ///< pixels from one line, dot or check to the next
  double thickness = 2;  ///< a line's thickness, a dot's radius
  bool operator==(const Pattern&) const = default;
};

/// The pattern kinds there are, in order.
const std::vector<std::string>& pattern_kinds();

/// Pixels of a pattern `width` by `height`, RGBA, a row after another; outside a box rounded by
/// `rounded`, clear. `scale` multiplies the pattern's size and thickness (pixels on the screen
/// for each of the game's).
std::vector<std::uint8_t> pattern_pixels(const Pattern& p, int width, int height, double scale = 1,
                                         double rounded = 0);

/// A shader, compiled once and worked out for each pixel.
class Shader {
public:
  /// Compiled from its words; null, and why in `problem`, when they cannot be read. `problem` must
  /// point at a string.
  static std::shared_ptr<const Shader> compile(std::string_view source, std::string* problem);

  /// Whether it changes with `t`, so that it must be worked out again as time goes.
  bool moves() const { return _moves; }
  /// How long it is: what one pixel of it costs.
  std::size_t steps() const { return _steps.size(); }
  /// Pixels `width` by `height`, RGBA, for a box of `box_width` by `box_height` pixels at time
  /// `t`; outside a box rounded by `rounded` (in the box's pixels), clear.
  std::vector<std::uint8_t> pixels(int width, int height, double box_width, double box_height,
                                   double t, double rounded = 0) const;
  /// One pixel's colour, for a test: x and y from 0 to 1.
  Color at(double x, double y, double box_width, double box_height, double t) const;

  enum class Op : std::uint8_t;
  struct Step {
    Op op;
    int slot = 0;
    double value = 0;
  };

private:
  void run(double* slots, double* stack) const;
  std::vector<Step> _steps;
  int _slots = 0;
  int _r = -1, _g = -1, _b = -1, _a = -1; ///< the slots the colour is read from
  bool _moves = false;
};

} // namespace zen
