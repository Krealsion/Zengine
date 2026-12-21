#pragma once
// Backgrounds drawn a pixel at a time: patterns, and shaders written as small formulas. Both are
// worked out here into pixels, with nothing of the screen's, and the player draws the pixels as a
// picture over the box (painter.cpp). A shader runs on the processor, at a fraction of the box's
// pixels, smoothed when drawn; it is not a program for the graphics card.
//
// A shader is statements, one a line or split by `;`, each `name = formula`. What it sets of `r`,
// `g`, `b` and `a` (0 to 1) is the pixel's colour; `a` is 1 unless set. In a formula: `x`, `y`
// (0 to 1 across and down the box), `px`, `py` (pixels), `w`, `h` (the box's pixels), `t`
// (seconds), `pi`; + - * / ^ and brackets; and sin cos tan abs floor fract sqrt exp log min max
// mod pow atan2 mix clamp step smoothstep length noise.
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
  /// stripes, columns, diagonal, grid, checks, dots or waves.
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
  /// Compiled from its words; null, and why in `problem`, when they cannot be read.
  static std::shared_ptr<const Shader> compile(std::string_view source, std::string* problem);

  /// Whether it changes with `t`, so that it must be worked out again as time goes.
  bool moves() const { return _moves; }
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
