#pragma once

// The small things everything else is made of: a point, a box, a colour, and a little arithmetic.
// All three are plain structs. Read their members, write their members, copy them freely.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace zen {

/// A point, a size, a speed: two numbers that travel together. x grows right, y grows down.
struct Vector2 {
  double x = 0;
  double y = 0;

  constexpr Vector2() = default;
  constexpr Vector2(double x_, double y_) : x(x_), y(y_) {}

  constexpr Vector2 operator+(Vector2 o) const { return {x + o.x, y + o.y}; }
  constexpr Vector2 operator-(Vector2 o) const { return {x - o.x, y - o.y}; }
  constexpr Vector2 operator*(Vector2 o) const { return {x * o.x, y * o.y}; }
  constexpr Vector2 operator*(double s) const { return {x * s, y * s}; }
  constexpr Vector2 operator/(double s) const { return {x / s, y / s}; }
  constexpr Vector2 operator-() const { return {-x, -y}; }
  constexpr Vector2& operator+=(Vector2 o) { return *this = *this + o; }
  constexpr Vector2& operator-=(Vector2 o) { return *this = *this - o; }
  constexpr Vector2& operator*=(double s) { return *this = *this * s; }
  constexpr bool operator==(const Vector2&) const = default;

  double length() const { return std::sqrt(x * x + y * y); }
  constexpr double length_squared() const { return x * x + y * y; }
  double distance_to(Vector2 o) const { return (o - *this).length(); }
  constexpr double dot(Vector2 o) const { return x * o.x + y * o.y; }

  /// The same direction, one long. A zero vector has no direction and stays zero.
  Vector2 normalized() const {
    const double l = length();
    return l > 0 ? *this / l : Vector2{};
  }
  /// No longer than `most`.
  Vector2 limited(double most) const {
    const double l = length();
    return l > most && l > 0 ? *this * (most / l) : *this;
  }
  /// Turned clockwise on screen by `radians`.
  Vector2 rotated(double radians) const {
    const double c = std::cos(radians), s = std::sin(radians);
    return {x * c - y * s, x * s + y * c};
  }
  /// The direction it points, in radians: 0 is right, and it grows clockwise on screen.
  double angle() const { return std::atan2(y, x); }
  /// One long, pointing `radians` from right.
  static Vector2 from_angle(double radians) { return {std::cos(radians), std::sin(radians)}; }
};

constexpr Vector2 operator*(double s, Vector2 v) { return v * s; }

/// A box on the screen: its top left corner and its size.
struct Rectangle {
  double x = 0;
  double y = 0;
  double width = 0;
  double height = 0;

  constexpr Rectangle() = default;
  constexpr Rectangle(double x_, double y_, double width_, double height_)
      : x(x_), y(y_), width(width_), height(height_) {}
  constexpr Rectangle(Vector2 position, Vector2 size)
      : x(position.x), y(position.y), width(size.x), height(size.y) {}

  static constexpr Rectangle around(Vector2 center, Vector2 size) {
    return {center.x - size.x / 2, center.y - size.y / 2, size.x, size.y};
  }

  constexpr double left() const { return x; }
  constexpr double top() const { return y; }
  constexpr double right() const { return x + width; }
  constexpr double bottom() const { return y + height; }
  constexpr Vector2 position() const { return {x, y}; }
  constexpr Vector2 size() const { return {width, height}; }
  constexpr Vector2 center() const { return {x + width / 2, y + height / 2}; }
  constexpr bool empty() const { return width <= 0 || height <= 0; }

  constexpr bool contains(Vector2 p) const {
    return p.x >= x && p.y >= y && p.x < right() && p.y < bottom();
  }
  constexpr bool overlaps(const Rectangle& o) const {
    return x < o.right() && o.x < right() && y < o.bottom() && o.y < bottom();
  }
  constexpr Rectangle moved(Vector2 by) const { return {x + by.x, y + by.y, width, height}; }
  /// Every side moved outward by `by`; a negative number moves them in.
  constexpr Rectangle grown(double by) const {
    return {x - by, y - by, std::max(0.0, width + 2 * by), std::max(0.0, height + 2 * by)};
  }
  /// The part both boxes cover; empty when they do not meet.
  constexpr Rectangle common(const Rectangle& o) const {
    const double l = std::max(x, o.x), t = std::max(y, o.y);
    return {l, t, std::max(0.0, std::min(right(), o.right()) - l),
            std::max(0.0, std::min(bottom(), o.bottom()) - t)};
  }
  constexpr bool operator==(const Rectangle&) const = default;
};

