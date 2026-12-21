#pragma once

// Drawing. A state's draw is handed a Graphics and says what the screen should look like:
//
//   void draw(zen::Graphics& g) override {
//     g.fill_rectangle({0, 0, width(), height()}, colors::black);
//     g.fill_circle(ball, 8, colors::white);
//     g.draw_text("Ready?", {width() / 2, 40}, 32, colors::white, Align::Center);
//   }
//
// Later things cover earlier ones, unless `layer` says otherwise. Edges are smooth, and places
// and sizes need not be whole numbers.
//
// What changes how things are drawn lasts as long as the Scope it returns:
//
//   {
//     auto tilt = g.turned(angle, ship);
//     g.draw_image("ship.png", Rectangle::around(ship, {48, 48}));
//   }
//
// Nothing is drawn here. A Graphics writes down what was asked for, the window draws it, and a
// test can read it back.

#include <zengine/assets.hpp>
#include <zengine/shade.hpp>
#include <zengine/types.hpp>

#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace zen {

/// Where words, or parts of a row, sit in the room they have.
enum class Align { Start, Center, End };

/// How what is drawn is moved, turned and scaled on its way to the screen.
struct Placement {
  double a = 1, b = 0, c = 0, d = 1, x = 0, y = 0;

  constexpr Vector2 operator()(Vector2 p) const {
    return {a * p.x + c * p.y + x, b * p.x + d * p.y + y};
  }
  /// This one applied after `first`.
  constexpr Placement after(const Placement& first) const {
    return {a * first.a + c * first.b,     b * first.a + d * first.b,
            a * first.c + c * first.d,     b * first.c + d * first.d,
            a * first.x + c * first.y + x, b * first.x + d * first.y + y};
  }
  /// How many times longer a line comes out.
  double scale() const { return std::sqrt(std::abs(a * d - b * c)); }
  Vector2 back(Vector2 p) const;
  /// The box on screen that covers where `box` ends up.
  Rectangle covering(const Rectangle& box) const;
  constexpr bool operator==(const Placement&) const = default;
};

/// One thing asked for, as it is read back out of what a Graphics wrote.
struct Mark {
  enum class Kind : std::uint8_t {
    Fill,   ///< box, color to color2 from top to bottom, rounded, soft
    Stroke, ///< box, color, thickness, rounded
    Oval,   ///< box, color to color2
    Ring,   ///< box, color, thickness
    Line,   ///< points[0] to points[1], color, thickness
    Shape,  ///< points, color
    Text,   ///< text in font at box's corner, size, color
    Image,  ///< the picture named text in box, from source, color to tint it
    Pattern, ///< box filled with the pattern named text: color, size, thickness, rounded
    Shade,   ///< box filled by the shader whose words are text, color to fade it, rounded
  };
  Kind kind = Kind::Fill;
  std::int64_t layer = 0;
  Placement place;
  std::optional<Rectangle> clip; ///< in the window's own coordinates
  bool glow = false;             ///< added to what is under it, as light is
  Rectangle box;
  Rectangle source;
  Color color, color2;
  double thickness = 0, rounded = 0, soft = 0, size = 0;
  std::string text;
  std::string font;
  std::vector<Vector2> points;

  /// Where it ends up in the window, before clipping.
  Rectangle covers() const { return place.covering(box); }
};

namespace detail {
/// What Scopes change.
struct Look {
  Placement place;
  std::optional<Rectangle> clip;
  std::int64_t layer = 0;
  double solid = 1;
  bool glow = false;
  std::string font;
};
} // namespace detail

class Graphics {
public:
  Graphics(Vector2 size, Assets* assets) : _size(size), _assets(assets) {}

  double width() const { return _size.x; }
  double height() const { return _size.y; }

  // ---- filled ----
  void clear(Color color) { fill_rectangle({0, 0, _size.x, _size.y}, color); }
  void fill_rectangle(const Rectangle& box, Color color, double rounded = 0);
  /// From one colour at the top to another at the bottom.
  void fill_rectangle(const Rectangle& box, Color top, Color bottom, double rounded = 0);
  void fill_oval(const Rectangle& box, Color color);
  void fill_circle(Vector2 center, double radius, Color color);
  /// From one colour in the middle to another at the edge.
  void fill_circle(Vector2 center, double radius, Color middle, Color edge);
  /// A shape with these corners. It may have dents, and must not cross itself.
  void fill_shape(const std::vector<Vector2>& corners, Color color);
  /// What a raised box leaves on the ground: the box in `color`, fading out over `soft`.
  void fill_shadow(const Rectangle& box, Color color, double soft, double rounded = 0);
  /// The box filled with a pattern (zengine/shade.hpp), over what is under it.
  void fill_pattern(const Rectangle& box, const Pattern& pattern, double rounded = 0);
  /// The box filled by a shader's formulas (zengine/shade.hpp), which the window works out as it
  /// draws. One that cannot be read is drawn as a pink box; Shader::compile says why.
  void fill_shader(const Rectangle& box, std::string_view source, double rounded = 0);