/// A colour: red, green, blue and how solid it is, each 0 to 255.
struct Color {
  std::uint8_t red = 0;
  std::uint8_t green = 0;
  std::uint8_t blue = 0;
  std::uint8_t alpha = 255;

  constexpr Color() = default;
  constexpr Color(int r, int g, int b, int a = 255)
      : red(channel(r)), green(channel(g)), blue(channel(b)), alpha(channel(a)) {}

  /// `Color::hex(0xff8800)`, as a colour picker writes it.
  static constexpr Color hex(std::uint32_t rgb) {
    return {int((rgb >> 16) & 255), int((rgb >> 8) & 255), int(rgb & 255)};
  }
  /// From a hue in degrees, and a saturation and a brightness from 0 to 1.
  static Color hue(double degrees, double saturation = 1, double brightness = 1) {
    const double h = std::fmod(std::fmod(degrees, 360.0) + 360.0, 360.0) / 60.0;
    const auto part = [&](double n) {
      const double k = std::fmod(n + h, 6.0);
      return brightness - brightness * saturation * std::max(0.0, std::min({k, 4 - k, 1.0}));
    };
    return {int(std::lround(part(5) * 255)), int(std::lround(part(3) * 255)),
            int(std::lround(part(1) * 255))};
  }

  /// The same colour, `amount` as solid: 0 cannot be seen, 1 changes nothing.
  constexpr Color faded(double amount) const {
    return {red, green, blue, int(alpha * std::clamp(amount, 0.0, 1.0) + 0.5)};
  }
  /// Part of the way to another colour: 0 is this one, 1 is `o`.
  constexpr Color mixed(Color o, double amount) const {
    const double t = std::clamp(amount, 0.0, 1.0);
    const auto part = [t](int a, int b) { return int(a + (b - a) * t + 0.5); };
    return {part(red, o.red), part(green, o.green), part(blue, o.blue), part(alpha, o.alpha)};
  }
  constexpr Color lighter(double amount = 0.2) const { return mixed({255, 255, 255, alpha}, amount); }
  constexpr Color darker(double amount = 0.2) const { return mixed({0, 0, 0, alpha}, amount); }
  /// How bright it looks, 0 to 1.
  constexpr double brightness() const {
    return (0.299 * red + 0.587 * green + 0.114 * blue) / 255.0;
  }
  constexpr bool operator==(const Color&) const = default;

private:
  static constexpr std::uint8_t channel(int v) { return std::uint8_t(std::clamp(v, 0, 255)); }
};

namespace colors {
inline constexpr Color clear{0, 0, 0, 0};
inline constexpr Color white{255, 255, 255};
inline constexpr Color black{0, 0, 0};
inline constexpr Color gray{128, 134, 145};
inline constexpr Color light_gray{205, 209, 216};
inline constexpr Color dark_gray{52, 56, 66};
inline constexpr Color red{229, 72, 77};
inline constexpr Color orange{245, 139, 60};
inline constexpr Color yellow{247, 203, 69};
inline constexpr Color green{70, 180, 105};
inline constexpr Color teal{47, 178, 172};
inline constexpr Color blue{70, 120, 220};
inline constexpr Color purple{142, 96, 214};
inline constexpr Color pink{236, 110, 173};
inline constexpr Color brown{122, 78, 52};
} // namespace colors

inline constexpr double pi = std::numbers::pi;

/// Part of the way from `a` to `b`: 0 is `a`, 1 is `b`.
template <class T>
constexpr T lerp(T a, T b, double amount) {
  return a + (b - a) * amount;
}
constexpr Color lerp(Color a, Color b, double amount) { return a.mixed(b, amount); }

/// `value` moved toward `target` by at most `step`, never past it.
constexpr double approach(double value, double target, double step) {
  return value < target ? std::min(value + step, target) : std::max(value - step, target);
}
inline Vector2 approach(Vector2 value, Vector2 target, double step) {
  const Vector2 gap = target - value;
  const double d = gap.length();
  return d <= step || d == 0 ? target : value + gap * (step / d);
}

} // namespace zen