  // ---- outlined ----
  /// The line stays inside the box.
  void draw_rectangle(const Rectangle& box, Color color, double thickness = 1, double rounded = 0);
  void draw_oval(const Rectangle& box, Color color, double thickness = 1);
  void draw_circle(Vector2 center, double radius, Color color, double thickness = 1);
  void draw_line(Vector2 from, Vector2 to, Color color, double thickness = 1);
  void draw_path(const std::vector<Vector2>& points, Color color, double thickness = 1);

  // ---- words and pictures ----
  /// One line, or several where the text has new lines. `at` is the top of the first one: its
  /// left end, its middle or its right end, as `align` says.
  void draw_text(std::string_view text, Vector2 at, double size, Color color,
                 Align align = Align::Start);
  /// Broken into lines that fit the box, and placed in the middle of its height.
  void draw_text(std::string_view text, const Rectangle& box, double size, Color color,
                 Align align = Align::Center);
  /// How much room the text takes.
  Vector2 measure_text(std::string_view text, double size, double widest = 1e9) const;

  /// A .png from the game's assets, stretched over `box`. One that cannot be read is drawn as a
  /// pink box.
  void draw_image(const std::string& name, const Rectangle& box, Color tint = colors::white);
  /// Only part of it: `source` is in the picture's own pixels, and an empty one is all of it. A
  /// sheet of frames is drawn so.
  void draw_image(const std::string& name, const Rectangle& source, const Rectangle& box,
                  Color tint = colors::white);
  /// How big the picture is, in its own pixels.
  Vector2 image_size(const std::string& name) const;

  // ---- how things are drawn ----
  /// Puts things back as they were when it goes.
  class [[nodiscard]] Scope {
  public:
    explicit Scope(Graphics& g) : _g(&g), _before(g._now) {}
    Scope(Scope&& o) noexcept : _g(std::exchange(o._g, nullptr)), _before(std::move(o._before)) {}
    Scope& operator=(Scope&&) = delete;
    ~Scope() {
      if (_g) _g->_now = std::move(_before);
    }

  private:
    Graphics* _g;
    detail::Look _before;
  };

  Scope moved(Vector2 by);
  /// Larger or smaller, with `about` staying where it is.
  Scope scaled(double times, Vector2 about = {});
  /// Clockwise, in radians, around `about`.
  Scope turned(double radians, Vector2 about = {});
  /// Nothing outside the box is drawn.
  Scope clipped(const Rectangle& box);
  /// Everything fainter: 0 cannot be seen, 1 changes nothing.
  Scope faded(double amount);
  /// Colours add to what is under them, as sparks and lights do.
  Scope glowing();
  /// Above everything on a lower layer, whatever was drawn first. Things start on layer 0.
  Scope layer(int number);
  /// Words in another font: a .ttf from the game's assets, or one of the machine's own
  /// ("machine:Consolas").
  Scope font(const std::string& name);
  /// Look at `center`, as a camera does: that point of the game comes out in the middle of the
  /// window, `zoom` times its size.
  Scope camera(Vector2 center, double zoom = 1);

  const Placement& placement() const { return _now.place; }

  // ---- for the stage ----
  /// Put all that follows above all that came before, whatever their layers.
  void next_band() { ++_band; }
  /// What was asked for, as bytes.
  std::string take_ink();

private:
  void begin(Mark::Kind kind);
  void color(Color c);
  void number(double v);
  void box(const Rectangle& b);
  void text(std::string_view t);
  Scope change(Placement by);

  Vector2 _size;
  Assets* _assets;
  detail::Look _now, _written;
  std::int64_t _band = 0, _written_band = 0;
  std::string _ink;
};

/// The marks in a Graphics' bytes, in the order they are to be drawn. Bytes that are not from a
/// Graphics give the marks read before the first thing that made no sense.
std::vector<Mark> read_ink(std::string_view ink);

} // namespace zen
